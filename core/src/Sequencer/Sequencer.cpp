#include "Sequencer/Sequencer.h"

#include "Utilities/Math.h"

namespace titan
{
namespace
{
constexpr double kTiny = 1.0e-9;
constexpr double kJumpTolerance = 1.0e-3;   // quarter notes: 0.5 ms at 120 BPM
constexpr double kForever = 1.0e12;

double nextGridLine (double ppq, double grid, double offset)
{
    return offset + std::ceil ((ppq - offset) / grid - 1.0e-6) * grid;
}
} // namespace

int laneStepIndex (long long ordinal, int length, PlayDirection direction, int rotation, std::uint64_t seed)
{
    length = std::max (1, length);
    const auto wrap = [] (long long value, long long size) { return static_cast<int> (((value % size) + size) % size); };
    int index = 0;
    switch (direction)
    {
        case PlayDirection::Forward: index = wrap (ordinal, length); break;
        case PlayDirection::Reverse: index = length - 1 - wrap (ordinal, length); break;
        case PlayDirection::PingPong:
        {
            const int cycle = std::max (1, 2 * length - 2);
            index = wrap (ordinal, cycle);
            if (index >= length)
                index = cycle - index;
            break;
        }
        case PlayDirection::Random:
            index = std::min (length - 1, static_cast<int> (hash01 (seed, 0xD1CE, static_cast<std::uint64_t> (ordinal)) * length));
            break;
    }
    return wrap (static_cast<long long> (index) - rotation, length);
}

void Sequencer::reset()
{
    origin = 0.0;
    switchTime = -1.0;
    requestedPattern = pendingPattern = -1;
    restartRequested = fillRequested = false;
    fillEnd = -1.0;
    suppressUntil.fill (-1.0);
    numHits = 0;
}

void Sequencer::applyRequests (double from, bool jumped, const SequencerSettings& settings)
{
    if (jumped)
    {
        // After a relocation patterns line up with song position zero, so every take sounds the same.
        origin = 0.0;
        fillEnd = -1.0;
        suppressUntil.fill (-1.0);
        if (pendingPattern >= 0)
        {
            state->selectedPattern = pendingPattern;
            pendingPattern = -1;
        }
    }
    if (restartRequested)
    {
        origin = from;
        restartRequested = false;
    }
    if (requestedPattern >= 0)
    {
        pendingPattern = requestedPattern;
        requestedPattern = -1;
        const double length = state->patterns[static_cast<std::size_t> (state->selectedPattern)].settings.lengthPpq();
        switch (settings.switchQuantize)
        {
            case 0:  switchTime = from; break;
            case 1:  switchTime = nextGridLine (from, 1.0, 0.0); break;
            case 2:  switchTime = nextGridLine (from, settings.barLength, settings.barStart); break;
            default: switchTime = nextGridLine (from, length, origin); break;
        }
        if (jumped)
            switchTime = from;
    }
    if (fillRequested)
    {
        // The fill replaces the rest of the current bar and keeps the running kit assignment.
        fillRequested = false;
        fillStart = nextGridLine (from + kTiny, settings.barLength, settings.barStart) - settings.barLength;
        fillEnd = fillStart + settings.barLength;
        const auto& running = state->patterns[static_cast<std::size_t> (std::clamp (playingPattern, 0, kNumPatterns - 1))];
        const int steps = std::clamp (static_cast<int> (std::lround (settings.barLength / kBaseStepPpq)), 1, kMaxSteps);
        fillPattern.settings = running.settings;
        fillPattern.settings.length = steps;
        for (std::size_t lane = 0; lane < fillPattern.lanes.size(); ++lane)
        {
            fillPattern.lanes[lane].settings = LaneSettings {};
            fillPattern.lanes[lane].settings.pad = running.lanes[lane].settings.pad;
            fillPattern.lanes[lane].settings.mute = running.lanes[lane].settings.mute;
            fillPattern.lanes[lane].steps.fill (Step {});
        }
        fillSettings.seed = mix64 (fillSettings.seed + static_cast<std::uint64_t> (std::llround (fillStart * 960.0)));
        generateFill (fillPattern, 0, steps, fillSettings);
    }
}

Sequencer::Section Sequencer::resolveArrangement (double ppq, const SequencerSettings& settings)
{
    const bool song = settings.mode == 2;
    const ArrangementEntry* entries = song ? state->song.data() : state->chain.data();
    const int count = std::clamp (song ? state->songLength : state->chainLength, 0, song ? kMaxSections : kMaxChain);
    const auto lengthOf = [&] (int i)
    {
        const auto& e = entries[i];
        return state->patterns[static_cast<std::size_t> (std::clamp (e.pattern, 0, kNumPatterns - 1))].settings.lengthPpq() * std::max (1, e.repeats);
    };

    double total = 0.0, loopFrom = 0.0, loopTo = 0.0;
    for (int i = 0; i < count; ++i)
    {
        if (i == state->songLoopStart) loopFrom = total;
        total += lengthOf (i);
        if (i + 1 == state->songLoopEnd) loopTo = total;
    }
    if (count == 0 || ppq < 0.0)
        return { nullptr, nullptr, 0, ppq, count == 0 ? kForever : 0.0 };

    // base: how far the arrangement itself is shifted by completed loops
    double base = 0.0;
    if (! song)
        base = std::floor ((ppq + kTiny) / total) * total;
    else if (state->songLoop && loopTo > loopFrom && ppq + kTiny >= loopTo)
        base = (std::floor ((ppq + kTiny - loopTo) / (loopTo - loopFrom)) + 1.0) * (loopTo - loopFrom);

    double start = base;
    for (int i = 0; i < count; ++i)
    {
        const double end = start + lengthOf (i);
        if (ppq + kTiny < end)
        {
            const auto& e = entries[i];
            const int index = std::clamp (e.pattern, 0, kNumPatterns - 1);
            return { &state->patterns[static_cast<std::size_t> (index)], &state->scenes[static_cast<std::size_t> (std::clamp (e.scene, 0, kNumScenes - 1))], index, start, end };
        }
        start = end;
    }
    return { nullptr, nullptr, 0, ppq, kForever };         // the song is over
}

Sequencer::Section Sequencer::resolve (double ppq, const SequencerSettings& settings)
{
    if (fillEnd > ppq + kTiny && ppq + kTiny >= fillStart)
        return { &fillPattern, nullptr, playingPattern, fillStart, fillEnd };

    Section section;
    if (settings.mode != 0)
        section = resolveArrangement (ppq, settings);
    else
    {
        if (pendingPattern >= 0 && ppq + kTiny >= switchTime)
        {
            state->selectedPattern = pendingPattern;
            pendingPattern = -1;
            origin = switchTime;
        }
        const int index = std::clamp (state->selectedPattern, 0, kNumPatterns - 1);
        section = { &state->patterns[static_cast<std::size_t> (index)], nullptr, index, origin, pendingPattern >= 0 ? switchTime : kForever };
    }

    if (section.pattern != nullptr && section.pattern->settings.resetLanesOnLoop && ppq >= section.start)
    {
        const double length = section.pattern->settings.lengthPpq();
        section.start += std::floor ((ppq - section.start + kTiny) / length) * length;
        section.end = std::min (section.end, section.start + length);
    }
    if (fillEnd > ppq + kTiny)              // a fill that starts later
        section.end = std::min (section.end, fillStart);
    return section;
}

int Sequencer::process (const TimeWindow& window, const SequencerSettings& settings)
{
    numHits = 0;
    if (state == nullptr || window.to <= window.from)
        return 0;
    applyRequests (window.from, window.jumped, settings);

    double from = window.from;
    bool jumped = window.jumped;
    for (int guard = 0; from < window.to && guard < 64; ++guard)
    {
        const auto section = resolve (from, settings);
        const double to = std::min (window.to, std::max (section.end, from + kTiny));
        if (section.pattern != nullptr)
        {
            playingPattern = section.index;
            const int length = std::max (1, section.pattern->settings.length);
            playingStep = static_cast<int> (static_cast<long long> (std::floor ((from - section.start) / kBaseStepPpq + 1.0e-6)) % length);
            scan (section, from, to, jumped, window, settings);
        }
        from = to;
        jumped = false;
    }

    // insertion sort: a handful of elements, no allocation, stable for simultaneous hits
    for (int i = 1; i < numHits; ++i)
    {
        const auto item = hits[static_cast<std::size_t> (i)];
        int j = i - 1;
        for (; j >= 0 && hits[static_cast<std::size_t> (j)].sampleOffset > item.sampleOffset; --j)
            hits[static_cast<std::size_t> (j + 1)] = hits[static_cast<std::size_t> (j)];
        hits[static_cast<std::size_t> (j + 1)] = item;
    }
    return numHits;
}

void Sequencer::scan (const Section& section, double from, double to, bool jumped, const TimeWindow& window, const SequencerSettings& settings)
{
    const auto& pattern = *section.pattern;
    const auto& global = pattern.settings;
    const auto sectionKey = static_cast<std::uint64_t> (std::llround (section.start * 960.0));
    bool anySolo = false;
    for (const auto& lane : pattern.lanes)
        anySolo |= lane.settings.solo;

    for (int laneIndex = 0; laneIndex < kNumLanes; ++laneIndex)
    {
        const auto& lane = pattern.lanes[static_cast<std::size_t> (laneIndex)];
        const auto& s = lane.settings;
        playingLaneSteps[static_cast<std::size_t> (laneIndex)] = -1;
        if (s.mute || (anySolo && ! s.solo) || (section.scene != nullptr && ((section.scene->muteMask >> laneIndex) & 1)))
            continue;

        const double stepLength = s.stepLengthPpq();
        const int length = std::clamp (s.length > 0 ? s.length : global.length, 1, kMaxSteps);
        const double swing = std::clamp ((s.swing >= 0.0f ? s.swing : global.swing) + settings.swing, 0.0, 1.0);
        const std::uint64_t laneSeed = (static_cast<std::uint64_t> (global.seed) << 8) | static_cast<std::uint64_t> (laneIndex);

        if (const auto running = static_cast<long long> (std::floor ((from - section.start) / stepLength + 1.0e-6)); running >= 0)
            playingLaneSteps[static_cast<std::size_t> (laneIndex)] = laneStepIndex (running, length, s.direction, s.rotation, laneSeed);

        // Every event of step n lies inside [n - 0.5, n + 1) steps.
        const auto firstStep = std::max (0LL, static_cast<long long> (std::floor ((from - section.start) / stepLength)) - 1);
        const auto lastStep = static_cast<long long> (std::floor ((to - section.start) / stepLength)) + 1;

        for (long long n = firstStep; n <= lastStep; ++n)
        {
            const double nominal = section.start + static_cast<double> (n) * stepLength;
            if (nominal > section.end - kTiny)
                break;
            const int index = laneStepIndex (n, length, s.direction, s.rotation, laneSeed);
            const auto& step = lane.steps[static_cast<std::size_t> (index)];
            if (! step.enabled || nominal < suppressUntil[static_cast<std::size_t> (laneIndex)])
                continue;

            const auto count = static_cast<std::uint64_t> (n) + (sectionKey << 20);
            const auto random = [&] (std::uint64_t purpose) { return hash01 (laneSeed, count, purpose); };

            double chance = step.probability * s.density * settings.density;
            if (section.scene != nullptr)
                chance *= section.scene->densityScale;
            if (chance < 1.0 && random (1) >= chance)
                continue;

            const auto groove = static_cast<std::size_t> (n & 15);
            double offset = step.microTiming + ((n & 1) ? 0.5 * swing : 0.0)
                          + global.grooveAmount * global.grooveTiming[groove]
                          + s.humanize * 0.12 * (2.0 * random (2) - 1.0);
            offset = std::clamp (offset, -0.5, 0.9);

            int ratchets = std::clamp (static_cast<int> (step.ratchets), 1, 8);
            if (s.ratchetRandom > 0.0f && random (3) < s.ratchetRandom)
                ratchets = std::max (ratchets, 2 + static_cast<int> (random (4) * 3.0));

            double velocity = step.velocity * (1.0 + global.grooveAmount * global.grooveVelocity[groove])
                            * (1.0 + s.humanize * 0.35 * (2.0 * random (5) - 1.0));
            if (section.scene != nullptr)
                velocity *= section.scene->velocityScale * (1.0 + section.scene->variation * (2.0 * random (6) - 1.0));
            if (step.accent)
                velocity = velocity * 1.25 + 0.1;

            // Ratchets divide what is left of the step, so they never run into the next one.
            const double first = nominal + offset * stepLength;
            const double spacing = (1.0 - std::max (0.0, offset)) * stepLength / ratchets;
            for (int r = 0; r < ratchets; ++r)
            {
                double time = std::max (first + r * spacing, section.start);
                if (jumped && time < from - kTiny && r == 0 && nominal >= from - kJumpTolerance)
                    time = from;            // early hits, and hosts that report 0.0004 instead of 0 after a jump
                // Both limits are shifted by the same hair: accumulated rounding can no longer pull an
                // event into the window before its own, and neighbouring windows still touch exactly.
                if (time < from - kTiny || time >= to - kTiny || numHits >= MaxHitsPerWindow)
                    continue;

                auto& hit = hits[static_cast<std::size_t> (numHits++)];
                hit.ppq = time;
                hit.sampleOffset = std::clamp (static_cast<int> ((time - window.from) / (window.to - window.from) * window.samples + 1.0e-6), 0, window.samples - 1);
                hit.lane = laneIndex;
                hit.pad = std::clamp (s.pad, 0, kNumPads - 1);
                hit.velocity = std::clamp (velocity * (ratchets > 1 ? 0.8 + 0.2 * (r + 1.0) / ratchets : 1.0), 0.0, 1.0);
                hit.gatePpq = step.gate < 0.999f ? std::max (0.02, step.gate * spacing) : 0.0;
                hit.position = length > 1 ? index / (length - 1.0) : 0.0;
                hit.pitchOffset = section.scene != nullptr ? section.scene->pitchOffset : 0.0;
                hit.step = &step;
            }
        }
    }
}

RecordedStep Sequencer::record (int padIndex, double velocity, double ppq, bool quantize, const SequencerSettings& settings)
{
    RecordedStep result;
    if (state == nullptr)
        return result;
    const auto section = resolve (ppq, settings);
    if (section.pattern == nullptr || section.pattern == &fillPattern)
        return result;

    auto& pattern = state->patterns[static_cast<std::size_t> (section.index)];
    for (int laneIndex = 0; laneIndex < kNumLanes; ++laneIndex)
    {
        auto& lane = pattern.lanes[static_cast<std::size_t> (laneIndex)];
        if (lane.settings.pad != padIndex)
            continue;
        const double stepLength = lane.settings.stepLengthPpq();
        const double exact = (ppq - section.start) / stepLength;
        const auto ordinal = std::max (0LL, static_cast<long long> (std::llround (exact)));
        const int length = std::clamp (lane.settings.length > 0 ? lane.settings.length : pattern.settings.length, 1, kMaxSteps);
        const int index = laneStepIndex (ordinal, length, lane.settings.direction, lane.settings.rotation,
                                         (static_cast<std::uint64_t> (pattern.settings.seed) << 8) | static_cast<std::uint64_t> (laneIndex));
        auto& step = lane.steps[static_cast<std::size_t> (index)];
        step.enabled = true;
        step.velocity = static_cast<float> (velocity);
        step.microTiming = quantize ? 0.0f : static_cast<float> (std::clamp (exact - static_cast<double> (ordinal), -0.5, 0.5));
        suppressUntil[static_cast<std::size_t> (laneIndex)] = section.start + (static_cast<double> (ordinal) + 0.5) * stepLength;
        return { section.index, laneIndex, index, step };
    }
    return result;
}
} // namespace titan
