#include "Synthesis/SubEngine.h"

namespace titan
{
void SubEngine::start (const double* p, double freePhase)
{
    phase = p[pad::SubPhaseReset] > 0.5 ? 0.0 : wrapPhase (freePhase);
    time = amplitudeTime = 0.0;
    first = true;
}

void SubEngine::update (const double* p, double pitchRatio, double decayScale, double pitchEnvelope, bool hold, int numSamples)
{
    const double step = numSamples / fs;
    const auto frequencyAt = [&] (double t)
    {
        const double st = p[pad::SubPitchEnv] * pitchEnvelope
                        + p[pad::SubDive] * std::exp (-t / p[pad::SubDiveTime])
                        + p[pad::SubPunch] * 18.0 * std::exp (-t / 0.012)
                        - p[pad::SubDrop] * (1.0 - std::exp (-t / p[pad::SubDropTime]));
        return std::clamp (p[pad::SubFrequency] * pitchRatio * semitones (st), 8.0, 0.2 * fs);
    };
    const auto amplitudeAt = [&] (double t)
    {
        const double body = std::exp (-t * 3.0 / (p[pad::SubDecay] * decayScale));
        const double punch = 1.0 + 0.6 * p[pad::SubPunch] * std::exp (-t / 0.03);
        const double attack = std::min (1.0, t / 0.0008);          // removes the click of a non-zero start phase
        return attack * punch * (p[pad::SubSustain] + (1.0 - p[pad::SubSustain]) * body);
    };

    const double targetIncrement = frequencyAt (time + step) / fs;
    const double targetAmplitude = amplitudeAt (amplitudeTime + (hold ? 0.0 : step));
    if (first)
    {
        increment = frequencyAt (time) / fs;
        amplitude = amplitudeAt (0.0);
        first = false;
    }
    // Linear ramps: the phase never jumps, whatever is being modulated.
    incrementStep = (targetIncrement - increment) / numSamples;
    amplitudeStep = (targetAmplitude - amplitude) / numSamples;
    time += step;
    if (! hold)
        amplitudeTime += step;

    wave = static_cast<int> (p[pad::SubWave]);
    shape = p[pad::SubShape];
    harmonics = p[pad::SubHarmonics];
    width = p[pad::SubWidth];
    drive = 1.0 + 11.0 * p[pad::SubDistortion] * p[pad::SubDistortion];
    driveGain = 1.0 / std::tanh (drive);
}

double SubEngine::waveform (double ph) const
{
    const double angle = kTwoPi * ph;
    double y = 0.0;
    switch (wave)
    {
        case 1:                                                    // triangle from its first odd harmonics
            y = 0.8106 * (std::sin (angle) - std::sin (3 * angle) / 9.0 + std::sin (5 * angle) / 25.0 - std::sin (7 * angle) / 49.0);
            break;
        case 2:                                                    // sine morphing towards a rounded square
        {
            const double k = 1.0 + 7.0 * shape;
            y = std::tanh (k * std::sin (angle)) / std::tanh (k);
            break;
        }
        case 3: y = std::sin (angle + 2.5 * shape * std::sin (angle)); break;       // pitch (phase) modulated
        case 4:                                                                     // f, f/2 and f/4 together
            y = (std::sin (angle) + (0.4 + shape) * std::sin (0.5 * angle) + shape * std::sin (0.25 * angle)) / (1.4 + 1.6 * shape);
            break;
        default: y = std::sin (angle); break;
    }
    if (harmonics > 0.0)
        y = (y + harmonics * (0.6 * std::sin (2 * angle) + 0.4 * std::sin (3 * angle))) / (1.0 + 0.5 * harmonics);
    return y;
}

void SubEngine::render (double* left, double* right, int numSamples)
{
    for (int n = 0; n < numSamples; ++n)
    {
        double l = waveform (phase);
        double r = width > 0.001 ? waveform (phase + 0.2 * width) : l;
        if (drive > 1.0001)
        {
            l = std::tanh (drive * l) * driveGain;
            r = std::tanh (drive * r) * driveGain;
        }
        left[n] = l * amplitude;
        right[n] = r * amplitude;
        phase += increment;
        if (phase >= 4.0)                   // four cycles so that the f/4 subharmonic stays continuous
            phase -= 4.0;
        increment += incrementStep;
        amplitude += amplitudeStep;
    }
}
} // namespace titan
