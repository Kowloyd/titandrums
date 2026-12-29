#include "Synthesis/ImpactEngine.h"

#include "titan/ParameterList.h"

namespace titan
{
void ImpactEngine::start (const double* p, double force, double hardness, Random& random)
{
    enum Type { Impulse, Mallet, SoftMallet, HardMallet, Heavy, DoubleImpact, NoiseBurst, Membrane, Transient };
    const int type = static_cast<int> (p[pad::ImpactType]);
    const double randomness = p[pad::ImpactRandom];

    switch (type)
    {
        case SoftMallet: hardness *= 0.45; break;
        case HardMallet: hardness = 0.45 + 0.55 * hardness; break;
        case Heavy:      hardness *= 0.7; break;
        default: break;
    }
    hardness = std::clamp (hardness + 0.15 * randomness * random.bipolar(), 0.0, 1.0);

    // Contact time: about 9 ms for felt down to 0.35 ms for wood or metal.
    double contactMs = 9.0 * std::pow (0.35 / 9.0, hardness) * p[pad::ImpactDuration] * (1.0 + 0.3 * randomness * random.bipolar());
    double noise = 0.12 + 0.25 * hardness;
    double chirp = p[pad::ImpactTransient];
    switch (type)
    {
        case Impulse:    contactMs = 0.05 * p[pad::ImpactDuration]; noise = 0.0; break;
        case Heavy:      contactMs *= 1.7; force *= 1.35; noise += 0.1; break;
        case NoiseBurst: contactMs = std::max (contactMs * 3.0, 4.0); noise = 1.0; break;
        case Transient:  chirp = std::min (1.0, 0.5 + chirp); force *= 0.5; break;
        default: break;
    }
    contactMs += p[pad::ImpactAttack];

    // The pulse is sin^k; k from 0.6 (square-ish push) to 4 (sharp peak).
    shape = 0.6 * std::pow (6.7, p[pad::ImpactShape]);
    double area = 0.0;
    constexpr int integrationSteps = 64;
    for (int i = 0; i < integrationSteps; ++i)
        area += std::pow (std::sin (kPi * (i + 0.5) / integrationSteps), shape);
    const double length = std::max (1.0, contactMs * 0.001 * fs);
    areaGain = 1.0 / std::max (1.0, length * area / integrationSteps);

    numStrikes = 0;
    strikes[numStrikes++] = { 0.0, length, force };
    double doubleAmount = p[pad::ImpactDouble];
    if (type == DoubleImpact)
        doubleAmount = std::max (doubleAmount, 0.75);
    if (doubleAmount > 0.001)
        strikes[numStrikes++] = { p[pad::ImpactDoubleTime] * 0.001 * fs * (1.0 + 0.15 * randomness * random.bipolar()), length, force * doubleAmount };
    if (type == Membrane)   // the skin pushes the mallet back: a short opposite contact
        strikes[numStrikes++] = { length * 1.1, length * 1.6, -0.45 * force };

    const double brightness = p[pad::ImpactBright];
    noiseMix = noise;
    contactGain = 1.1 * force;
    lowpass = 1.0 - std::exp (-kTwoPi * std::min (900.0 * std::pow (20.0, brightness), 0.45 * fs) / fs);
    highpass = 1.0 - std::exp (-kTwoPi * 160.0 / fs);
    lowpassState = highpassState = 0.0;

    chirpAmount = chirp * force * 0.6;
    chirpPhase = 0.0;
    chirpHigh = 700.0 * std::pow (9.0, brightness) * (1.0 + 0.2 * randomness * random.bipolar());
    chirpSweep = std::exp (-1.0 / (0.0035 * fs));
    chirpDecay = std::exp (-1.0 / ((0.004 + 0.008 * (1.0 - hardness)) * fs));

    position = 0.0;
    endPosition = 0.09 * fs;
    for (int i = 0; i < numStrikes; ++i)
        endPosition = std::max (endPosition, strikes[i].begin + strikes[i].length + 0.05 * fs);
    finished = false;
}

void ImpactEngine::render (double* excitation, double* direct, int numSamples, Random& random)
{
    if (finished)
    {
        std::fill_n (direct, numSamples, 0.0);
        return;
    }

    double sweep = std::pow (chirpSweep, position), chirpEnvelope = chirpAmount * std::pow (chirpDecay, position);
    for (int n = 0; n < numSamples; ++n)
    {
        if (position > endPosition)
        {
            finished = true;
            std::fill (direct + n, direct + numSamples, 0.0);
            return;
        }
        double pulse = 0.0;
        for (int i = 0; i < numStrikes; ++i)
        {
            const double x = (position + 0.5 - strikes[i].begin) / strikes[i].length;
            if (x > 0.0 && x < 1.0)
                pulse += strikes[i].gain * std::pow (std::sin (kPi * x), shape);
        }
        const double grain = random.bipolar();
        excitation[n] += pulse * areaGain * (1.0 + 2.0 * noiseMix * grain);

        // Contact sound: the pulse itself and its friction noise, band limited by the brightness control.
        const double raw = pulse * (0.45 + noiseMix * grain);
        lowpassState += lowpass * (raw - lowpassState);
        highpassState += highpass * (lowpassState - highpassState);
        double out = contactGain * (lowpassState - highpassState);

        if (chirpEnvelope > 1e-6)
        {
            chirpPhase += (120.0 + chirpHigh * sweep) / fs;
            out += chirpEnvelope * std::sin (kTwoPi * chirpPhase);
            sweep *= chirpSweep;
            chirpEnvelope *= chirpDecay;
        }
        direct[n] = out;
        position += 1.0;
    }
}
} // namespace titan
