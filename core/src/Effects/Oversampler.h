// 2x oversampling with polyphase all-pass half-band filters (elliptic design). Used only around
// nonlinear effects. Minimum phase, so it adds no latency that would need compensation.
#pragma once

#include "Utilities/Math.h"

#include <array>

namespace titan
{
class HalfBand
{
public:
    static constexpr int NumCoefficients = 8;       // more than 90 dB of image and alias rejection

    static const std::array<double, NumCoefficients>& coefficients()
    {
        static const auto table = design (0.04);    // transition band as a fraction of the higher rate
        return table;
    }

    void reset() { for (auto& s : states) s = {}; }

    void up (double x, double (&out)[2])
    {
        out[0] = path (0, x);
        out[1] = path (1, x);
    }
    double down (const double (&in)[2]) { return 0.5 * (path (0, in[1]) + path (1, in[0])); }

private:
    struct AllPass { double x = 0, y = 0; };

    double path (int which, double x)
    {
        const auto& c = coefficientsRef;
        for (std::size_t i = static_cast<std::size_t> (which); i < NumCoefficients; i += 2)
        {
            const double y = c[i] * (x - states[i].y) + states[i].x;
            states[i] = { x, y };
            x = y;
        }
        return x;
    }

    // Closed-form elliptic half-band design through the nome q (rapidly converging theta series).
    static std::array<double, NumCoefficients> design (double transition)
    {
        double k = std::tan ((1.0 - 2.0 * transition) * kPi / 4.0);
        k *= k;
        const double root = std::pow (1.0 - k * k, 0.25);
        const double e = 0.5 * (1.0 - root) / (1.0 + root), e4 = e * e * e * e;
        const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
        const int order = 2 * NumCoefficients + 1;

        std::array<double, NumCoefficients> result {};
        for (int index = 0; index < NumCoefficients; ++index)
        {
            const double c = (index + 1) * kPi / order;
            double numerator = 0.0, denominator = 0.5, sign = 1.0;
            for (int i = 0; i < 12; ++i, sign = -sign)
                numerator += sign * std::pow (q, i * (i + 1)) * std::sin ((2 * i + 1) * c);
            sign = -1.0;
            for (int i = 1; i < 12; ++i, sign = -sign)
                denominator += sign * std::pow (q, i * i) * std::cos (2 * i * c);
            const double w = numerator * std::pow (q, 0.25) / denominator, w2 = w * w;
            const double x = std::sqrt ((1.0 - w2 * k) * (1.0 - w2 / k)) / (1.0 + w2);
            result[static_cast<std::size_t> (index)] = (1.0 - x) / (1.0 + x);
        }
        return result;
    }

    const std::array<double, NumCoefficients>& coefficientsRef = coefficients();
    std::array<AllPass, NumCoefficients> states {};
};

/** Runs f (double) -> double at twice the sample rate. */
class Oversampled
{
public:
    void reset() { upper.reset(); lower.reset(); }
    template <typename Function>
    double process (double x, Function&& f)
    {
        double pair[2];
        upper.up (x, pair);
        pair[0] = f (pair[0]);
        pair[1] = f (pair[1]);
        return lower.down (pair);
    }

private:
    HalfBand upper, lower;
};
} // namespace titan
