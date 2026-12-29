#include "Utilities/Math.h"
#include "titan/ParameterList.h"
#include "titan/Sequence.h"

namespace titan
{
// ------------------------------------------------------------------ data model

int padParameterForLock (StepLock lock)
{
    switch (lock)
    {
        case StepLock::Pitch:         return pad::VoicePitch;
        case StepLock::Decay:         return pad::VoiceDecay;
        case StepLock::Pan:           return pad::VoicePan;
        case StepLock::ImpactForce:   return pad::ImpactForce;
        case StepLock::SubAmount:     return pad::SubLevel;
        case StepLock::NoiseAmount:   return pad::NoiseLevel;
        case StepLock::BodyResonance: return pad::BodyResonance;
        case StepLock::FilterCutoff:  return pad::VoiceCutoff;
        default:                      return -1;
    }
}

void Step::setLock (StepLock lock, double value)
{
    lockMask = static_cast<std::uint16_t> (lockMask | (1u << static_cast<int> (lock)));
    lockValues[static_cast<std::size_t> (lock)] = static_cast<float> (value);
}

void Step::clearLock (StepLock lock)
{
    lockMask = static_cast<std::uint16_t> (lockMask & ~(1u << static_cast<int> (lock)));
    lockValues[static_cast<std::size_t> (lock)] = 0.0f;
}

double LaneSettings::stepLengthPpq() const
{
    double steps = 1.0 / static_cast<double> (1 << static_cast<int> (division));
    if (feel == StepFeel::Dotted)  steps *= 1.5;
    if (feel == StepFeel::Triplet) steps *= 2.0 / 3.0;
    return steps / std::clamp (speed, 0.125, 8.0);
}

Pattern::Pattern()
{
    for (std::size_t i = 0; i < lanes.size(); ++i)
        lanes[i].settings.pad = static_cast<int> (i);
}

// ------------------------------------------------------------------ helpers

namespace
{
constexpr int DeepTaiko = 0, GrandTaiko = 1, BassDrum = 2, GranCassa = 3, HybridImpact = 4, WarDrum = 5, MetalDrum = 6,
              FloorDrum = 7, Timpani = 8, SubImpact = 9, DistortedTaiko = 10, DoubleHitPad = 11, ReversePad = 12, BoomPad = 13, ExperimentalPad = 14;

int patternLength (const Pattern& p) { return std::clamp (p.settings.length, 1, kMaxSteps); }
int laneLength (const Pattern& p, int lane)
{
    const int own = p.lanes[static_cast<std::size_t> (lane)].settings.length;
    return own > 0 ? std::clamp (own, 1, kMaxSteps) : patternLength (p);
}

Step* stepAt (Pattern& p, int lane, int step)
{
    if (lane < 0 || lane >= kNumLanes || step < 0 || step >= kMaxSteps)
        return nullptr;
    return &p.lanes[static_cast<std::size_t> (lane)].steps[static_cast<std::size_t> (step)];
}

Step* put (Pattern& p, int lane, int step, double velocity, int ratchets = 1, bool accent = false)
{
    auto* s = step < patternLength (p) ? stepAt (p, lane, step) : nullptr;
    if (s == nullptr)
        return nullptr;
    if (s->enabled && s->velocity > velocity)       // two layers on one step: the stronger hit wins
        return s;
    *s = Step {};
    s->enabled = true;
    s->velocity = static_cast<float> (std::clamp (velocity, 0.02, 1.0));
    s->ratchets = static_cast<std::uint8_t> (std::clamp (ratchets, 1, 8));
    s->accent = accent;
    return s;
}

/** A reverse swell that ends exactly `lengthSteps` later, at any tempo, and leaves the impact to other lanes. */
void putSwell (Pattern& p, int step, int lengthSteps, double velocity)
{
    if (auto* s = put (p, ReversePad, step, velocity))
    {
        s->genericLocks[0] = { pad::VoiceReverseBeats, static_cast<float> (lengthSteps * kBaseStepPpq) };
        s->genericLocks[1] = { pad::VoiceReverseHit, 0.0f };
    }
}

/** Musical weight of a 16th note inside a bar: downbeats attract hits. */
double metricWeight (int step)
{
    if (step % 16 == 0) return 1.0;
    if (step % 8 == 0)  return 0.8;
    if (step % 4 == 0)  return 0.6;
    if (step % 2 == 0)  return 0.35;
    return 0.18;
}
} // namespace

void clearPattern (Pattern& p)
{
    for (std::size_t i = 0; i < p.lanes.size(); ++i)
    {
        p.lanes[i].steps.fill (Step {});
        p.lanes[i].settings = LaneSettings {};
        p.lanes[i].settings.pad = static_cast<int> (i);
    }
}

// ------------------------------------------------------------------ rhythm generators

bool euclideanHit (int step, int pulses, int length)
{
    if (length <= 0 || pulses <= 0) return false;
    if (pulses >= length) return true;
    step = ((step % length) + length) % length;
    return (step * pulses) % length < pulses;       // Bresenham form of Bjorklund's distribution
}

void generateEuclidean (Pattern& p, int lane, int pulses, int length, int rotation, float velocity)
{
    if (lane < 0 || lane >= kNumLanes) return;
    length = std::clamp (length, 1, kMaxSteps);
    auto& target = p.lanes[static_cast<std::size_t> (lane)];
    target.settings.length = length;
    target.settings.rotation = 0;
    target.steps.fill (Step {});
    for (int i = 0; i < length; ++i)
        if (euclideanHit (i - rotation, pulses, length))
        {
            auto& s = target.steps[static_cast<std::size_t> (i)];
            s.enabled = true;
            s.velocity = velocity;
        }
}

void generatePolyrhythm (Pattern& p, int laneA, int pulsesA, int laneB, int pulsesB, double spanPpq)
{
    const auto build = [&] (int lane, int pulses)
    {
        if (lane < 0 || lane >= kNumLanes) return;
        pulses = std::clamp (pulses, 1, kMaxSteps);
        auto& target = p.lanes[static_cast<std::size_t> (lane)];
        target.steps.fill (Step {});
        target.settings.length = pulses;
        target.settings.rotation = 0;
        // One lane cycle spans exactly spanPpq. Pick the division that keeps the speed factor in range.
        const double wanted = std::max (0.01, spanPpq) / pulses;
        target.settings.feel = StepFeel::Straight;
        target.settings.division = wanted > 1.0 ? StepDivision::Quarter : StepDivision::Sixteenth;
        target.settings.speed = 1.0;
        target.settings.speed = std::clamp (target.settings.stepLengthPpq() / wanted, 0.125, 8.0);
        for (int i = 0; i < pulses; ++i)
        {
            auto& s = target.steps[static_cast<std::size_t> (i)];
            s.enabled = true;
            s.velocity = i == 0 ? 1.0f : 0.7f;
            s.accent = i == 0;
        }
    };
    build (laneA, pulsesA);
    build (laneB, pulsesB);
}

void generateRandom (Pattern& p, std::uint32_t laneMask, const GeneratorSettings& g)
{
    for (int lane = 0; lane < kNumLanes; ++lane)
    {
        if (! ((laneMask >> lane) & 1u)) continue;
        auto& target = p.lanes[static_cast<std::size_t> (lane)];
        target.steps.fill (Step {});
        const auto key = static_cast<std::uint64_t> (lane);
        const double laneDensity = g.density * lerp (1.0, hash01 (g.seed, key, 7) * 1.4, 0.7);
        for (int i = 0; i < laneLength (p, lane); ++i)
        {
            const auto n = static_cast<std::uint64_t> (i);
            const double weight = lerp (metricWeight (i), 0.45, g.randomness);
            if (hash01 (g.seed, key, n, 1) >= laneDensity * weight) continue;
            const double velocity = g.intensity * lerp (0.55 + 0.45 * metricWeight (i), 0.3 + 0.7 * hash01 (g.seed, key, n, 2), g.randomness);
            const int ratchets = hash01 (g.seed, key, n, 3) < 0.25 * g.complexity ? 2 + static_cast<int> (hash01 (g.seed, key, n, 4) * 3.0) : 1;
            put (p, lane, i, velocity, ratchets, i % 16 == 0);
        }
    }
}

void generateFill (Pattern& p, int startStep, int lengthSteps, const GeneratorSettings& g)
{
    const int end = std::min (startStep + lengthSteps, patternLength (p));
    startStep = std::max (0, startStep);
    constexpr int voices[] = { GrandTaiko, WarDrum, FloorDrum, Timpani, DeepTaiko };
    for (int i = startStep; i < end; ++i)
    {
        const double progress = (i - startStep + 1.0) / std::max (1, end - startStep);
        const auto n = static_cast<std::uint64_t> (i);
        if (hash01 (g.seed, n, 11) >= g.density * (0.45 + 0.75 * progress) + 0.5 * metricWeight (i) * g.density) continue;
        // Falls from high to low drums, like a player moving around the kit.
        double choice = progress * 4.0 + (hash01 (g.seed, n, 12) - 0.5) * 3.0 * g.randomness;
        const int voice = voices[std::clamp (static_cast<int> (choice), 0, 4)];
        const int ratchets = hash01 (g.seed, n, 13) < g.complexity * progress * 0.7 ? 2 + (hash01 (g.seed, n, 14) < g.complexity * 0.4) : 1;
        put (p, voice, i, g.intensity * lerp (0.45, 1.0, progress), ratchets, i == end - 1);
    }
}

// ------------------------------------------------------------------ rolls

RollSettings RollSettings::forStyle (RollStyle style)
{
    RollSettings r;
    switch (style)
    {
        case RollStyle::SlowOrchestral:
            r.lengthSteps = 32; r.speed = 1.0; r.velocityStart = 0.12; r.velocityEnd = 0.8; r.humanize = 0.35; break;
        case RollStyle::RapidTaiko:
            r.lengthSteps = 16; r.speed = 2.0; r.velocityStart = 0.45; r.velocityEnd = 0.95; r.accentEvery = 4; break;
        case RollStyle::DramaticBuildUp:
            r.lengthSteps = 48; r.speed = 1.0; r.velocityStart = 0.08; r.velocityEnd = 1.0; r.ratchetDensity = 0.8; break;
        case RollStyle::Irregular:
            r.lengthSteps = 24; r.speed = 1.0; r.density = 0.7; r.velocityStart = 0.3; r.velocityEnd = 0.85; r.humanize = 0.6;
            r.randomness = 0.7; r.ratchetDensity = 0.4; break;
        case RollStyle::FinalImpactTransition:
            r.lengthSteps = 8; r.speed = 3.0; r.velocityStart = 0.35; r.velocityEnd = 1.0; r.ratchetDensity = 0.5; r.finalLane = HybridImpact; break;
        default: break;
    }
    return r;
}

void generateRoll (Pattern& p, int lane, const RollSettings& r)
{
    const int start = std::max (0, r.startStep), end = std::min (start + std::max (1, r.lengthSteps), patternLength (p));
    const double speed = std::clamp (r.speed, 0.25, 8.0);
    double phase = 0.0;
    int hits = 0;
    for (int i = start; i < end; ++i)
    {
        const double progress = end - start > 1 ? (i - start) / (end - start - 1.0) : 1.0;
        const auto n = static_cast<std::uint64_t> (i);
        phase += speed;
        int count = static_cast<int> (phase + 1e-9);        // below one hit per step the roll skips steps
        phase -= count;
        if (i == start && count == 0) count = 1;
        if (count == 0 || hash01 (r.seed, n, 21) >= r.density) continue;
        if (hash01 (r.seed, n, 22) < r.ratchetDensity * progress) count += 1 + static_cast<int> (2.0 * progress);
        if (r.randomness > 0.0 && hash01 (r.seed, n, 23) < 0.35 * r.randomness) count += 1;

        // Squaring makes the crescendo sound even: loudness perception is roughly logarithmic.
        const double shape = r.velocityEnd >= r.velocityStart ? progress * progress : 1.0 - (1.0 - progress) * (1.0 - progress);
        double velocity = lerp (r.velocityStart, r.velocityEnd, shape);
        velocity *= 1.0 + (0.3 * r.humanize + 0.4 * r.randomness) * (hash01 (r.seed, n, 24) - 0.5);
        const bool accent = r.accentEvery > 0 && hits % r.accentEvery == 0;
        if (auto* s = put (p, lane, i, velocity, count, accent))
            s->microTiming = static_cast<float> (r.humanize * 0.16 * (hash01 (r.seed, n, 25) - 0.5));
        ++hits;
    }
    if (r.finalImpact)
        put (p, r.finalLane, end < patternLength (p) ? end : 0, 1.0, 1, true);
}

// ------------------------------------------------------------------ cinematic patterns

const char* cinematicAlgorithmName (CinematicAlgorithm a)
{
    constexpr const char* names[] = { "Epic Crescendo", "Trailer Build", "Massive Final Impact", "Double Hit", "Slow War Drums",
                                      "Rapid Taiko", "Rhythmic Stutter", "Polyrhythmic Pulse", "Irregular Percussion", "Experimental Sequence" };
    const int i = static_cast<int> (a);
    return i >= 0 && i < static_cast<int> (CinematicAlgorithm::Count) ? names[i] : "";
}

void generateCinematic (Pattern& p, CinematicAlgorithm algorithm, const GeneratorSettings& g)
{
    clearPattern (p);
    const int length = patternLength (p);
    const double loud = 0.45 + 0.55 * g.intensity;
    const auto chance = [&] (int step, int purpose, double probability)
    {
        return hash01 (g.seed, static_cast<std::uint64_t> (step), static_cast<std::uint64_t> (purpose)) < probability;
    };

    switch (algorithm)
    {
        case CinematicAlgorithm::EpicCrescendo:
        {
            auto roll = RollSettings::forStyle (RollStyle::DramaticBuildUp);
            roll.lengthSteps = length - 4;
            roll.velocityEnd = loud;
            roll.ratchetDensity = g.complexity;
            roll.humanize = 0.2 + 0.6 * g.randomness;
            roll.finalLane = HybridImpact;
            roll.seed = g.seed;
            generateRoll (p, GrandTaiko, roll);
            for (int i = 0; i < length; i += 8)
                put (p, DeepTaiko, i, loud * lerp (0.4, 1.0, static_cast<double> (i) / length), 1, i % 16 == 0);
            for (int i = length / 2; i < length; i += 4)
                if (chance (i, 1, g.density)) put (p, WarDrum, i + 2, loud * 0.7);
            put (p, SubImpact, length - 4, 1.0);
            break;
        }
        case CinematicAlgorithm::TrailerBuild:
        {
            // Hits get twice as dense every quarter of the pattern.
            for (int i = 0; i < length; ++i)
            {
                const int quarter = std::min (3, i * 4 / length);
                const int spacing = 16 >> quarter;
                if (i % spacing == 0)
                    put (p, quarter < 2 ? BassDrum : GrandTaiko, i, loud * (0.55 + 0.15 * quarter), quarter == 3 && chance (i, 2, g.complexity) ? 2 : 1, i % 16 == 0);
                if (quarter > 0 && i % 8 == 4 && chance (i, 3, g.density))
                    put (p, HybridImpact, i, loud * 0.75);
                if (chance (i, 4, 0.2 * g.density * g.randomness + 0.05 * quarter))
                    put (p, MetalDrum, i, loud * 0.45);
            }
            putSwell (p, std::max (0, length - 16), std::min (16, length), 0.8);
            break;
        }
        case CinematicAlgorithm::MassiveFinalImpact:
        {
            const int impact = std::max (0, length - 16);
            put (p, GranCassa, 0, loud * 0.6);
            if (impact > 0)
                putSwell (p, std::max (0, impact - 12), std::min (12, impact), 0.9);
            for (int i = impact / 2; i < impact; i += 2)
                if (chance (i, 5, g.density)) put (p, WarDrum, i, loud * lerp (0.25, 0.8, static_cast<double> (i) / std::max (1, impact)));
            // One bass carries the impact, the others support it. Four full-level subs only cancel and overload.
            put (p, HybridImpact, impact, 1.0, 1, true);
            put (p, SubImpact, impact, 0.75);
            put (p, BoomPad, impact, 0.6);
            put (p, GranCassa, impact, 0.55);
            break;
        }
        case CinematicAlgorithm::DoubleHit:
            for (int i = 0; i < length; i += 16)
            {
                put (p, DoubleHitPad, i, loud, 1, true);
                put (p, HybridImpact, i, loud * 0.8);
                put (p, HybridImpact, i + 3, loud * 0.95);
                if (chance (i, 6, g.density)) put (p, DeepTaiko, i + 8, loud * 0.6);
                if (chance (i, 7, g.density * g.complexity)) put (p, DeepTaiko, i + 11, loud * 0.75);
                if (chance (i, 8, g.complexity)) put (p, FloorDrum, i + 14, loud * 0.5, 2);
            }
            break;
        case CinematicAlgorithm::SlowWarDrums:
            for (int i = 0; i < length; i += 8)
            {
                put (p, i % 16 == 0 ? DeepTaiko : WarDrum, i, loud * (i % 16 == 0 ? 1.0 : 0.75), 1, i % 32 == 0);
                if (i % 32 == 0) put (p, GranCassa, i, loud);
                if (chance (i, 9, g.density)) put (p, WarDrum, i + 6, loud * 0.45);
                if (chance (i, 10, g.density * g.complexity)) put (p, FloorDrum, i + 3, loud * 0.35);
            }
            break;
        case CinematicAlgorithm::RapidTaiko:
            for (int i = 0; i < length; ++i)
            {
                const bool accent = euclideanHit (i, 3 + static_cast<int> (4.0 * g.complexity), 16);
                if (accent || chance (i, 11, 0.35 + 0.65 * g.density))
                    put (p, GrandTaiko, i, loud * (accent ? 0.95 : 0.4 + 0.15 * hash01 (g.seed, static_cast<std::uint64_t> (i), 12)),
                         ! accent && chance (i, 13, 0.3 * g.complexity) ? 2 : 1, accent);
                if (i % 16 == 0) put (p, DeepTaiko, i, loud, 1, true);
                if (i % 16 == 10 && chance (i, 14, g.density)) put (p, DeepTaiko, i, loud * 0.8);
            }
            break;
        case CinematicAlgorithm::RhythmicStutter:
            for (int i = 0; i < length; i += 4)
            {
                if (! chance (i, 15, 0.4 + 0.6 * g.density)) continue;
                const int ratchets = 2 + static_cast<int> (hash01 (g.seed, static_cast<std::uint64_t> (i), 16) * (2.0 + 4.0 * g.complexity));
                if (auto* s = put (p, (i / 4) % 2 ? DistortedTaiko : MetalDrum, i, loud * 0.85, ratchets, i % 16 == 0))
                {
                    s->gate = static_cast<float> (0.75 - 0.4 * g.complexity);
                    s->setLock (StepLock::Pitch, std::round (6.0 * (hash01 (g.seed, static_cast<std::uint64_t> (i), 17) - 0.5) * (1.0 + g.randomness)));
                }
                if (i % 16 == 0) put (p, SubImpact, i, loud);
            }
            break;
        case CinematicAlgorithm::PolyrhythmicPulse:
        {
            const int b = 5 + static_cast<int> (std::round (g.complexity * 2.0));
            generatePolyrhythm (p, DeepTaiko, 3, GrandTaiko, 4, 4.0);
            generatePolyrhythm (p, FloorDrum, b, Timpani, 2, 4.0);
            for (const int lane : { static_cast<int> (FloorDrum), static_cast<int> (Timpani) })
                for (auto& s : p.lanes[static_cast<std::size_t> (lane)].steps)
                {
                    s.velocity = static_cast<float> (0.5 * loud);
                    s.probability = static_cast<float> (0.4 + 0.6 * g.density);
                }
            break;
        }
        case CinematicAlgorithm::IrregularPercussion:
        {
            constexpr int groups[] = { 3, 3, 2, 3, 2, 3, 5, 2 };    // uneven phrases instead of a steady pulse
            constexpr int voices[] = { WarDrum, FloorDrum, Timpani, MetalDrum, GrandTaiko };
            int i = 0, phrase = static_cast<int> (g.seed % 8);
            while (i < length)
            {
                const auto n = static_cast<std::uint64_t> (i);
                put (p, voices[static_cast<int> (hash01 (g.seed, n, 18) * 4.999)], i, loud * (0.6 + 0.4 * hash01 (g.seed, n, 19)), 1, phrase % 3 == 0);
                if (chance (i, 20, g.density * 0.7)) put (p, DeepTaiko, i + 1, loud * 0.4);
                i += groups[phrase++ % 8];
                if (chance (i, 21, 0.5 * g.randomness)) ++i;
            }
            put (p, DeepTaiko, 0, loud, 1, true);
            break;
        }
        case CinematicAlgorithm::ExperimentalSequence:
        default:
        {
            constexpr int lanes[] = { ExperimentalPad, MetalDrum, DistortedTaiko, ReversePad };
            constexpr int lengths[] = { 13, 11, 17, 31 };           // prime lengths: the texture hardly repeats
            for (int l = 0; l < 4; ++l)
            {
                const int pulses = std::max (1, static_cast<int> (lengths[l] * (0.12 + 0.4 * g.density) / (l == 3 ? 4 : 1)));
                generateEuclidean (p, lanes[l], pulses, lengths[l], l * 2, static_cast<float> (loud * 0.8));
                auto& lane = p.lanes[static_cast<std::size_t> (lanes[l])];
                lane.settings.humanize = static_cast<float> (g.randomness);
                lane.settings.ratchetRandom = static_cast<float> (0.35 * g.complexity);
                if (l == 1) lane.settings.direction = PlayDirection::PingPong;
                for (std::size_t i = 0; i < static_cast<std::size_t> (lengths[l]); ++i)
                    if (lane.steps[i].enabled)
                    {
                        lane.steps[i].setLock (StepLock::Pitch, std::round (24.0 * (hash01 (g.seed, i, 22) - 0.5) * g.complexity));
                        lane.steps[i].setLock (StepLock::Pan, 1.4 * (hash01 (g.seed, i, 23) - 0.5));
                        lane.steps[i].setLock (StepLock::Morph, hash01 (g.seed, i, 24) * g.intensity);
                    }
            }
            for (int i = 0; i < length; i += 16) put (p, SubImpact, i, loud);
            break;
        }
    }
}

// ------------------------------------------------------------------ editing

void variatePattern (Pattern& p, double amount, std::uint64_t seed)
{
    for (int lane = 0; lane < kNumLanes; ++lane)
        for (int i = 0; i < kMaxSteps; ++i)
        {
            auto& s = *stepAt (p, lane, i);
            if (! s.enabled) continue;
            const auto a = static_cast<std::uint64_t> (lane), b = static_cast<std::uint64_t> (i);
            s.velocity = static_cast<float> (std::clamp (s.velocity * (1.0 + 0.7 * amount * (hash01 (seed, a, b, 1) - 0.5)), 0.05, 1.0));
            s.microTiming = static_cast<float> (std::clamp (s.microTiming + 0.12 * amount * (hash01 (seed, a, b, 2) - 0.5), -0.5, 0.5));
            if (hash01 (seed, a, b, 3) < 0.2 * amount && ! s.accent)
                s.ratchets = static_cast<std::uint8_t> (s.ratchets > 1 ? 1 : 2);
        }
}

void mutatePattern (Pattern& p, double amount, std::uint64_t seed)
{
    for (int lane = 0; lane < kNumLanes; ++lane)
    {
        const int length = laneLength (p, lane);
        int hits = 0;
        for (int i = 0; i < length; ++i) hits += stepAt (p, lane, i)->enabled;
        if (hits == 0) continue;                                    // silent lanes stay silent
        const double density = static_cast<double> (hits) / length;
        const auto a = static_cast<std::uint64_t> (lane);
        for (int i = 0; i < length; ++i)
        {
            auto& s = *stepAt (p, lane, i);
            const auto b = static_cast<std::uint64_t> (i);
            const double protectedBeat = i % 16 == 0 ? 0.15 : 1.0;  // the downbeat rarely changes
            if (hash01 (seed, a, b, 31) >= amount * 0.5 * protectedBeat) continue;
            const double what = hash01 (seed, a, b, 32);
            if (s.enabled && what < 0.4)
                s.enabled = false;
            else if (s.enabled && what < 0.7 && i + 1 < length && ! stepAt (p, lane, i + 1)->enabled)
            {
                *stepAt (p, lane, i + 1) = s;
                s = Step {};
                ++i;
            }
            else if (! s.enabled && what < 1.6 * density)
                put (p, lane, i, 0.35 + 0.5 * hash01 (seed, a, b, 33));
        }
    }
}

void rotateLane (Pattern& p, int lane, int steps)
{
    if (lane < 0 || lane >= kNumLanes) return;
    const int length = laneLength (p, lane);
    steps = ((steps % length) + length) % length;
    auto& s = p.lanes[static_cast<std::size_t> (lane)].steps;
    std::rotate (s.begin(), s.begin() + (length - steps), s.begin() + length);
}

void applyGroove (Pattern& p, GrooveTemplate groove, float amount)
{
    auto& s = p.settings;
    s.grooveAmount = std::clamp (amount, 0.0f, 1.0f);
    for (std::size_t i = 0; i < 16; ++i)
    {
        const bool beat = i % 4 == 0, eighth = i % 2 == 0;
        float timing = 0.0f, velocity = 0.0f;
        switch (groove)
        {
            case GrooveTemplate::LaidBack:      timing = beat ? 0.04f : eighth ? 0.12f : 0.16f; velocity = beat ? 0.05f : -0.15f; break;
            case GrooveTemplate::Pushed:        timing = beat ? 0.0f : -0.10f; velocity = eighth ? 0.0f : -0.10f; break;
            case GrooveTemplate::HeavyDownbeat: velocity = i == 0 ? 0.3f : i == 8 ? 0.1f : beat ? -0.1f : -0.3f; break;
            case GrooveTemplate::TaikoShuffle:  timing = i % 4 == 3 ? 0.30f : i % 4 == 1 ? 0.10f : 0.0f; velocity = beat ? 0.2f : i % 4 == 3 ? 0.05f : -0.25f; break;
            default: break;
        }
        s.grooveTiming[i] = timing;
        s.grooveVelocity[i] = velocity;
    }
}
} // namespace titan
