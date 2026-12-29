// ENGINE 3 - SUB. Phase-continuous low oscillator with its own pitch and amplitude envelopes.
#pragma once

#include "Utilities/Math.h"
#include "titan/ParameterList.h"

namespace titan
{
class SubEngine
{
public:
    void prepare (double sampleRate) { fs = sampleRate; }
    void start (const double* p, double freePhase);

    /** Control-rate update for the following numSamples. pitchEnvelope: ENV 2 level. hold: decay is paused. */
    void update (const double* p, double pitchRatio, double decayScale, double pitchEnvelope, bool hold, int numSamples);
    void render (double* left, double* right, int numSamples);

    double frequency() const { return increment * fs; }
    double level() const { return amplitude; }

private:
    double waveform (double phase) const;

    double fs = 48000.0;
    double phase = 0.0, increment = 0.0, incrementStep = 0.0;
    double time = 0.0, amplitudeTime = 0.0;
    double amplitude = 0.0, amplitudeStep = 0.0;
    double shape = 0.0, harmonics = 0.0, drive = 1.0, driveGain = 1.0, width = 0.0;
    int    wave = 0;
    bool   first = true;
};
} // namespace titan
