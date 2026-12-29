// Vibration modes of an ideal circular membrane, computed at start-up from Bessel functions.
#pragma once

#include <array>

namespace titan
{
struct MembraneMode
{
    int    order = 0;       // nodal diameters (m)
    double zero = 0.0;      // k * radius: root of the Bessel function J_m
    double ratio = 1.0;     // frequency relative to the fundamental (0,1)
    double plateRatio = 1.0; // stiff plate frequency relative to its own first mode
};

class MembraneModeTable
{
public:
    static constexpr int NumModes = 32;
    static constexpr int NumPositions = 65;

    static const MembraneModeTable& get(); // built on first use, call once before audio starts

    const MembraneMode& mode (int i) const { return modes[static_cast<std::size_t> (i)]; }

    /** How strongly a strike at position (0 = centre, 1 = near the rim) drives mode i. Signed, peak about 1. */
    double excitation (int i, double position) const;

private:
    MembraneModeTable();
    std::array<MembraneMode, NumModes> modes {};
    std::array<std::array<double, NumPositions>, NumModes> shape {};
};

double besselJ (int order, double x);
} // namespace titan
