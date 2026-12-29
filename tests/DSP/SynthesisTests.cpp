#include "Test.h"

#include "Synthesis/BodyEngine.h"
#include "Synthesis/Envelope.h"
#include "Synthesis/ImpactEngine.h"
#include "Synthesis/MembraneModes.h"
#include "Synthesis/NoiseEngine.h"
#include "Synthesis/SubEngine.h"

using namespace titan;

namespace
{
std::vector<double> padDefaults()
{
    std::vector<double> p;
    for (int i = 0; i < pad::Count; ++i)
        p.push_back (ParameterRegistry::get()[padParameter (0, i)].defaultValue);
    return p;
}

std::vector<double> renderBody (std::vector<double> p, double fs, double seconds, int hold = 0)
{
    BodyEngine body;
    body.prepare (fs);
    body.start (p.data(), 1);
    std::vector<double> out;
    double l[32], r[32];
    for (int block = 0; block < static_cast<int> (seconds * fs / 32); ++block)
    {
        double e[32] {};
        if (block == 0) e[0] = 1.0;
        body.update (p.data(), 1.0, 1.0, 0.0, hold, 32);
        body.render (e, l, r, 32);
        for (int i = 0; i < 32; ++i) out.push_back (0.5 * (l[i] + r[i]));
    }
    return out;
}
} // namespace

TEST ("dsp", "membrane modes match the literature")
{
    const auto& t = MembraneModeTable::get();
    // Rossing, Science of Percussion Instruments: 1, 1.594, 2.136, 2.296, 2.653, 2.918
    const double expected[] = { 1.0, 1.594, 2.136, 2.296, 2.653, 2.918 };
    for (int i = 0; i < 6; ++i)
        CHECK_NEAR (t.mode (i).ratio, expected[i], 0.001);
    CHECK_NEAR (t.mode (0).zero, 2.404826, 1e-5);
    CHECK_NEAR (besselJ (0, 1.0), 0.7651976866, 1e-9);
    CHECK_NEAR (besselJ (3, 7.5), -0.2580609131, 1e-8);
    CHECK (std::abs (t.excitation (0, 0.0)) > 0.99);      // the centre drives the fundamental ...
    CHECK (std::abs (t.excitation (1, 0.0)) < 1e-9);      // ... but no mode with a nodal line through it
}

TEST ("dsp", "resonator tuning and decay time are exact at every sample rate")
{
    for (const double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        auto p = padDefaults();
        p[pad::BodyModeCount] = 4;
        p[pad::BodyStrikePos] = 0.0;            // only the (0,n) modes remain
        p[pad::BodyCoupling] = 0.0;
        p[pad::BodyDepth] = 0.0;
        p[pad::BodyDamping] = 0.0;
        p[pad::VoiceHumanize] = 0.0;
        p[pad::BodyTension] = 0.0;
        p[pad::BodyDiameter] = 0.5;
        const double expected = 2.4048 * 40.0 / (M_PI * 0.5);
        const auto out = renderBody (p, fs, 1.5);
        const auto half = static_cast<std::size_t> (0.5 * fs);
        double best = 0.0, bestLevel = 0.0;
        for (double f = expected * 0.97; f < expected * 1.04; f += 0.05)
            if (const double level = test::toneLevel (out, f, fs, half, half); level > bestLevel) { bestLevel = level; best = f; }
        CHECK_NEAR (best, expected, 0.6);
        const double t60 = 0.22 * std::pow (55.0, 0.5);
        const double db = 20.0 * std::log10 (test::rms (out, half, half / 4) / test::rms (out, 2 * half, half / 4));
        CHECK_NEAR (db, 60.0 * 0.5 / t60, 0.7);
    }
}

