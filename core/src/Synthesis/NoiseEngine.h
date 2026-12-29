// ENGINE 4 - NOISE. Six procedural noise sources with their own envelope and filter.
#pragma once

#include "Effects/Filters.h"
#include "Utilities/Math.h"

namespace titan
{
class NoiseEngine
{
public:
    enum Type { White, Pink, Brown, Filtered, Metallic, Granular };

    void prepare (double sampleRate) { fs = sampleRate; }
    void start (const double* p, Random& random);
    void update (const double* p, double pitchRatio, double decayScale, bool hold, int numSamples);
    void render (double* left, double* right, int numSamples, Random& random);
    double level() const { return amplitude; }

private:
    double source (int channel, Random& random);
    double granular (Random& random);

    struct Grain { double phase = 0, increment = 0, position = 1, step = 0, gain = 0; };

    double fs = 48000.0;
    int    type = 0, filterType = 0;
    double density = 1.0, colour = 0.0, sparseGain = 1.0;
    double hitCutoffScale = 1.0, textureAmount = 0.0;
    double time = 0.0, envelopeTime = 0.0;
    double amplitude = 0.0, amplitudeStep = 0.0;
    double flutter = 0.0, flutterDepth = 0.0, flutterTarget = 0.0;
    double metalPhase[6] {}, metalIncrement[6] {};
    double pink[2][3] {}, brown[2] {}, tilt[2] {};
    Grain  grains[8];
    double grainChance = 0.0, grainPitch = 1000.0;
    SvfCoefficients coefficients, sourceBand;
    Svf    filter[2], sourceFilter[2];
    unsigned flutterCounter = 0;
    bool   first = true;
};
} // namespace titan
