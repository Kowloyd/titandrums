// Filter building blocks: topology-preserving state variable filter, RBJ biquads, Linkwitz-Riley bands.
#pragma once

#include "Utilities/Math.h"

namespace titan
{
/** Zero-delay state variable filter. Stable under fast modulation. */
struct SvfCoefficients
{
    double g = 0.1, k = 1.0, a1 = 0, a2 = 0, a3 = 0;

    void set (double frequency, double resonance01, double fs)
    {
        g = std::tan (kPi * std::clamp (frequency, 10.0, 0.47 * fs) / fs);
        k = 2.0 - 1.92 * std::clamp (resonance01, 0.0, 1.0);   // never reaches self oscillation
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
};

struct Svf
{
    double s1 = 0, s2 = 0;
    void reset() { s1 = s2 = 0; }

    struct Output { double low, band, high; };
    Output process (const SvfCoefficients& c, double x)
    {
        const double v3 = x - s2;
        const double v1 = c.a1 * s1 + c.a2 * v3;
        const double v2 = s2 + c.a2 * s1 + c.a3 * v3;
        s1 = 2.0 * v1 - s1;
        s2 = 2.0 * v2 - s2;
        return { v2, v1, x - c.k * v1 - v2 };
    }
};

struct BiquadCoefficients
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    enum class Shape { LowShelf, Peak, HighShelf };
    void set (Shape shape, double frequency, double gainDb, double q, double fs)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = kTwoPi * std::clamp (frequency, 10.0, 0.47 * fs) / fs;
        const double c = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        double a0 = 1.0;
        if (shape == Shape::Peak)
        {
            b0 = 1 + alpha * A; b1 = -2 * c; b2 = 1 - alpha * A;
            a0 = 1 + alpha / A; a1 = -2 * c; a2 = 1 - alpha / A;
        }
        else
        {
            const double s = shape == Shape::LowShelf ? 1.0 : -1.0, root = 2 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) - s * (A - 1) * c + root);
            b1 = s * 2 * A * ((A - 1) - s * (A + 1) * c);
            b2 = A * ((A + 1) - s * (A - 1) * c - root);
            a0 = (A + 1) + s * (A - 1) * c + root;
            a1 = -s * 2 * ((A - 1) + s * (A + 1) * c);
            a2 = (A + 1) + s * (A - 1) * c - root;
        }
        const double n = 1.0 / a0;
        b0 *= n; b1 *= n; b2 *= n; a1 *= n; a2 *= n;
    }
};

struct Biquad
{
    double z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    double process (const BiquadCoefficients& c, double x)
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
};

/** Two phase-aligned bands (Linkwitz-Riley, 24 dB/oct). low + high is an all-pass of the input. */
class TwoBandSplitter
{
public:
    void reset() { for (auto& channel : state) for (auto& f : channel) f.reset(); }
    void set (double frequency, double fs) { crossover.set (frequency, (2.0 - std::numbers::sqrt2) / 1.92, fs); }
    void split (int channel, double x, double& low, double& high)
    {
        auto& f = state[channel];
        const auto a = f[0].process (crossover, x);
        low = f[1].process (crossover, a.low).low;
        high = f[2].process (crossover, a.high).high;
    }

private:
    SvfCoefficients crossover;
    Svf state[2][3];
};

/** Three phase-aligned bands (Linkwitz-Riley, 24 dB/oct). low + mid + high is an all-pass of the input. */
class ThreeBandSplitter
{
public:
    void reset() { for (auto& channel : state) for (auto& f : channel) f.reset(); }
    void set (double lowFrequency, double highFrequency, double fs)
    {
        // Butterworth sections: k = sqrt 2. Expressed through the resonance mapping of SvfCoefficients.
        constexpr double butterworth = (2.0 - std::numbers::sqrt2) / 1.92;
        low.set (lowFrequency, butterworth, fs);
        high.set (std::max (highFrequency, lowFrequency * 1.5), butterworth, fs);
    }
    void split (int channel, double x, double (&band)[3])
    {
        auto& f = state[channel];
        const auto a = f[0].process (low, x);
        const auto lowPass = f[1].process (low, a.low).low;
        const auto rest = f[2].process (low, a.high).high;
        const auto b = f[3].process (high, rest);
        band[1] = f[4].process (high, b.low).low;
        band[2] = f[5].process (high, b.high).high;
        const auto phase = f[6].process (high, lowPass);          // the all-pass the other two bands went through
        band[0] = phase.low + phase.high - high.k * phase.band;
    }

private:
    SvfCoefficients low, high;
    Svf state[2][7];
};
} // namespace titan
