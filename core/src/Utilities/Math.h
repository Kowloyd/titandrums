// Small numeric helpers shared by the whole core.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace titan
{
inline constexpr double kPi    = std::numbers::pi;
inline constexpr double kTwoPi = 2.0 * std::numbers::pi;

inline double lerp (double a, double b, double t) { return a + (b - a) * t; }
inline double dbToGain (double db)                { return std::exp (db * 0.11512925464970229); }
inline double gainToDb (double gain)              { return 8.685889638065037 * std::log (std::max (gain, 1e-12)); }
inline double semitones (double st)               { return std::exp2 (st / 12.0); }
inline double wrapPhase (double p)                { return p - std::floor (p); }

/** One-pole coefficient that covers 63 % of a step in `seconds`. */
inline double onePole (double seconds, double rate)
{
    return seconds <= 0.0 ? 1.0 : 1.0 - std::exp (-1.0 / (seconds * rate));
}

inline std::uint64_t mix64 (std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

/** Stateless random number in 0..1: the same key always gives the same value. */
inline double hash01 (std::uint64_t a, std::uint64_t b = 0, std::uint64_t c = 0, std::uint64_t d = 0)
{
    return static_cast<double> (mix64 (mix64 (mix64 (mix64 (a) ^ b) ^ c) ^ d) >> 11) * 0x1.0p-53;
}

/** xorshift64*: fast, allocation free, good enough for audio noise. */
class Random
{
public:
    explicit Random (std::uint64_t seed = 1) { reseed (seed); }
    void reseed (std::uint64_t seed) { state = mix64 (seed) | 1u; }

    std::uint64_t next()
    {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        return state * 0x2545F4914F6CDD1DULL;
    }
    double uniform() { return static_cast<double> (next() >> 11) * 0x1.0p-53; } // 0..1
    double bipolar() { return uniform() * 2.0 - 1.0; }                          // -1..1

private:
    std::uint64_t state = 1;
};
} // namespace titan
