// Dynamics processors: transient designer, band compressor, look-ahead limiter.
#pragma once

#include "Utilities/Math.h"

#include <vector>

namespace titan
{
/** Holds a peak for longer than half a period of the lowest bass. Detectors behind it see the loudness of a
    40 Hz tone instead of its waveform; without it they turn the gain up and down inside every cycle, which
    is audible as distortion. */
class PeakHold
{
public:
    void prepare (double seconds, double sampleRate)
    {
        length = static_cast<int> (seconds * sampleRate);
        decay = std::exp (-1.0 / (0.020 * sampleRate));
        reset();
    }
    void reset() { value = 0.0; remaining = 0; }
    double process (double x)
    {
        if (x >= value)          { value = x; remaining = length; }
        else if (remaining > 0)  --remaining;
        else                     value = std::max (x, value * decay);
        return value;
    }

private:
    double value = 0.0, decay = 0.0;
    int length = 0, remaining = 0;
};

/** Keeps the amount of distortion steady. Several drums at once can arrive far above the level a
    waveshaper was set up for; it would then clip them like an overloaded input. This follower returns the
    factor (at most 1) by which the shaper input has to be lowered. Quieter material is not touched. */
class DriveLeveler
{
public:
    static constexpr double reference = 0.5;        // -6 dBFS: up to here the drive control acts unchanged

