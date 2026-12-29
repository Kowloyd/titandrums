// The realtime sequencer. It computes events directly from the musical position instead of counting
// steps, so host jumps, loops and tempo changes cannot bring it out of sync.
#pragma once

#include "Timing/TransportTracker.h"
#include "titan/Sequence.h"

#include <array>

namespace titan
{
struct SequencerHit
{
    int    sampleOffset = 0;
    int    lane = 0, pad = 0;
    double ppq = 0.0;
    double velocity = 0.0;
    double gatePpq = 0.0;           // 0 = ring out
    double position = 0.0;          // 0..1 inside the lane
    double pitchOffset = 0.0;
    const Step* step = nullptr;     // valid until the next edit is applied
};

struct SequencerSettings
{
    int    mode = 0;                // 0 pattern, 1 chain, 2 song
    int    switchQuantize = 2;      // 0 immediate, 1 beat, 2 bar, 3 pattern end
    double swing = 0.0;             // added to the pattern swing
    double density = 1.0;
    double barLength = 4.0, barStart = 0.0;
};

struct RecordedStep { int pattern = -1, lane = 0, step = 0; Step data; };

class Sequencer
{
public:
    static constexpr int MaxHitsPerWindow = 256;

    void reset();
    void setState (TitanSequencerState* newState) { state = newState; }

    void requestPattern (int index)     { requestedPattern = std::clamp (index, 0, kNumPatterns - 1); }
    void requestRestart()               { restartRequested = true; }
    void requestFill (const GeneratorSettings& settings) { fillSettings = settings; fillRequested = true; }

    /** Finds all hits inside the window. Returns their number, sorted by time. */
    int process (const TimeWindow&, const SequencerSettings&);
    const SequencerHit& hit (int i) const { return hits[static_cast<std::size_t> (i)]; }

    /** Writes a played note into the running pattern. pattern is -1 when no lane plays that pad. */
    RecordedStep record (int padIndex, double velocity, double ppq, bool quantize, const SequencerSettings&);

    int    currentPattern() const { return playingPattern; }
    int    currentStep() const { return playingStep; }
    int    laneStep (int lane) const { return playingLaneSteps[static_cast<std::size_t> (lane)]; }

private:
    struct Section { const Pattern* pattern = nullptr; const Scene* scene = nullptr; int index = 0; double start = 0, end = 0; };

    Section resolve (double ppq, const SequencerSettings&);
    Section resolveArrangement (double ppq, const SequencerSettings&);
    void scan (const Section&, double from, double to, bool jumped, const TimeWindow& window, const SequencerSettings&);
    void applyRequests (double from, bool jumped, const SequencerSettings&);

    TitanSequencerState* state = nullptr;
    std::array<SequencerHit, MaxHitsPerWindow> hits {};
    int numHits = 0;

    double origin = 0.0;                    // where the current pattern started
    double switchTime = -1.0;
    int    requestedPattern = -1, pendingPattern = -1;
    bool   restartRequested = false;

    Pattern fillPattern;
    GeneratorSettings fillSettings;
    bool   fillRequested = false;
    double fillStart = 0.0, fillEnd = -1.0;

    std::array<double, kNumLanes> suppressUntil {};  // stops a freshly recorded step from sounding twice
    int playingPattern = 0, playingStep = 0;
    std::array<int, kNumLanes> playingLaneSteps {};
};

/** Maps a running step count to the step index of a lane. */
int laneStepIndex (long long ordinal, int length, PlayDirection direction, int rotation, std::uint64_t seed);
} // namespace titan
