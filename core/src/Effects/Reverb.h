// Algorithmic reverb: pre-delay, four diffusers per side, eight-line feedback delay network with an
// orthogonal (Hadamard) matrix. The matrix preserves energy, so every line gain below 1 is stable.
#pragma once

#include "Utilities/Math.h"

#include <array>
#include <vector>

namespace titan
{
class ReverbProcessor
{
public:
    void prepare (double sampleRate);       // allocates all delay memory
    void reset();
    void set (double size, double decaySeconds, double preDelayMs, double dampHz, double lowCutHz, double modulation);
    void process (double inLeft, double inRight, double& outLeft, double& outRight);

private:
    struct DelayLine
    {
        std::vector<double> data;
        std::size_t mask = 0, position = 0;
        void allocate (double samples);
        void clear() { std::fill (data.begin(), data.end(), 0.0); }
        void write (double x) { data[position] = x; position = (position + 1) & mask; }
        double read (double delay) const;                  // linear interpolation, delay >= 1
    };

    static constexpr int NumLines = 8;
    double fs = 48000.0;
    DelayLine preDelay[2], diffusers[8], lines[NumLines];
    std::array<double, NumLines> length {}, targetLength {}, gain {}, dampState {}, lfoPhase {};
    double preDelaySamples = 1.0, damp = 1.0, lowCut = 0.0, modDepth = 0.0;
    double lowCutState[2] {};
};
} // namespace titan
