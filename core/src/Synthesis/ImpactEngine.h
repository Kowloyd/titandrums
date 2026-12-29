// ENGINE 2 - IMPACT. Generates the force that excites the body plus the audible contact sound.
#pragma once

#include "Utilities/Math.h"

namespace titan
{
class ImpactEngine
{
public:
    void prepare (double sampleRate) { fs = sampleRate; }

    /** p: effective pad parameters, force and hardness already include velocity. */
    void start (const double* p, double force, double hardness, Random& random);
    void stop() { finished = true; }
    bool isActive() const { return ! finished; }

    /** Adds the force signal to excitation and writes the contact sound to direct. */
    void render (double* excitation, double* direct, int numSamples, Random& random);

private:
    struct Strike { double begin = 0, length = 1, gain = 0; };

    double fs = 48000.0;
    Strike strikes[3];
    int    numStrikes = 0;
    double position = 0.0;          // samples since the hit
    double endPosition = 0.0;
    double areaGain = 0.0;          // makes the force pulse integrate to `gain`
    double shape = 1.0;
    double noiseMix = 0.0;
    double chirpAmount = 0.0, chirpPhase = 0.0, chirpHigh = 0.0, chirpDecay = 0.0, chirpSweep = 0.0;
    double lowpass = 0.0, lowpassState = 0.0, highpassState = 0.0, highpass = 0.0;
    double contactGain = 0.0;
    bool   finished = true;
};
} // namespace titan
