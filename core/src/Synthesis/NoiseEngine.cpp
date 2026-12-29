#include "Synthesis/NoiseEngine.h"

#include "titan/ParameterList.h"

namespace titan
{
void NoiseEngine::start (const double* p, Random& random)
{
    const double randomness = p[pad::NoiseRandom];
    hitCutoffScale = std::exp2 (0.8 * randomness * random.bipolar());
    time = envelopeTime = 0.0;
    amplitude = 0.0;
    flutter = flutterTarget = 0.0;
    flutterCounter = 0;
    first = true;
    for (int c = 0; c < 2; ++c)
    {
        filter[c].reset();
        sourceFilter[c].reset();
        brown[c] = tilt[c] = 0.0;
        for (auto& state : pink[c]) state = 0.0;
    }
    for (auto& g : grains) g.position = 1.0;
    for (auto& phase : metalPhase) phase = random.uniform();
}

void NoiseEngine::update (const double* p, double pitchRatio, double decayScale, bool hold, int numSamples)
{
    const double step = numSamples / fs;
    const double attack = p[pad::NoiseAttack] * 0.001;
    const double decay = p[pad::NoiseDecay] * decayScale;
    const auto envelopeAt = [&] (double t) { return t < attack ? (t / attack) * (t / attack) : std::exp (-3.0 * (t - attack) / decay); };

    if (first)
        amplitude = envelopeAt (0.0);
    const double target = envelopeAt (envelopeTime + (hold ? 0.0 : step));
    amplitudeStep = (target - amplitude) / numSamples;
    first = false;

    type = static_cast<int> (p[pad::NoiseType]);
    filterType = static_cast<int> (p[pad::NoiseFilter]);
    colour = p[pad::NoiseColor];
    density = p[pad::NoiseDensity];
    // Sparse noise keeps its power when fewer impulses remain.
    const double probability = std::max (0.0005, density * density);
    sparseGain = density >= 0.999 ? 1.0 : std::min (12.0, 1.0 / std::sqrt (probability));
    textureAmount = p[pad::NoiseTexture] * std::exp (-time / 0.018);
    flutterDepth = p[pad::NoiseMod];

    const double sweep = std::exp2 (p[pad::NoiseSweep] * (1.0 - std::exp (-time / std::max (0.01, 0.5 * decay + attack))));
    const double cutoff = std::clamp (p[pad::NoiseCutoff] * hitCutoffScale * sweep, 30.0, 0.45 * fs);
    coefficients.set (cutoff, p[pad::NoiseResonance], fs);
    sourceBand.set (cutoff, 0.85, fs);

    // Clangorous cluster: ratios of the classic struck-metal kind, tuned by the pad pitch.
    constexpr double ratios[6] = { 1.0, 1.4471, 1.6170, 1.9265, 2.5028, 2.6637 };
    for (int i = 0; i < 6; ++i)
        metalIncrement[i] = std::min (0.24, 420.0 * pitchRatio * ratios[i] / fs);

    grainChance = (20.0 + 900.0 * density * density) / fs;
    grainPitch = std::min (cutoff, 0.4 * fs);
    time += step;
    if (! hold)
        envelopeTime += step;
}

double NoiseEngine::granular (Random& random)
{
    if (random.uniform() < grainChance)
        for (auto& g : grains)
            if (g.position >= 1.0)
            {
                g = { random.uniform(), grainPitch * std::exp2 (1.5 * random.bipolar()) / fs, 0.0,
                      1.0 / ((0.002 + 0.018 * random.uniform()) * fs), random.bipolar() };
                break;
            }
    double out = 0.0;
    for (auto& g : grains)
        if (g.position < 1.0)
        {
            const double window = 4.0 * g.position * (1.0 - g.position);
            out += g.gain * window * window * std::sin (kTwoPi * g.phase);
            g.phase += g.increment;
            g.position += g.step;
        }
    return out;
}

double NoiseEngine::source (int channel, Random& random)
{
    const double white = random.bipolar();
    switch (type)
    {
        case Pink:                                                 // -3 dB/oct from three leaky integrators
        {
            auto& s = pink[channel];
            s[0] = 0.99765 * s[0] + white * 0.0990460;
            s[1] = 0.96300 * s[1] + white * 0.2965164;
            s[2] = 0.57000 * s[2] + white * 1.0526913;
            return 0.28 * (s[0] + s[1] + s[2] + white * 0.1848);
        }
        case Brown:
            brown[channel] = 0.996 * brown[channel] + 0.07 * white;
            return 1.6 * brown[channel];
        case Filtered:
            return 1.2 * sourceFilter[channel].process (sourceBand, white).band;
        default:
            return white;
    }
}

void NoiseEngine::render (double* left, double* right, int numSamples, Random& random)
{
    const double tiltCoefficient = 1.0 - std::exp (-kTwoPi * 1200.0 / fs);
    const double probability = std::max (0.0005, density * density);
    for (int n = 0; n < numSamples; ++n)
    {
        double x[2];
        if (type == Metallic)
        {
            // Three frequency-modulated pairs: dense inharmonic spectrum without sharp, aliasing edges.
            for (int i = 0; i < 6; ++i)
                metalPhase[i] = wrapPhase (metalPhase[i] + metalIncrement[i]);
            double metal[3];
            for (int i = 0; i < 3; ++i)
                metal[i] = std::sin (kTwoPi * metalPhase[2 * i] + 3.2 * std::sin (kTwoPi * metalPhase[2 * i + 1]));
            const double grit = 1.0 + 0.5 * random.bipolar();
            x[0] = 0.5 * (metal[0] + metal[1] * grit);
            x[1] = 0.5 * (metal[2] + metal[1] * grit);
        }
        else if (type == Granular)
        {
            const double g = granular (random);
            x[0] = x[1] = g;
        }
        else
        {
            const bool open = density >= 0.999 || random.uniform() < probability;
            x[0] = open ? source (0, random) * sparseGain : 0.0;
            x[1] = open ? source (1, random) * sparseGain : 0.0;
        }

        if ((flutterCounter++ & 15) == 0 && flutterDepth > 0.0)                   // slow random amplitude movement
        {
            if (random.uniform() < 16.0 * 22.0 / fs) flutterTarget = random.uniform();
            flutter += 0.12 * (flutterTarget - flutter);
        }
        double gain = amplitude * (1.0 - flutterDepth * flutter);
        if (textureAmount > 1e-4 && random.uniform() < 0.05)        // crackle at the start of the hit
            gain *= 1.0 + 5.0 * textureAmount * random.uniform();

        for (int c = 0; c < 2; ++c)
        {
            tilt[c] += tiltCoefficient * (x[c] - tilt[c]);
            const double high = x[c] - tilt[c];
            const double coloured = tilt[c] * (1.0 - std::max (0.0, colour)) + high * (1.0 + std::min (0.0, colour));
            const auto y = filter[c].process (coefficients, coloured);
            const double out = filterType == 0 ? y.low : filterType == 1 ? y.band : y.high;
            (c == 0 ? left : right)[n] = out * gain;
        }
        amplitude += amplitudeStep;
    }
}
} // namespace titan
