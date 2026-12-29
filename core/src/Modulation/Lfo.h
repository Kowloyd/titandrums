// LFO shapes and phase handling. One LfoVoice lives in each voice for each of the four LFOs.
#pragma once

#include "Utilities/Math.h"
#include "titan/ParameterList.h"

namespace titan
{
inline double lfoPeriodInBeats (int division)
{
    constexpr double beats[] = { 16, 8, 4, 2, 1, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.5 };
    return beats[std::clamp (division, 0, 11)];
}

/** cycles is the running phase including completed cycles. Returns -1..1. */
inline double lfoShapeValue (int wave, double cycles, std::uint64_t seed, const double* customPoints)
{
    const double whole = std::floor (cycles);
    const double phase = cycles - whole;
    const auto cycle = static_cast<std::uint64_t> (static_cast<std::int64_t> (whole));
    const auto random = [&] (std::uint64_t index) { return 2.0 * hash01 (seed, index) - 1.0; };

    switch (wave)
    {
        case 0: return std::sin (kTwoPi * phase);
        case 1: return phase < 0.25 ? 4.0 * phase : phase < 0.75 ? 2.0 - 4.0 * phase : 4.0 * phase - 4.0;
        case 2: return 2.0 * phase - 1.0;
        case 3: return 1.0 - 2.0 * phase;
        case 4: return phase < 0.5 ? 1.0 : -1.0;
        case 5: return random (cycle);                                   // sample and hold: any level
        case 6:                                                          // smooth random
        {
            const double s = phase * phase * (3.0 - 2.0 * phase);
            return lerp (random (cycle), random (cycle + 1), s);
        }
        case 7: return std::round (random (cycle) * 3.0) / 3.0;          // stepped random: seven fixed levels
        default:
        {
            const double position = phase * static_cast<double> (lfo::CustomPoints);
            const int a = std::min (static_cast<int> (position), int (lfo::CustomPoints) - 1);
            const int b = (a + 1) % lfo::CustomPoints;
            return lerp (customPoints[a], customPoints[b], position - a);
        }
    }
}

struct LfoVoice
{
    double cycles = 0.0;
    double age = 0.0;
    std::uint64_t seed = 0;

    void start (std::uint64_t newSeed, double sharedCycles, bool retrigger)
    {
        seed = newSeed;
        age = 0.0;
        cycles = retrigger ? 0.0 : sharedCycles;
    }

    /** p: the lfo:: parameters of this LFO. Output includes depth, offset and fade in. */
    double value (const double* p, const double* customPoints) const
    {
        const double raw = lfoShapeValue (static_cast<int> (p[lfo::Wave]), cycles + p[lfo::Phase], seed, customPoints);
        const double fade = p[lfo::FadeIn] > 0.0 ? std::min (1.0, age / p[lfo::FadeIn]) : 1.0;
        return std::clamp (raw * p[lfo::Depth] * fade + p[lfo::Offset], -1.0, 1.0);
    }

    static double cyclesPerSecond (const double* p, double bpm)
    {
        return p[lfo::Sync] > 0.5 ? bpm / 60.0 / lfoPeriodInBeats (static_cast<int> (p[lfo::Division])) : p[lfo::Rate];
    }

    void advance (const double* p, double bpm, double seconds)
    {
        cycles += cyclesPerSecond (p, bpm) * seconds;
        age += seconds;
    }
};
} // namespace titan
