#include "Modulation/Modulation.h"

#include "Utilities/Math.h"

namespace titan
{
namespace
{
constexpr int destinationTable[kNumDestinations] = {
    -1, pad::BodyDiameter, pad::BodyTension, pad::BodyDamping, pad::BodyResonance, pad::BodyModalFreq, pad::BodyModalDecay,
    pad::ImpactForce, pad::BodyStrikePos, pad::ImpactHardness, pad::SubFrequency, pad::SubLevel, pad::NoiseLevel,
    pad::VoiceCutoff, pad::VoiceReso, pad::VoicePitch, pad::VoiceDecay, pad::VoicePan, pad::VoiceDrive, pad::SendMaster
};

#define TITAN_ROW(p, ...) pad::p,
constexpr int morphTable[morph::NumTargets] = { TITAN_MORPH_TARGETS (TITAN_ROW) };
#undef TITAN_ROW

const std::array<FastRange, pad::Count>& ranges()
{
    static const auto table = []
    {
        std::array<FastRange, pad::Count> result;
        const auto& registry = ParameterRegistry::get();
        for (int i = 0; i < pad::Count; ++i)
        {
            const auto& p = registry[padParameter (0, i)];
            result[static_cast<std::size_t> (i)] = { p.minimum, p.maximum,
                p.scale == ParameterScale::Logarithmic ? std::log (p.maximum / p.minimum) : 0.0, p.type != ParameterType::Float };
        }
        return result;
    }();
    return table;
}

double sourceValue (int source, const PerformanceState& state, const VoiceSources& v, int controller, bool& bipolar)
{
    bipolar = false;
    switch (source)
    {
        case 1: case 2: case 3: case 4: return v.envelope[source - 1];
        case 5: case 6: case 7: case 8: bipolar = true; return v.lfoValue[source - 5];
        case 9:  return v.velocity;
        case 10: return std::max (state.aftertouch, state.keyPressure[static_cast<std::size_t> (v.note)]);
        case 11: return state.modWheel;
        case 12: return state.controllers[static_cast<std::size_t> (controller)];
        case 13: bipolar = true; return v.random;
        case 14: return v.sequencerPosition;
        case 15: return v.sequencerAccent;
        case 16: return v.morphX;
        case 17: return v.morphY;
        default: return 0.0;
    }
}
} // namespace

const FastRange& padRange (int index) { return ranges()[static_cast<std::size_t> (index)]; }

int padParameterForDestination (int destination)
{
    return destination > 0 && destination < kNumDestinations ? destinationTable[destination] : -1;
}

void VoiceModulation::start (std::uint64_t hitSeed)
{
    randomX = 2.0 * hash01 (hitSeed, 101) - 1.0;
    randomY = 2.0 * hash01 (hitSeed, 102) - 1.0;
    smoothed.fill (0.0);
    first = true;
}

void VoiceModulation::evaluate (const PerformanceState& state, int padIndex, const Step* locks, double velocityMorph,
                                VoiceSources& voice, double seconds, double* effective)
{
    const double* base = state.pad (padIndex);
    const auto& range = ranges();
    std::copy_n (base, static_cast<int> (pad::Count), effective);

    // ---- 2. morph
    double x = state.global (glob::MorphX), y = state.global (glob::MorphY);
    const double randomDepth = 0.5 * state.global (glob::MorphRandom);
    x += randomDepth * randomX;
    y += randomDepth * randomY;
    if (const int source = static_cast<int> (state.global (glob::MorphModSource)); source > 0)
    {
        x += state.global (glob::MorphModDepth) * voice.lfoValue[source - 1];
        y -= state.global (glob::MorphModDepth) * voice.lfoValue[source - 1];
    }
    voice.morphX = x = std::clamp (x, 0.0, 1.0);
    voice.morphY = y = std::clamp (y, 0.0, 1.0);

    double amount = state.global (glob::MorphAmount);
    if (locks != nullptr && locks->hasLock (StepLock::Morph))
        amount = std::clamp (static_cast<double> (locks->lockValues[static_cast<std::size_t> (StepLock::Morph)]), 0.0, 1.0);

    if (amount > 1e-4)
    {
        const double weights[4] = { (1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y };
        for (int t = 0; t < morph::NumTargets; ++t)
        {
            double offset = 0.0;
            for (int i = 0; i < morph::NumIdentities; ++i)
                offset += weights[i] * state.global (glob::morphParam (i, t));
            const int target = morphTable[t];
            const auto& r = range[static_cast<std::size_t> (target)];
            effective[target] = r.fromNormalised (r.toNormalised (effective[target]) + amount * offset);
        }
    }

    // Velocity morph: harder hits are brighter, harder, more tense and drive the skin more.
    const double push = velocityMorph * (voice.velocity - 0.6);
    effective[pad::ImpactHardness] = std::clamp (effective[pad::ImpactHardness] + 0.55 * push, 0.0, 1.0);
    effective[pad::ImpactBright]   = std::clamp (effective[pad::ImpactBright] + 0.45 * push, 0.0, 1.0);
    effective[pad::BodyModalAmp]   = std::clamp (effective[pad::BodyModalAmp] + 0.30 * push, 0.0, 1.0);

    // ---- 3. step locks
    if (locks != nullptr)
    {
        for (int i = 0; i < kNumStepLocks; ++i)
        {
            const auto lock = static_cast<StepLock> (i);
            if (const int target = padParameterForLock (lock); target >= 0 && locks->hasLock (lock))
                effective[target] = range[static_cast<std::size_t> (target)].clamp (locks->lockValues[static_cast<std::size_t> (i)]);
        }
        for (const auto& lock : locks->genericLocks)
            if (lock.padParameter >= 0 && lock.padParameter < pad::Count)
            {
                const auto& r = range[static_cast<std::size_t> (lock.padParameter)];
                const double v = r.clamp (lock.value);
                effective[lock.padParameter] = r.discrete ? std::round (v) : v;
            }
    }

    // ---- 4. matrix, in the normalised range of each destination
    double offsets[kNumDestinations] {};
    bool used = false;
    for (int slot = 0; slot < matrix::NumSlots; ++slot)
    {
        const double* m = state.parameters + glob::matrixParam (slot, 0);
        const int destination = static_cast<int> (m[matrix::Destination]);
        const int source = static_cast<int> (m[matrix::Source]);
        const int onlyPad = static_cast<int> (m[matrix::Pad]);
        if (source == 0 || destination == 0 || (onlyPad != 0 && onlyPad != padIndex + 1))
            continue;
        bool bipolar = false;
        double value = sourceValue (source, state, voice, static_cast<int> (m[matrix::Controller]), bipolar);
        switch (static_cast<int> (m[matrix::Polarity]))
        {
            case 0: value = bipolar ? 0.5 * (value + 1.0) : value; break;       // 0..1
            case 1: value = -(bipolar ? 0.5 * (value + 1.0) : value); break;    // -1..0
            default: value = bipolar ? value : 2.0 * value - 1.0; break;        // -1..1
        }
        value = std::clamp (value * m[matrix::SourceScale], -1.0, 1.0);
        offsets[destination] += value * m[matrix::Depth] * m[matrix::DestScale];
        used = true;
    }

    // Hit position modulation: a built-in random walk of the strike point, one value per hit.
    offsets[8] += effective[pad::VoiceHitPosMod] * 0.5 * voice.random;
    used |= effective[pad::VoiceHitPosMod] > 0.0;

    const double smoothing = first ? 1.0 : onePole (state.global (glob::MatrixSmooth) * 0.001, 1.0 / std::max (seconds, 1e-9));
    bool moving = false;
    for (std::size_t d = 1; d < smoothed.size(); ++d)
    {
        smoothed[d] += smoothing * (offsets[d] - smoothed[d]);
        moving |= std::abs (smoothed[d]) > 1e-7;
    }
    first = false;
    if (used || moving)
        for (int d = 1; d < kNumDestinations; ++d)
            if (std::abs (smoothed[static_cast<std::size_t> (d)]) > 1e-7)
            {
                const int target = destinationTable[d];
                const auto& r = range[static_cast<std::size_t> (target)];
                effective[target] = r.fromNormalised (r.toNormalised (effective[target]) + smoothed[static_cast<std::size_t> (d)]);
            }

    // ---- 5. global impact macro: 0.5 is neutral
    const double macro = 2.0 * state.global (glob::ImpactMacro) - 1.0;
    if (macro != 0.0)
    {
        effective[pad::ImpactForce]    = std::clamp (effective[pad::ImpactForce] * (1.0 + 0.6 * macro), 0.0, 1.0);
        effective[pad::ImpactHardness] = std::clamp (effective[pad::ImpactHardness] + 0.25 * macro, 0.0, 1.0);
        effective[pad::SubLevel]       = std::clamp (effective[pad::SubLevel] * (1.0 + 0.5 * macro), 0.0, 1.0);
        effective[pad::VoiceDrive]     = std::clamp (effective[pad::VoiceDrive] + 0.35 * std::max (0.0, macro), 0.0, 1.0);
    }
}
} // namespace titan