TEST ("dsp", "modal bank: mode count, material and infinite hold behave")
{
    auto p = padDefaults();
    p[pad::BodyModeCount] = 32;
    p[pad::BodyMaterial] = 0.0;
    // the strike itself is bright in both cases, the material shows in what keeps ringing
    const auto tail = [&p] { const auto x = renderBody (p, 48000, 0.5); return std::vector<double> (x.begin() + 7200, x.end()); };
    const double skin = test::brightness (tail(), 48000);
    p[pad::BodyMaterial] = 1.0;
    const double metal = test::brightness (tail(), 48000);
    CHECK (metal > 2.0 * skin);

    const auto normal = renderBody (padDefaults(), 48000, 6.0);
    const auto frozen = renderBody (padDefaults(), 48000, 6.0, 2);
    const std::size_t late = 48000 * 5;
    CHECK (test::rms (normal, late) < 1e-4);
    CHECK (test::rms (frozen, late) > 0.02);
    CHECK (test::rms (frozen, late) < 2.0);
}

TEST ("dsp", "impact: pulse area is the force, harder mallets are brighter")
{
    double previous = 0.0;
    for (const double hardness : { 0.1, 0.5, 0.9 })
    {
        auto p = padDefaults();
        p[pad::ImpactRandom] = 0.0;
        p[pad::ImpactType] = 1;
        ImpactEngine impact;
        impact.prepare (48000);
        Random random (3);
        double area = 0.0;
        std::vector<double> sound;
        for (int seed = 0; seed < 40; ++seed)
        {
            impact.start (p.data(), 0.7, hardness, random);
            for (int b = 0; b < 60; ++b)
            {
                double e[32] {}, d[32];
                impact.render (e, d, 32, random);
                for (int i = 0; i < 32; ++i) { area += e[i] / 40.0; sound.push_back (d[i]); }
            }
        }
        CHECK_NEAR (area, 0.7, 0.05);
        const double b = test::brightness (sound, 48000);
        CHECK (b > previous);
        previous = b;
    }
}

TEST ("dsp", "every impact type makes a finite sound that ends")
{
    for (int type = 0; type < 9; ++type)
    {
        auto p = padDefaults();
        p[pad::ImpactType] = type;
        ImpactEngine impact;
        impact.prepare (48000);
        Random random (1);
        impact.start (p.data(), 1.0, 0.5, random);
        double energy = 0.0;
        int blocks = 0;
        for (; blocks < 2000 && impact.isActive(); ++blocks)
        {
            double e[32] {}, d[32];
            impact.render (e, d, 32, random);
            for (int i = 0; i < 32; ++i) energy += e[i] * e[i] + d[i] * d[i];
        }
        CHECK (std::isfinite (energy) && energy > 1e-6);
        CHECK (blocks < 2000);
    }
}

TEST ("dsp", "sub engine: frequency, phase continuity, no DC, silence at the end")
{
    for (int wave = 0; wave < 5; ++wave)
    {
        auto p = padDefaults();
        p[pad::SubWave] = wave;
        p[pad::SubFrequency] = 50;
        p[pad::SubDive] = p[pad::SubPunch] = p[pad::SubHarmonics] = 0;
        p[pad::SubDecay] = 12;
        SubEngine sub;
        sub.prepare (48000);
        sub.start (p.data(), 0.0);
        std::vector<double> out;
        double l[32], r[32], largestStep = 0.0, mean = 0.0;
        for (int b = 0; b < 1500; ++b)
        {
            sub.update (p.data(), 1.0, 1.0, 0.0, false, 32);
            sub.render (l, r, 32);
            for (const double x : l)
            {
                if (! out.empty()) largestStep = std::max (largestStep, std::abs (x - out.back()));
                out.push_back (x);
                mean += x / 48000.0;
            }
        }
        CHECK (test::toneLevel (out, 50, 48000) > 0.15);
        CHECK (largestStep < 0.09);             // 50 Hz cannot move faster; a phase jump would
        CHECK (std::abs (mean) < 0.02);
    }

    // pitch dive reaches the target frequency
    auto p = padDefaults();
    p[pad::SubDive] = 24;
    p[pad::SubFrequency] = 40;
    SubEngine sub;
    sub.prepare (48000);
    sub.start (p.data(), 0.0);
    double l[32], r[32];
    sub.update (p.data(), 1.0, 1.0, 0.0, false, 32);
    CHECK (sub.frequency() > 150.0);
    for (int b = 0; b < 1500; ++b) { sub.update (p.data(), 1.0, 1.0, 0.0, false, 32); sub.render (l, r, 32); }
    CHECK_NEAR (sub.frequency(), 40.0, 0.1);
}

