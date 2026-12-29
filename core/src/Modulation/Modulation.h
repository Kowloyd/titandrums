// Modulation: shared performance state, morphing and the 16-slot matrix.
//
// Order in which the value of a pad parameter is built (every control tick):
//   1. base value        host automation, MIDI CC, GUI, preset
//   2. morph             offset towards the four identities
//   3. step lock         REPLACES the result of 1 and 2 for the hit that carries the lock
//   4. modulation matrix ADDS to the result of 3
//   5. global impact     scales force, hardness, sub and distortion
//   6. clamp             to the legal range of the parameter
// A lock is therefore always respected as the new centre, and modulation keeps moving around it.
#pragma once

#include "titan/Parameters.h"
#include "titan/Sequence.h"

#include <array>
#include <cmath>

namespace titan
{
/** Everything the voices share. Owned and written by the audio thread. */
struct PerformanceState
{
    const double* parameters = nullptr;     // smoothed globals followed by the pads
    double sampleRate = 48000.0;
    double bpm = 120.0;
    double modWheel = 0.0, aftertouch = 0.0, pitchBend = 0.0;  // bend in semitones
    std::array<double, 128> controllers {};
    std::array<double, 128> keyPressure {};
    std::array<double, lfo::NumLfos> lfoCycles {};             // free-running phases
    std::array<double, kNumPads> subPhase {};                  // free-running sub oscillators
    int modeLimit = 32;                                        // lowered by the load guard

    double global (int g) const          { return parameters[g]; }
    const double* pad (int index) const  { return parameters + padParameter (index, 0); }
};

/** Compact range data for the hot path. */
struct FastRange
{
    double minimum = 0, maximum = 1, logRatio = 0;      // logRatio 0: linear
    bool   discrete = false;

    double toNormalised (double v) const
    {
        return logRatio != 0.0 ? std::log (v / minimum) / logRatio : (v - minimum) / (maximum - minimum);
    }
    double fromNormalised (double n) const
    {
        n = n < 0.0 ? 0.0 : n > 1.0 ? 1.0 : n;
        return logRatio != 0.0 ? minimum * std::exp (n * logRatio) : minimum + n * (maximum - minimum);
    }
    double clamp (double v) const { return v < minimum ? minimum : v > maximum ? maximum : v; }
};
const FastRange& padRange (int padParameterIndex);

inline constexpr int kNumDestinations = 20;             // including "Off"
int padParameterForDestination (int destination);

/** Values that differ between voices. */
struct VoiceSources
{
    double envelope[4] {}, lfoValue[4] {};
    double velocity = 0, random = 0, sequencerPosition = 0, sequencerAccent = 0, morphX = 0, morphY = 0;
    int    note = 0;
};

class VoiceModulation
{
public:
    void start (std::uint64_t hitSeed);

    /** Writes the effective parameters of the pad for this voice. seconds: time since the previous call. */
    void evaluate (const PerformanceState&, int padIndex, const Step* locks, double velocityMorph, VoiceSources&, double seconds, double* effective);

private:
    std::array<double, kNumDestinations> smoothed {};
    double randomX = 0, randomY = 0;
    bool first = true;
};
} // namespace titan
