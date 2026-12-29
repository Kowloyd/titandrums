// The ten effects with free order, bypass, dry/wet and a parallel path. Audio thread only.
#pragma once

#include "Effects/Dynamics.h"
#include "Effects/Filters.h"
#include "Effects/Oversampler.h"
#include "Effects/Reverb.h"
#include "titan/ParameterList.h"

#include <array>

namespace titan
{
class FxRack
{
public:
    void prepare (double sampleRate);
    void reset();
    int  latency() const { return limiter.latency(); }  // constant, whether or not the limiter is on

    /** Control-rate update, every kControlInterval samples. globals: smoothed global parameters. */
    void update (const double* globals);

    /** In-place. send: reverb send signal of the voices. */
    void process (double* left, double* right, const double* sendLeft, const double* sendRight, int numSamples);

private:
    void processEffect (int effect, double* l, double* r, const double* sendL, const double* sendR, int n);
    void readRouting (const double* globals);

    struct Ramp { double value = 0, step = 0; };
    struct Routing
    {
        std::array<int, fx::Count> order {};
        std::array<int, fx::Count> path {};
        bool operator== (const Routing&) const = default;
    };

    double fs = 48000.0;
    const double* g = nullptr;
    Routing routing, wantedRouting;
    double duck = 1.0;                       // fades the rack out and in while the order changes
    std::array<Ramp, fx::Count> amount {};   // on * mix, click free

    TransientShaper transient;
    TwoBandSplitter saturationSplit, tubeSplit;
    DriveLeveler saturationLevel, tubeLevel, distortionLevel[3];
    Oversampled saturation[2], tube[2], distortion[2][3];
    double satLowpass[2] {}, satCoefficient = 1.0, tubeDc[2] {}, tubeDcCoefficient = 0.001;
    ThreeBandSplitter distortionBands, compressorBands;
    double crushHold[2] {}, crushPhase = 1.0;
    BandCompressor compressors[3];
    BiquadCoefficients eqCoefficients[4];
    Biquad eq[2][4];
    ReverbProcessor reverb;
    SvfCoefficients monoCoefficients;
    Svf monoFilter;
    LookaheadLimiter limiter;
    double limiterDc[2] {}, limiterDcCoefficient = 0.0;

    // derived once per control tick
    double satGain = 1, satMakeup = 1, tubeGain = 1, tubeBias = 0, tubeMakeup = 1, mbdGain[3] { 1, 1, 1 }, mbdMakeup[3] { 1, 1, 1 };
    double crushLevels = 1, crushStep = 1, compMakeup = 1, limGain = 1, limCeiling = 1;
};
} // namespace titan
