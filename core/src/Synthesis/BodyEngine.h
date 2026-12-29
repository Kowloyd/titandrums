// ENGINE 1 - BODY. A modal model of a two-headed drum.
//
// Coupled resonators are solved analytically: two coupled heads behave like pairs of independent
// normal modes with split frequencies, and the air cavity adds its own low modes. The bank contains
// those normal modes, so it is unconditionally stable for every coupling amount (no feedback path).
#pragma once

#include "Utilities/Realtime.h"

#include <array>
#include <cstdint>

namespace titan
{
class BodyEngine
{
public:
    static constexpr int MaxModes = 48;       // 32 batter head + 8 split partners + 3 cavity, rounded to 4

    void prepare (double sampleRate);
    void start (const double* p, std::uint64_t hitSeed);

    /** Control-rate update. p: effective pad parameters. pitchRatio multiplies every frequency.
        hold: 0 normal, 1 infinite decay, 2 freeze. modeLimit: upper mode count under CPU pressure. */
    void update (const double* p, double pitchRatio, double decayScale, double force, int hold, int modeLimit);

    /** Drives the bank with excitation[n] and writes stereo output. */
    void render (const double* excitation, double* left, double* right, int numSamples);

    double energy() const { return smoothedEnergy; }
    int    activeModes() const { return numGroups * 4; }

private:
    void rebuildLayout (const double* p, int modeLimit);

    using Lanes = std::array<Vec4, MaxModes / 4>;
    Lanes re {}, im {}, cosine {}, sine {}, input {}, outLeft {}, outRight {};
    std::array<double, MaxModes> ratio {}, lossFactor {}, jitter {};
    std::array<double, 14> layoutKey {};
    double fs = 48000.0, inverseFs = 1.0 / 48000.0;
    double smoothedEnergy = 0.0, pendingPeak = 0.0;
    int    pendingSamples = 0;
    double lastFundamental = 0.0, lastDecay = 0.0;
    int numModes = 0, numGroups = 0;
};
} // namespace titan
