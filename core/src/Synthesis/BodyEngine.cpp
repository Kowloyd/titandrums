#include "Synthesis/BodyEngine.h"

#include "Synthesis/MembraneModes.h"
#include "Utilities/Math.h"
#include "titan/ParameterList.h"

namespace titan
{
void BodyEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    inverseFs = 1.0 / sampleRate;
    MembraneModeTable::get();
}

void BodyEngine::start (const double* p, std::uint64_t hitSeed)
{
    re.fill (Vec4 {});
    im.fill (Vec4 {});
    smoothedEnergy = pendingPeak = 0.0;
    pendingSamples = 0;
    lastFundamental = lastDecay = -1.0;
    layoutKey.fill (-1.0);
    // Two hits on a real drum never excite exactly the same frequencies.
    const double spread = 0.0008 + 0.004 * p[pad::VoiceHumanize];
    for (std::size_t i = 0; i < jitter.size(); ++i)
        jitter[i] = 1.0 + spread * (2.0 * hash01 (hitSeed, i) - 1.0);
}

void BodyEngine::rebuildLayout (const double* p, int modeLimit)
{
    const auto& table = MembraneModeTable::get();
    const int model = static_cast<int> (p[pad::BodyModel]);
    const int wanted = std::min (static_cast<int> (p[pad::BodyModeCount]), modeLimit);
    const int headModes = std::clamp ((wanted + 3) / 4 * 4, 4, 32);

    // Character of the three models: air loading exponent, plate mix, extra loss of high modes, roll-off.
    double stretch = 1.0, plate = 0.0, highLoss = 1.0, tilt = 1.0;
    if (model == 0) { stretch = 0.97; plate = 0.00; highLoss = 1.00; tilt = 1.00; }        // Taiko
    if (model == 1) { stretch = 0.88; plate = 0.00; highLoss = 0.55; tilt = 1.25; }        // Gran Cassa
    if (model == 2) { stretch = 1.00; plate = 0.35; highLoss = 0.45; tilt = 0.75; }        // Hybrid membrane

    const double material = p[pad::BodyMaterial];
    const double plateMix = std::clamp (plate + 0.65 * material, 0.0, 1.0);
    const double inharm = p[pad::BodyInharm];
    const double rollOff = tilt * lerp (1.9, 0.15, p[pad::BodyModalAmp]) * lerp (1.0, 0.45, material);
    const double loss = highLoss * lerp (1.1, 0.035, std::sqrt (material));
    const double coupling = p[pad::BodyCoupling];
    const double width = p[pad::VoiceWidth];

    numModes = 0;
    double weight = 0.0;

    const auto addMode = [&] (double modeRatio, double in, double out, double modeLoss, double pan)
    {
        const auto i = static_cast<std::size_t> (numModes++);
        ratio[i] = modeRatio;
        lossFactor[i] = modeLoss;
        const std::size_t group = i / 4;
        const int lane = static_cast<int> (i % 4);
        input[group][lane] = in;
        outLeft[group][lane] = out * (1.0 - pan * width);
        outRight[group][lane] = out * (1.0 + pan * width);
        weight += in * in * out * out;
    };

    for (int i = 0; i < headModes; ++i)
    {
        const auto& mode = table.mode (i);
        double r = lerp (std::pow (mode.ratio, stretch), mode.plateRatio, plateMix);
        r = 1.0 + (r - 1.0) * p[pad::BodyModalFreq];
        // Inharmonicity scatters the partials by a fixed pseudo random pattern: metallic and clangorous.
        r *= 1.0 + inharm * 0.45 * (hash01 (0x71AAULL, static_cast<std::uint64_t> (i)) - 0.35) * (i > 0 ? 1.0 : 0.0);

        const double in = table.excitation (i, p[pad::BodyStrikePos]);
        const double radiation = 1.0 / (1.0 + 0.2 * mode.order);     // modes with nodal lines radiate less
        const double out = std::pow (r, -rollOff) * radiation;
        const double modeLoss = (1.0 + loss * (std::pow (r, 1.35) - 1.0)) / (i == 0 ? 1.0 : p[pad::BodyModalDecay]);
        const double pan = i == 0 ? 0.0 : ((i & 1) ? 1.0 : -1.0) * (0.35 + 0.5 * hash01 (0x9A2BULL, static_cast<std::uint64_t> (i)));

        if (i < 8 && coupling > 0.001)
        {
            // Second head: the shared energy lives in an in-phase and an anti-phase normal mode.
            const double split = 1.0 + 0.16 * coupling / (1.0 + 0.35 * i);
            const double share = 0.5 * coupling;
            addMode (r, in * (1.0 - 0.4 * share), out, modeLoss, pan);
            addMode (r * split, in * share, out, modeLoss * 1.35, -pan);
        }
        else
            addMode (r, in, out, modeLoss, pan);
    }

    // Air cavity and shell: absolute frequencies set by the body, stored relative to the fundamental later.
    const double cavityGain = 0.55 * p[pad::BodyDepth] * (0.3 + 0.7 * coupling);
    const double cavityBase = lerp (190.0, 42.0, p[pad::BodySize]) * lerp (1.25, 0.8, p[pad::BodyDepth]);
    const double cavityRatios[] = { 1.0, 1.93, 3.07 };
    for (int i = 0; i < 3; ++i)
        addMode (-cavityBase * cavityRatios[i], cavityGain, std::pow (cavityRatios[i], -1.2), 2.2 + i, 0.0);

    while (numModes % 4 != 0)
        addMode (1.0, 0.0, 0.0, 1.0, 0.0);
    numGroups = numModes / 4;

    // Keep the loudness of a strike roughly constant for all shapes.
    const double gain = weight > 1e-9 ? 0.9 / std::sqrt (weight) : 0.0;
    for (std::size_t g = 0; g < static_cast<std::size_t> (numGroups); ++g)
        for (int lane = 0; lane < 4; ++lane)
            input[g][lane] *= gain;
}