    void prepare (double sampleRate)
    {
        decay = std::exp (-1.0 / (0.25 * sampleRate));      // slower than the period of a sub bass
        smoothing = onePole (0.0008, sampleRate);
        reset();
    }
    void reset() { envelope = 0.0; scale = 1.0; }
    double process (double peak)
    {
        envelope = std::max (peak, envelope * decay);
        scale += smoothing * (std::min (1.0, reference / std::max (envelope, 1e-9)) - scale);
        return scale;
    }
    /** Gain after the shaper: half of the level difference (in dB) comes back, so big hits stay big. */
    static double restore (double scaleUsed) { return 1.0 / std::sqrt (scaleUsed); }

private:
    double decay = 0.0, smoothing = 1.0, envelope = 0.0, scale = 1.0;
};

/** Compares a fast and a slow envelope: their difference marks the attack, the rest is sustain. */
class TransientShaper
{
public:
    void prepare (double sampleRate)
    {
        fast = onePole (0.0008, sampleRate);
        slow = onePole (0.018, sampleRate);
        fastRelease = onePole (0.040, sampleRate);
        slowRelease = onePole (0.260, sampleRate);
        smoothing = onePole (0.0015, sampleRate);
        hold.prepare (0.018, sampleRate);
        reset();
    }
    void reset() { a = b = c = 0.0; gain = 1.0; hold.reset(); }
    double process (double level, double attack, double sustain)
    {
        level = hold.process (level);
        a += (level > a ? fast : fastRelease) * (level - a);
        b += (level > b ? slow : fastRelease) * (level - b);
        c += (level > c ? fast : slowRelease) * (level - c);
        const double reference = std::max (a, 1e-5);
        const double attackPart  = std::clamp ((a - b) / reference, 0.0, 1.0);
        const double sustainPart = std::clamp ((c - a) / std::max (c, 1e-5), 0.0, 1.0);
        const double target = dbToGain (15.0 * attack * attackPart + 15.0 * sustain * sustainPart);
        gain += smoothing * (target - gain);
        return gain;
    }

private:
    double fast = 0, slow = 0, fastRelease = 0, slowRelease = 0, smoothing = 0;
    double a = 0, b = 0, c = 0, gain = 1;
    PeakHold hold;
};

/** Feed-forward compressor, soft knee, detector in decibels. */
class BandCompressor
{
public:
    void prepare (double holdSeconds, double fs) { hold.prepare (holdSeconds, fs); reset(); }
    void reset() { reduction = 0.0; hold.reset(); }
    void set (double thresholdDb, double ratio, double attackMs, double releaseMs, double fs)
    {
        threshold = thresholdDb;
        slope = 1.0 - 1.0 / std::max (1.0, ratio);
        attack = onePole (attackMs * 0.001, fs);
        release = onePole (releaseMs * 0.001, fs);
    }
    double process (double peak)
    {
        constexpr double knee = 6.0;
        peak = hold.process (peak);
        double wanted = 0.0;
        if (peak > 1e-6)
        {
            const double over = gainToDb (peak) - threshold;
            if (over > 0.5 * knee) wanted = slope * over;
            else if (over > -0.5 * knee) wanted = slope * (over + 0.5 * knee) * (over + 0.5 * knee) / (2.0 * knee);
        }
        reduction += (wanted > reduction ? attack : release) * (wanted - reduction);
        return reduction > 1e-4 ? dbToGain (-reduction) : 1.0;
    }

private:
    double threshold = 0, slope = 0, attack = 1, release = 1, reduction = 0;
    PeakHold hold;
};

/** Brick-wall peak limiter. The gain is the minimum over the look-ahead window, then averaged over the
    same length, so it always arrives in time: output peaks cannot exceed the ceiling. */
class LookaheadLimiter
{
public:
    static constexpr double lookaheadSeconds = 0.005; // a shorter one flattens the first bass wave

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        holdLength = static_cast<int> (0.018 * fs);
        length = std::max (8, static_cast<int> (lookaheadSeconds * fs));
        const auto n = static_cast<std::size_t> (length);
        delay[0].assign (n, 0.0);
        delay[1].assign (n, 0.0);
        average.assign (n, 1.0);
        queueValue.assign (n + 2, 1.0);
        queueTime.assign (n + 2, 0);
        reset();
    }
    int latency() const { return length; }
    void reset()
    {
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0);
        std::fill (average.begin(), average.end(), 1.0);
        averageSum = length;
        head = tail = 0;
        time = 0;
        position = 0;
        smoothed = 1.0;
        holding = 0;
    }
    void set (double releaseMs) { release = onePole (releaseMs * 0.001, fs); }

    /** Delays the input by latency() samples. amount 0..1 blends the gain reduction in. */
    void process (double& left, double& right, double inputGain, double ceiling, double amount)
    {
        const double l = left * inputGain, r = right * inputGain;
        const double peak = std::max (std::abs (l), std::abs (r));
        const double needed = peak > ceiling ? ceiling / peak : 1.0;

        // release first (gain can fall at once, rises slowly), then the sliding minimum
        // and the gain rests for 18 ms after a peak: it must not breathe inside a bass wave
        if (needed <= smoothed)      { smoothed = needed; holding = holdLength; }
        else if (holding > 0)        --holding;
        else                         smoothed = std::min (needed, smoothed + release * (1.0 - smoothed));
        const int capacity = length + 2;
        while (head != tail && queueValue[index (tail - 1, capacity)] >= smoothed) tail = static_cast<int> (index (tail - 1, capacity));
        queueValue[static_cast<std::size_t> (tail)] = smoothed;
        queueTime[static_cast<std::size_t> (tail)] = time;
        tail = static_cast<int> (index (tail + 1, capacity));
        if (time - queueTime[static_cast<std::size_t> (head)] > length) head = static_cast<int> (index (head + 1, capacity));
        const double minimum = queueValue[static_cast<std::size_t> (head)];
        ++time;

        const auto at = static_cast<std::size_t> (position);
        averageSum += minimum - average[at];
        average[at] = minimum;
        const double gain = averageSum / length;

        const double outL = delay[0][at], outR = delay[1][at];
        delay[0][at] = lerp (left, l, amount);
        delay[1][at] = lerp (right, r, amount);
        if (++position == length)
        {
            position = 0;
            averageSum = 0.0;                       // recomputed regularly: rounding errors cannot build up
            for (const double v : average) averageSum += v;
        }
        const double applied = lerp (1.0, gain, amount);
        left = outL * applied;
        right = outR * applied;
        if (amount > 0.999)                         // guards the last rounding bit
        {
            left = std::clamp (left, -ceiling, ceiling);
            right = std::clamp (right, -ceiling, ceiling);
        }
    }

private:
    static std::size_t index (int i, int capacity) { return static_cast<std::size_t> ((i + capacity) % capacity); }

    double fs = 48000.0, release = 0.01, smoothed = 1.0, averageSum = 0.0;
    std::vector<double> delay[2], average, queueValue;
    std::vector<long long> queueTime;
    int holdLength = 0, holding = 0;
    int length = 64, position = 0, head = 0, tail = 0;
    long long time = 0;
};
} // namespace titan
