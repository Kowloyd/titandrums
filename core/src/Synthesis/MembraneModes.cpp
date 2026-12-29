#include "Synthesis/MembraneModes.h"

#include "Utilities/Math.h"

#include <vector>

namespace titan
{
// Bessel's integral. The integrand is smooth and periodic, so the plain trapezoid sum converges
// exponentially. std::cyl_bessel_j is not available in every standard library (libc++ lacks it).
double besselJ (int order, double x)
{
    constexpr int points = 64;
    double total = 0.0;
    for (int i = 0; i < points; ++i)
    {
        const double t = kTwoPi * i / points;
        total += std::cos (order * t - x * std::sin (t));
    }
    return total / points;
}

const MembraneModeTable& MembraneModeTable::get()
{
    static const MembraneModeTable table;
    return table;
}

MembraneModeTable::MembraneModeTable()
{
    // Collect every root of J_0..J_14 below x = 20 and keep the 32 lowest.
    std::vector<MembraneMode> found;
    for (int m = 0; m <= 14; ++m)
    {
        // The first root of J_m lies above m. Starting there avoids the region near zero, where J_m is
        // smaller than the rounding error and changes sign at random.
        const double start = std::max (0.5, static_cast<double> (m));
        double previous = besselJ (m, start);
        for (double x = start + 0.1; x < 20.0; x += 0.1)
        {
            const double current = besselJ (m, x);
            if (previous * current < 0.0)
            {
                double low = x - 0.1, high = x;
                for (int i = 0; i < 50; ++i)
                {
                    const double middle = 0.5 * (low + high);
                    (besselJ (m, middle) * previous > 0.0 ? low : high) = middle;
                }
                found.push_back ({ m, 0.5 * (low + high), 1.0, 1.0 });
            }
            previous = current;
        }
    }
    std::sort (found.begin(), found.end(), [] (const auto& a, const auto& b) { return a.zero < b.zero; });

    for (std::size_t i = 0; i < modes.size(); ++i)
    {
        modes[i] = found[i];
        modes[i].ratio = found[i].zero / found[0].zero;
        // In a stiff plate the frequency grows with the square of the wave number. The exponent is kept
        // a little below 2 so the upper modes stay inside the audible range.
        modes[i].plateRatio = std::pow (modes[i].ratio, 1.75);

        double peak = 0.0;
        for (int p = 0; p < 200; ++p)
            peak = std::max (peak, std::abs (besselJ (modes[i].order, modes[i].zero * p / 200.0)));
        for (int p = 0; p < NumPositions; ++p)
        {
            // The usable strike area ends at 92 % of the radius: a hit exactly on the rim drives nothing.
            const double radius = 0.92 * p / (NumPositions - 1);
            shape[i][static_cast<std::size_t> (p)] = besselJ (modes[i].order, modes[i].zero * radius) / peak;
        }
    }
}

double MembraneModeTable::excitation (int i, double position) const
{
    const double scaled = std::clamp (position, 0.0, 1.0) * (NumPositions - 1);
    const int index = std::min (static_cast<int> (scaled), NumPositions - 2);
    const auto& row = shape[static_cast<std::size_t> (i)];
    return lerp (row[static_cast<std::size_t> (index)], row[static_cast<std::size_t> (index + 1)], scaled - index);
}
} // namespace titan