void BodyEngine::update (const double* p, double pitchRatio, double decayScale, double force, int hold, int modeLimit)
{
    const double k = pendingSamples * inverseFs / 0.012;
    smoothedEnergy += (pendingPeak - smoothedEnergy) * std::min (1.0, pendingPeak > smoothedEnergy ? 6.0 * k : k);
    pendingPeak = 0.0;
    pendingSamples = 0;

    const std::array<double, 14> key { p[pad::BodyModel], p[pad::BodyModeCount], p[pad::BodyMaterial], p[pad::BodyInharm],
                                       p[pad::BodyModalAmp], p[pad::BodyModalFreq], p[pad::BodyModalDecay], p[pad::BodyCoupling],
                                       p[pad::VoiceWidth], p[pad::BodyStrikePos], p[pad::BodySize], p[pad::BodyDepth],
                                       static_cast<double> (modeLimit), 0.0 };
    bool layoutChanged = false;
    for (std::size_t i = 0; i < key.size(); ++i)
        layoutChanged |= std::abs (key[i] - layoutKey[i]) > 1e-4;
    if (layoutChanged)
    {
        const int previousGroups = numGroups;
        layoutKey = key;
        rebuildLayout (p, modeLimit);
        for (int g = previousGroups; g < numGroups; ++g)
            re[static_cast<std::size_t> (g)] = im[static_cast<std::size_t> (g)] = Vec4 {};
    }

    // Fundamental of a membrane: f = 2.405 c / (pi D), wave speed c rises with tension.
    const double waveSpeed = 40.0 * std::pow (7.0, p[pad::BodyTension]);
    const double model = p[pad::BodyModel];
    const double glideDepth = model < 0.5 ? 0.09 : model < 1.5 ? 0.035 : 0.06;
    const double loudness = std::min (1.0, smoothedEnergy * 2.5);
    const double glide = 1.0 + glideDepth * (0.4 + force) * loudness;    // stretched skin: loud means sharp
    const double fundamental = 2.4048 * waveSpeed / (kPi * p[pad::BodyDiameter]) * pitchRatio * glide;

    double t60 = 0.22 * std::pow (55.0, p[pad::BodyResonance]) * std::pow (1.0 - 0.96 * p[pad::BodyDamping], 1.4);
    t60 *= decayScale * (model > 0.5 && model < 1.5 ? 1.35 : 1.0);
    double alpha = 6.9078 / t60;
    alpha *= 1.0 + 0.8 * loudness * p[pad::BodyDamping];                 // nonlinear damping
    if (hold == 1) alpha *= 0.02;
    if (hold == 2) alpha = 0.0;
    if (hold != 0 && smoothedEnergy > 1.5)                               // energy ceiling for endless sounds
        alpha += 4.0 * (smoothedEnergy - 1.5);

    if (! layoutChanged && std::abs (fundamental - lastFundamental) < 1e-4 * fundamental && std::abs (alpha - lastDecay) < 1e-3 * alpha + 1e-9)
        return;
    lastFundamental = fundamental;
    lastDecay = alpha;

    const double nyquistGuard = 0.46 * fs;
    for (int i = 0; i < numModes; ++i)
    {
        const auto n = static_cast<std::size_t> (i);
        const std::size_t group = n / 4;
        const int lane = i % 4;
        // Cavity modes carry a negative absolute frequency in ratio[].
        const double frequency = (ratio[n] < 0.0 ? -ratio[n] * std::sqrt (pitchRatio) : fundamental * ratio[n]) * jitter[n];
        if (frequency >= nyquistGuard)
        {
            cosine[group][lane] = sine[group][lane] = 0.0;               // silent instead of aliasing
            continue;
        }
        const double radius = std::exp (-alpha * lossFactor[n] * inverseFs);
        const double angle = kTwoPi * frequency * inverseFs;
        cosine[group][lane] = radius * std::cos (angle);
        sine[group][lane] = radius * std::sin (angle);
    }
}

void BodyEngine::render (const double* excitation, double* left, double* right, int numSamples)
{
    // Initialised here on purpose: MSVC 19.52 crashes (C1001) on a loop that assigns zero to both arrays.
    Vec4 sumLeft[32] {}, sumRight[32] {};

    // Each mode is a decaying rotation in the complex plane: exact frequency, no coefficient drift.
    for (std::size_t g = 0; g < static_cast<std::size_t> (numGroups); ++g)
    {
        Vec4 x = re[g], y = im[g];
        const Vec4 c = cosine[g], s = sine[g], in = input[g], gl = outLeft[g], gr = outRight[g];
        for (int n = 0; n < numSamples; ++n)
        {
            const double e = excitation[n];
            const Vec4 drive { e, e, e, e };
            const Vec4 nextX = c * x - s * y + in * drive;
            y = s * x + c * y;
            x = nextX;
            sumLeft[n] = sumLeft[n] + gl * y;
            sumRight[n] = sumRight[n] + gr * y;
        }
        re[g] = x;
        im[g] = y;
    }

    double peak = 0.0;
    for (int n = 0; n < numSamples; ++n)
    {
        left[n] = sum (sumLeft[n]);
        right[n] = sum (sumRight[n]);
        peak = std::max (peak, std::abs (left[n] + right[n]) * 0.5);
    }
    // Only accumulated here: update() evaluates it, so the result does not depend on the block size.
    pendingPeak = std::max (pendingPeak, peak);
    pendingSamples += numSamples;
}
} // namespace titan
