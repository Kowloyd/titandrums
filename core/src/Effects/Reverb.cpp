#include "Effects/Reverb.h"

#include <bit>

namespace titan
{
namespace
{
constexpr double lineMs[8]    = { 31.3, 37.9, 43.1, 47.7, 54.1, 61.3, 70.9, 83.7 };
constexpr double diffuseMs[8] = { 4.77, 3.59, 12.73, 9.31, 5.01, 3.83, 12.11, 9.77 };
constexpr double maxSize      = 2.2;
constexpr double maxModSamplesMs = 0.35;
} // namespace

void ReverbProcessor::DelayLine::allocate (double samples)
{
    data.assign (std::bit_ceil (static_cast<std::size_t> (samples) + 8), 0.0);
    mask = data.size() - 1;
    position = 0;
}

double ReverbProcessor::DelayLine::read (double delay) const
{
    const auto whole = static_cast<std::size_t> (delay);
    const double fraction = delay - static_cast<double> (whole);
    const double a = data[(position - whole) & mask], b = data[(position - whole - 1) & mask];
    return a + fraction * (b - a);
}

void ReverbProcessor::prepare (double sampleRate)
{
    fs = sampleRate;
    const double perMs = fs * 0.001;
    for (auto& d : preDelay) d.allocate (201.0 * perMs);
    for (int i = 0; i < 8; ++i)
    {
        diffusers[i].allocate (diffuseMs[i] * perMs + 1.0);
        lines[i].allocate ((lineMs[i] * maxSize + 2.0 * maxModSamplesMs) * perMs);
        lfoPhase[static_cast<std::size_t> (i)] = i / 8.0;
    }
    set (0.6, 2.5, 15.0, 6000.0, 80.0, 0.3);
    length = targetLength;
    reset();
}

void ReverbProcessor::reset()
{
    for (auto& d : preDelay) d.clear();
    for (auto& d : diffusers) d.clear();
    for (auto& d : lines) d.clear();
    dampState.fill (0.0);
    lowCutState[0] = lowCutState[1] = 0.0;
}

void ReverbProcessor::set (double size, double decaySeconds, double preDelayMs, double dampHz, double lowCutHz, double modulation)
{
    const double scale = 0.35 + (maxSize - 0.35) * std::clamp (size, 0.0, 1.0);
    for (std::size_t i = 0; i < NumLines; ++i)
    {
        targetLength[i] = lineMs[i] * scale * 0.001 * fs;
        gain[i] = std::min (0.9995, std::pow (10.0, -3.0 * lineMs[i] * scale * 0.001 / std::max (0.05, decaySeconds)));
    }
    preDelaySamples = std::clamp (preDelayMs, 0.0, 200.0) * 0.001 * fs + 1.0;
    damp = 1.0 - std::exp (-kTwoPi * std::min (dampHz, 0.45 * fs) / fs);
    lowCut = 1.0 - std::exp (-kTwoPi * lowCutHz / fs);
    modDepth = maxModSamplesMs * 0.001 * fs * std::clamp (modulation, 0.0, 1.0);
}

void ReverbProcessor::process (double inLeft, double inRight, double& outLeft, double& outRight)
{
    double input[2] = { inLeft, inRight };
    for (int c = 0; c < 2; ++c)
    {
        lowCutState[c] += lowCut * (input[c] - lowCutState[c]);
        preDelay[c].write (input[c] - lowCutState[c]);
        double x = preDelay[c].read (preDelaySamples);
        for (int i = 0; i < 4; ++i)                        // Schroeder all-passes smear the transient
        {
            const int index = c * 4 + i;
            auto& d = diffusers[index];
            const double delayed = d.read (diffuseMs[index] * 0.001 * fs);
            const double g = i < 2 ? 0.7 : 0.6;
            const double fed = x - g * delayed;
            d.write (fed);
            x = delayed + g * fed;
        }
        input[c] = x;
    }

    double tap[NumLines];
    for (std::size_t i = 0; i < NumLines; ++i)
    {
        length[i] += 0.0004 * (targetLength[i] - length[i]);   // size changes glide instead of clicking
        lfoPhase[i] += (0.11 + 0.07 * static_cast<double> (i)) / fs;
        if (lfoPhase[i] >= 1.0) lfoPhase[i] -= 1.0;
        // Parabolic sine approximation is plenty for a slow delay modulation.
        const double t = lfoPhase[i] * 2.0 - 1.0;
        const double wobble = 4.0 * t * (1.0 - std::abs (t));
        const double value = lines[i].read (length[i] + modDepth * (1.0 + wobble) + 1.0);
        dampState[i] += damp * (value - dampState[i]);
        tap[i] = dampState[i] * gain[i];
    }

    outLeft  = 0.5 * (tap[0] - tap[2] + tap[4] - tap[6]);
    outRight = 0.5 * (tap[1] - tap[3] + tap[5] - tap[7]);

    for (int span = 4; span > 0; span >>= 1)               // fast Hadamard transform
        for (int block = 0; block < NumLines; block += 2 * span)
            for (int i = block; i < block + span; ++i)
            {
                const double a = tap[i], b = tap[i + span];
                tap[i] = a + b;
                tap[i + span] = a - b;
            }
    constexpr double normalise = 0.35355339059327373;      // 1 / sqrt 8
    for (int i = 0; i < NumLines; ++i)
        lines[i].write (tap[i] * normalise + 0.6 * input[i & 1] * ((i & 2) ? -1.0 : 1.0));
}
} // namespace titan
