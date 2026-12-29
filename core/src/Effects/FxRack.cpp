#include "Effects/FxRack.h"

#include "titan/Types.h"

namespace titan
{
void FxRack::prepare (double sampleRate)
{
    fs = sampleRate;
    g = nullptr;                             // the next update() jumps to its values
    HalfBand::coefficients();
    transient.prepare (fs);
    compressors[0].prepare (0.018, fs);
    compressors[1].prepare (0.004, fs);
    compressors[2].prepare (0.001, fs);
    saturationSplit.set (120.0, fs);
    tubeSplit.set (120.0, fs);
    saturationLevel.prepare (fs);
    tubeLevel.prepare (fs);
    for (auto& level : distortionLevel) level.prepare (fs);
    reverb.prepare (fs);
    limiter.prepare (fs);
    tubeDcCoefficient = 1.0 - std::exp (-kTwoPi * 12.0 / fs);
    limiterDcCoefficient = 1.0 - std::exp (-kTwoPi * 5.0 / fs);
    for (int i = 0; i < fx::Count; ++i)
    {
        routing.order[static_cast<std::size_t> (i)] = i;
        routing.path[static_cast<std::size_t> (i)] = 0;
    }
    reset();
}

void FxRack::reset()
{
    transient.reset();
    saturationSplit.reset();
    tubeSplit.reset();
    saturationLevel.reset();
    tubeLevel.reset();
    for (auto& level : distortionLevel) level.reset();
    for (int c = 0; c < 2; ++c)
    {
        saturation[c].reset();
        tube[c].reset();
        for (auto& band : distortion[c]) band.reset();
        for (auto& band : eq[c]) band.reset();
        satLowpass[c] = tubeDc[c] = crushHold[c] = 0.0;
    }
    distortionBands.reset();
    compressorBands.reset();
    for (auto& c : compressors) c.reset();
    reverb.reset();
    monoFilter.reset();
    limiter.reset();
    limiterDc[0] = limiterDc[1] = 0.0;
    crushPhase = 1.0;
    duck = 1.0;
}

void FxRack::readRouting (const double* globals)
{
    // The order parameters may name an effect twice while a user edits them. The first mention wins and
    // missing effects are appended, so the result is always a valid permutation.
    std::array<bool, fx::Count> used {};
    std::size_t position = 0;
    for (int slot = 0; slot < fx::Count; ++slot)
    {
        const auto effect = static_cast<std::size_t> (std::clamp (static_cast<int> (globals[glob::fxOrder (slot)]), 0, fx::Count - 1));
        if (! used[effect])
        {
            used[effect] = true;
            wantedRouting.order[position++] = static_cast<int> (effect);
        }
    }
    for (std::size_t e = 0; e < used.size(); ++e)
    {
        if (! used[e])
            wantedRouting.order[position++] = static_cast<int> (e);
        wantedRouting.path[e] = globals[glob::fxPath (static_cast<int> (e))] > 0.5 ? 1 : 0;
    }
}

void FxRack::update (const double* globals)
{
    const bool firstUpdate = g == nullptr;
    g = globals;
    readRouting (g);
    if (firstUpdate)
        routing = wantedRouting;
    for (int e = 0; e < fx::Count; ++e)
    {
        auto& a = amount[static_cast<std::size_t> (e)];
        const double target = g[glob::fxOn (e)] > 0.5 ? g[glob::fxMix (e)] : 0.0;
        // An effect that was off starts with clean state instead of an old tail.
        if (a.value <= 1e-6 && target > 0.0 && ! firstUpdate)
            switch (e)
            {
                case fx::Reverb:              reverb.reset(); break;
                case fx::Saturation:          for (auto& s : saturation) s.reset(); break;
                case fx::TubeDrive:           for (auto& s : tube) s.reset(); break;
                case fx::MultibandDistortion: distortionBands.reset(); break;
                case fx::MultibandCompressor: compressorBands.reset(); break;
                default: break;
            }
        if (firstUpdate)
            a.value = target;
        // moves at most the full range in about 5 ms
        const double limit = kControlInterval / (0.005 * fs);
        a.step = std::clamp (target - a.value, -limit, limit) / kControlInterval;
    }

    satGain = dbToGain (g[glob::SatDrive]);
    satMakeup = std::pow (satGain, -0.6);
    satCoefficient = 1.0 - std::exp (-kTwoPi * std::min (g[glob::SatTone], 0.45 * fs) / fs);
    tubeGain = dbToGain (g[glob::TubeDrive]);
    tubeBias = 0.7 * g[glob::TubeBias];
    tubeMakeup = std::pow (tubeGain, -0.6);
    const int driveParameters[3] = { glob::MbdLow, glob::MbdMid, glob::MbdHigh };
    for (int b = 0; b < 3; ++b)
    {
        mbdGain[b] = dbToGain (g[driveParameters[b]]);
        mbdMakeup[b] = std::pow (mbdGain[b], -0.65);
    }
    distortionBands.set (g[glob::MbdXLow], g[glob::MbdXHigh], fs);
    compressorBands.set (150.0, 2800.0, fs);
    crushLevels = std::exp2 (g[glob::CrushBits] - 1.0);
    crushStep = std::min (1.0, g[glob::CrushRate] / fs);
    const int thresholds[3] = { glob::CompLow, glob::CompMid, glob::CompHigh };
    for (int b = 0; b < 3; ++b)
        compressors[b].set (g[thresholds[b]], g[glob::CompRatio], g[glob::CompAttack], g[glob::CompRelease] * (b == 0 ? 1.4 : 1.0), fs);
    compMakeup = dbToGain (g[glob::CompMakeup]);

    using Shape = BiquadCoefficients::Shape;
    if (g[glob::fxOn (fx::ParametricEq)] > 0.5)
    {
        eqCoefficients[0].set (Shape::LowShelf, g[glob::EqLowFreq], g[glob::EqLowGain], 0.707, fs);
        eqCoefficients[1].set (Shape::Peak, g[glob::EqMid1Freq], g[glob::EqMid1Gain], g[glob::EqMid1Q], fs);
        eqCoefficients[2].set (Shape::Peak, g[glob::EqMid2Freq], g[glob::EqMid2Gain], g[glob::EqMid2Q], fs);
        eqCoefficients[3].set (Shape::HighShelf, g[glob::EqHighFreq], g[glob::EqHighGain], 0.707, fs);
    }
    reverb.set (g[glob::RevSize], g[glob::RevDecay], g[glob::RevPreDelay], g[glob::RevDamp], g[glob::RevLowCut], g[glob::RevMod]);
    monoCoefficients.set (g[glob::WidthMono], 0.3, fs);
    limiter.set (g[glob::LimRelease]);
    limGain = dbToGain (g[glob::LimGain]);
    limCeiling = dbToGain (g[glob::LimCeiling]);
}

void FxRack::process (double* left, double* right, const double* sendLeft, const double* sendRight, int numSamples)
{
    double parallelL[kControlInterval], parallelR[kControlInterval];
    bool anyParallel = false;
    for (const int path : routing.path)
        anyParallel |= path == 1;
    if (anyParallel)
    {
        std::copy_n (left, numSamples, parallelL);
        std::copy_n (right, numSamples, parallelR);
    }

    for (const int effect : routing.order)
        if (routing.path[static_cast<std::size_t> (effect)] == 0)
            processEffect (effect, left, right, sendLeft, sendRight, numSamples);

    if (anyParallel)
    {
        for (const int effect : routing.order)
            if (routing.path[static_cast<std::size_t> (effect)] == 1)
                processEffect (effect, parallelL, parallelR, sendLeft, sendRight, numSamples);
        const double gain = g[glob::FxParallelGain];
        for (int i = 0; i < numSamples; ++i)
        {
            left[i] += gain * parallelL[i];
            right[i] += gain * parallelR[i];
        }
    }

    const bool changing = ! (routing == wantedRouting);
    if (changing || duck < 1.0)
    {
        const double step = 1.0 / (0.005 * fs);
        for (int i = 0; i < numSamples; ++i)
        {
            duck = std::clamp (duck + (changing ? -step : step), 0.0, 1.0);
            left[i] *= duck;
            right[i] *= duck;
        }
        if (changing && duck <= 0.0)
            routing = wantedRouting;
    }
}

void FxRack::processEffect (int effect, double* l, double* r, const double* sendL, const double* sendR, int n)
{
    auto& ramp = amount[static_cast<std::size_t> (effect)];
    const double startAmount = ramp.value;
    ramp.value = std::clamp (ramp.value + ramp.step * n, 0.0, 1.0);
    const bool idle = startAmount <= 1e-6 && ramp.value <= 1e-6;
    // The limiter keeps running while bypassed: its delay is part of the reported latency.
    if (idle && effect != fx::Limiter)
        return;
    const auto wetAt = [&] (int i) { return std::clamp (startAmount + ramp.step * i, 0.0, 1.0); };
    double* const channel[2] = { l, r };

    switch (effect)
    {
        case fx::TransientDesigner:
            for (int i = 0; i < n; ++i)
            {
                const double gain = transient.process (std::max (std::abs (l[i]), std::abs (r[i])), g[glob::TransAttack], g[glob::TransSustain]);
                const double applied = lerp (1.0, gain, wetAt (i));
                l[i] *= applied;
                r[i] *= applied;
            }
            break;

        // The three waveshapers: dry and wet are mixed at the high rate, so both pass the same filters and
        // stay in phase. Saturation and tube leave everything below 120 Hz clean (the multiband distortion
        // has its own low control for that). The leveler looks at both channels, otherwise the stereo image would move.
        case fx::Saturation:
            for (int i = 0; i < n; ++i)
            {
                const double wet = wetAt (i);
                double low[2], high[2];
                for (int c = 0; c < 2; ++c)
                    saturationSplit.split (c, channel[c][i], low[c], high[c]);
                const double scale = saturationLevel.process (std::max (std::abs (high[0]), std::abs (high[1])));
                const double in = satGain * scale, out = satMakeup * DriveLeveler::restore (scale);
                for (int c = 0; c < 2; ++c)
                {
                    const double y = saturation[c].process (high[c], [&] (double x) { return lerp (x, std::tanh (x * in) * out, wet); });
                    satLowpass[c] += satCoefficient * (y - satLowpass[c]);
                    channel[c][i] = low[c] + lerp (y, satLowpass[c], wet);
                }
            }
            break;

        case fx::TubeDrive:
        {
            const double centre = std::tanh (tubeBias);
            for (int i = 0; i < n; ++i)
            {
                const double wet = wetAt (i);
                double low[2], high[2];
                for (int c = 0; c < 2; ++c)
                    tubeSplit.split (c, channel[c][i], low[c], high[c]);
                const double scale = tubeLevel.process (std::max (std::abs (high[0]), std::abs (high[1])));
                const double in = tubeGain * scale, out = tubeMakeup * DriveLeveler::restore (scale);
                for (int c = 0; c < 2; ++c)
                {
                    // Bias moves the working point: positive and negative halves clip differently (even harmonics).
                    const double y = tube[c].process (high[c], [&] (double x) { return lerp (x, (std::tanh (x * in + tubeBias) - centre) * out, wet); });
                    tubeDc[c] += tubeDcCoefficient * (y - tubeDc[c]);
                    channel[c][i] = low[c] + y - tubeDc[c] * wet;
                }
            }
            break;
        }

        case fx::MultibandDistortion:
            for (int i = 0; i < n; ++i)
            {
                const double wet = wetAt (i);
                double band[2][3], total[2] = { 0.0, 0.0 };
                distortionBands.split (0, l[i], band[0]);
                distortionBands.split (1, r[i], band[1]);
                for (int b = 0; b < 3; ++b)
                {
                    const double scale = distortionLevel[b].process (std::max (std::abs (band[0][b]), std::abs (band[1][b])));
                    const double in = mbdGain[b] * scale, out = mbdMakeup[b] * DriveLeveler::restore (scale);
                    for (int c = 0; c < 2; ++c)
                        total[c] += distortion[c][b].process (band[c][b], [&] (double x) { return lerp (x, std::tanh (x * in) * out, wet); });
                }
                l[i] = total[0];
                r[i] = total[1];
            }
            break;

        case fx::BitCrusher:
            for (int i = 0; i < n; ++i)
            {
                crushPhase += crushStep;
                if (crushPhase >= 1.0)
                {
                    crushPhase -= std::floor (crushPhase);
                    for (int c = 0; c < 2; ++c)
                        crushHold[c] = std::round (channel[c][i] * crushLevels) / crushLevels;
                }
                for (int c = 0; c < 2; ++c)
                    channel[c][i] = lerp (channel[c][i], crushHold[c], wetAt (i));
            }
            break;

        case fx::MultibandCompressor:
            for (int i = 0; i < n; ++i)
            {
                double bandL[3], bandR[3], outL = 0.0, outR = 0.0;
                compressorBands.split (0, l[i], bandL);
                compressorBands.split (1, r[i], bandR);
                const double wet = wetAt (i);
                for (int b = 0; b < 3; ++b)
                {
                    const double gain = lerp (1.0, compMakeup * compressors[b].process (std::max (std::abs (bandL[b]), std::abs (bandR[b]))), wet);
                    outL += bandL[b] * gain;
                    outR += bandR[b] * gain;
                }
                l[i] = outL;
                r[i] = outR;
            }
            break;

        case fx::ParametricEq:
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                {
                    double y = channel[c][i];
                    for (int b = 0; b < 4; ++b)
                        y = eq[c][b].process (eqCoefficients[b], y);
                    channel[c][i] = lerp (channel[c][i], y, wetAt (i));
                }
            break;

        case fx::Reverb:                                    // additive: the dry signal is never reduced
        {
            const double insert = g[glob::RevInsert];
            for (int i = 0; i < n; ++i)
            {
                double wetL = 0.0, wetR = 0.0;
                reverb.process (sendL[i] + insert * l[i], sendR[i] + insert * r[i], wetL, wetR);
                const double wet = 3.0 * wetAt (i);
                l[i] += wet * wetL;
                r[i] += wet * wetR;
            }
            break;
        }

        case fx::StereoWidth:
            for (int i = 0; i < n; ++i)
            {
                const double mid = 0.5 * (l[i] + r[i]);
                double side = 0.5 * (l[i] - r[i]);
                const double wideSide = monoFilter.process (monoCoefficients, side).high * g[glob::WidthAmount];
                side = lerp (side, wideSide, wetAt (i));
                l[i] = mid + side;
                r[i] = mid - side;
            }
            break;

        case fx::Limiter:
            for (int i = 0; i < n; ++i)
            {
                // Clipping an asymmetric drum waveform leaves DC that would eat headroom.
                const double wet = wetAt (i);
                for (int c = 0; c < 2; ++c)
                {
                    limiterDc[c] += limiterDcCoefficient * (channel[c][i] - limiterDc[c]);
                    channel[c][i] -= limiterDc[c] * wet;
                }
                limiter.process (l[i], r[i], limGain, limCeiling, wet);
            }
            break;

        default: break;
    }
}
} // namespace titan