TEST ("dsp", "noise colours have the right slope and all types are finite")
{
    const auto renderNoise = [] (int type)
    {
        auto p = padDefaults();
        p[pad::NoiseType] = type;
        p[pad::NoiseCutoff] = 20000;
        p[pad::NoiseResonance] = 0.3;
        p[pad::NoiseDecay] = 8;
        p[pad::NoiseRandom] = 0;
        p[pad::NoiseTexture] = 0;
        NoiseEngine noise;
        noise.prepare (48000);
        Random random (9);
        noise.start (p.data(), random);
        std::vector<double> out;
        double l[32], r[32];
        for (int b = 0; b < 3000; ++b)
        {
            noise.update (p.data(), 1.0, 1.0, true, 32);
            noise.render (l, r, 32, random);
            for (const double x : l) { CHECK (std::isfinite (x)); out.push_back (x); }
        }
        return out;
    };
    const auto slope = [] (const std::vector<double>& x)                // dB per octave between 200 Hz and 3.2 kHz
    {
        double low = 0, high = 0;
        for (int i = 0; i < 60; ++i)
        {
            low += std::pow (test::toneLevel (x, 180 + i, 48000), 2);
            high += std::pow (test::toneLevel (x, 2880 + 16 * i, 48000), 2);
        }
        return 10 * std::log10 (high / low) / 4.0;
    };
    CHECK_NEAR (slope (renderNoise (NoiseEngine::White)), 0.0, 0.6);
    CHECK_NEAR (slope (renderNoise (NoiseEngine::Pink)), -3.0, 0.7);
    CHECK_NEAR (slope (renderNoise (NoiseEngine::Brown)), -6.0, 0.8);
    for (const int type : { NoiseEngine::Filtered, NoiseEngine::Metallic, NoiseEngine::Granular })
        CHECK (test::rms (renderNoise (type)) > 0.01);
}

TEST ("dsp", "envelopes: stages, all curves, sample-rate independence")
{
    for (int curve = 0; curve < 4; ++curve)
    {
        const double p[env::Count] = { 0.1, 0.05, 0.2, 0.4, 0.1, static_cast<double> (curve), 0.3 };
        double reference = -1.0;
        for (const double fs : { 44100.0, 192000.0 })
        {
            Envelope e;
            e.start();
            CHECK_NEAR (e.value (p), 0.0, 1e-9);
            double previous = 0.0, atHold = 0.0, atMiddle = 0.0;
            const int total = static_cast<int> (0.5 * fs);
            for (int i = 0; i < total; ++i)
            {
                e.advance (1.0 / fs);
                const double v = e.value (p), t = (i + 1) / fs;
                if (t < 0.0999) CHECK (v >= previous - 1e-9);
                if (std::abs (t - 0.12) < 0.6 / fs) atHold = v;
                if (std::abs (t - 0.25) < 0.6 / fs) atMiddle = v;
                previous = v;
            }
            CHECK_NEAR (atHold, 1.0, 1e-9);
            CHECK_NEAR (e.value (p), 0.4, 1e-9);
            if (reference >= 0.0) CHECK_NEAR (atMiddle, reference, 2e-3);
            reference = atMiddle;
            e.release();
            e.advance (0.11);
            CHECK (e.isFinished (p));
            CHECK_NEAR (e.value (p), 0.0, 1e-9);
        }
    }
}
