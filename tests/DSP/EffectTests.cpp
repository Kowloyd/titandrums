#include "Test.h"

#include "Effects/FxRack.h"

using namespace titan;

namespace
{
/** The rack with every effect off, ready to switch single ones on. */
struct Rack
{
    std::vector<double> g;
    FxRack rack;
    double fs;

    explicit Rack (double sampleRate = 48000.0) : fs (sampleRate)
    {
        for (int i = 0; i < glob::Count; ++i) g.push_back (ParameterRegistry::get()[i].defaultValue);
        for (int e = 0; e < fx::Count; ++e) { (*this)[glob::fxOn (e)] = 0; (*this)[glob::fxMix (e)] = 1; }
        rack.prepare (fs);
    }
    double& operator[] (int i) { return g[static_cast<std::size_t> (i)]; }
    void on (int effect) { (*this)[glob::fxOn (effect)] = 1; }

    /** Processes mono input on both channels (right optionally inverted), returns left. */
    std::vector<double> run (std::vector<double> x, bool send = false, double rightSign = 1.0, std::vector<double>* rightOut = nullptr)
    {
        x.resize ((x.size() + 31) / 32 * 32);
        std::vector<double> right (x);
        for (auto& v : right) v *= rightSign;
        const std::vector<double> zero (32, 0.0);
        for (std::size_t i = 0; i < x.size(); i += 32)
        {
            rack.update (g.data());
            const std::vector<double> input (x.begin() + static_cast<long> (i), x.begin() + static_cast<long> (i) + 32);
            rack.process (&x[i], &right[i], send ? input.data() : zero.data(), send ? input.data() : zero.data(), 32);
        }
        if (rightOut != nullptr) *rightOut = right;
        return x;
    }
};

std::vector<double> sine (double frequency, double level, double seconds, double fs = 48000.0)
{
    std::vector<double> x (static_cast<std::size_t> (seconds * fs));
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = level * std::sin (2.0 * M_PI * frequency * static_cast<double> (i) / fs);
    return x;
}
double toDb (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }
} // namespace

TEST ("dsp", "bypassed rack is bit transparent apart from the reported latency")
{
    Rack r;
    const auto in = sine (330, 0.5, 0.2);
    const auto out = r.run (in);
    const auto latency = static_cast<std::size_t> (r.rack.latency());
    double error = 0.0;
    for (std::size_t i = latency; i < in.size(); ++i) error = std::max (error, std::abs (out[i] - in[i - latency]));
    CHECK (error == 0.0);
}

TEST ("dsp", "half-band oversampler rejects aliases")
{
    // A 15 kHz tone cubed creates 45 kHz, which would fold to 3 kHz without oversampling.
    Oversampled o;
    auto x = sine (15000, 0.9, 0.5);
    auto naive = x;
    for (auto& v : naive) v = v * v * v;
    for (auto& v : x) v = o.process (v, [] (double y) { return y * y * y; });
    CHECK (toDb (test::toneLevel (naive, 3000, 48000, 4800)) > -20.0);
    CHECK (toDb (test::toneLevel (x, 3000, 48000, 4800)) < -85.0);
    Oversampled clean;
    auto y = sine (1000, 0.5, 0.3);
    for (auto& v : y) v = clean.process (v, [] (double z) { return z; });
    CHECK_NEAR (test::toneLevel (y, 1000, 48000, 4800), 0.5, 1e-3);
}

TEST ("dsp", "three-band splitter sums flat")
{
    for (const double f : { 40.0, 160.0, 700.0, 2500.0, 9000.0 })
    {
        ThreeBandSplitter s;
        s.set (160, 2500, 48000);
        auto x = sine (f, 0.5, 0.5);
        for (auto& v : x) { double b[3]; s.split (0, v, b); v = b[0] + b[1] + b[2]; }
        CHECK_NEAR (toDb (test::toneLevel (x, f, 48000, 9600) / 0.5), 0.0, 0.05);
    }
}

TEST ("dsp", "limiter: the ceiling holds for extreme input")
{
    Rack r;
    r.on (fx::Limiter);
    r[glob::LimCeiling] = -1.0;
    r[glob::LimGain] = 18.0;
    Random random (4);
    std::vector<double> x (48000);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = random.bipolar() * (i % 4000 < 40 ? 6.0 : 0.3);
    double peak = 0.0;
    for (const double v : r.run (x)) peak = std::max (peak, std::abs (v));
    CHECK (peak <= std::pow (10.0, -1.0 / 20.0) + 1e-9);

    // The look-ahead must do the work, not the final clamp.
    LookaheadLimiter l;
    l.prepare (48000);
    l.set (100);
    double raw = 0.0;
    for (int i = 0; i < 48000; ++i)
    {
        double a = random.bipolar() * (i % 3000 < 20 ? 8.0 : 0.5), b = a;
        l.process (a, b, 1.0, 0.5, 0.9989);     // just below the amount at which the clamp is active
        raw = std::max (raw, std::abs (a));
    }
    CHECK (raw < 0.5 * 1.03);
}

TEST ("dsp", "parametric EQ hits its gains")
{
    Rack r;
    r.on (fx::ParametricEq);
    r[glob::EqLowGain] = 6; r[glob::EqMid1Freq] = 500; r[glob::EqMid1Gain] = -9; r[glob::EqMid1Q] = 2; r[glob::EqHighGain] = 4;
    CHECK_NEAR (toDb (test::toneLevel (r.run (sine (20, 0.1, 1.0)), 20, 48000, 24000) / 0.1), 6.0, 0.4);
    CHECK_NEAR (toDb (test::toneLevel (r.run (sine (500, 0.1, 0.5)), 500, 48000, 9600) / 0.1), -9.0, 0.3);
    CHECK_NEAR (toDb (test::toneLevel (r.run (sine (19000, 0.1, 0.5)), 19000, 48000, 9600) / 0.1), 4.0, 0.4);
}

TEST ("dsp", "reverb: decay time, stability at maximum settings, silence without input")
{
    Rack r;
    r.on (fx::Reverb);
    r[glob::RevDecay] = 2.0; r[glob::RevDamp] = 20000; r[glob::RevLowCut] = 20; r[glob::RevPreDelay] = 0;
    std::vector<double> x (48000 * 4);
    x[0] = 1.0;
    auto out = r.run (x, true);
    out[static_cast<std::size_t> (r.rack.latency())] = 0.0;
    const double drop = toDb (test::rms (out, 14400, 9600)) - toDb (test::rms (out, 62400, 9600));
    CHECK_NEAR (drop, 30.0, 3.0);               // one second at T60 = 2 s

    Rack extreme;
    extreme.on (fx::Reverb);
    extreme[glob::RevDecay] = 20; extreme[glob::RevSize] = 1; extreme[glob::RevMod] = 1; extreme[glob::RevDamp] = 20000;
    std::vector<double> noise (48000 * 20);
    Random random (2);
    for (auto& v : noise) v = random.bipolar();
    double peak = 0.0;
    for (const double v : extreme.run (noise, true)) peak = std::max (peak, std::abs (v));
    CHECK (std::isfinite (peak) && peak < 120.0);
}

TEST ("dsp", "distortion, drive, crusher, compressor, transient designer and width do their job")
{
    const auto harmonics = [] (const std::vector<double>& x) { return test::toneLevel (x, 1500, 48000, 9600) / test::toneLevel (x, 500, 48000, 9600); };
    for (const int effect : { fx::Saturation, fx::TubeDrive, fx::MultibandDistortion })
    {
        Rack r;
        r.on (effect);
        r[glob::SatDrive] = r[glob::TubeDrive] = r[glob::MbdMid] = 24;
        const auto out = r.run (sine (500, 0.5, 0.5));
        CHECK (harmonics (out) > 0.05);
        double mean = 0.0;
        for (std::size_t i = 9600; i < out.size(); ++i) mean += out[i] / static_cast<double> (out.size() - 9600);
        CHECK (std::abs (mean) < 0.01);         // the asymmetric tube stage must not leave DC
    }
    {
        Rack r;
        r.on (fx::TubeDrive);
        const auto out = r.run (sine (500, 0.5, 0.5));
        CHECK (test::toneLevel (out, 1000, 48000, 9600) > 0.005);       // even harmonics
    }
    {
        Rack r;
        r.on (fx::BitCrusher);
        r[glob::CrushBits] = 3; r[glob::CrushRate] = 48000;
        for (const double v : r.run (sine (100, 0.9, 0.1))) CHECK_NEAR (std::remainder (v * 4.0, 1.0), 0.0, 1e-9);
    }
    {
        Rack r;
        r.on (fx::MultibandCompressor);
        r[glob::CompMid] = -30; r[glob::CompRatio] = 4; r[glob::CompMakeup] = 0; r[glob::CompAttack] = 1;
        const double out = toDb (test::toneLevel (r.run (sine (700, 0.316, 1.0)), 700, 48000, 24000));
        CHECK_NEAR (out, -10.0 - 0.75 * 20.0, 1.5);                     // 20 dB above threshold at 4:1
    }
    {
        std::vector<double> burst (24000);
        for (std::size_t i = 4800; i < burst.size(); ++i) burst[i] = 0.3 * std::sin (0.05 * static_cast<double> (i));
        Rack plus, minus;
        plus.on (fx::TransientDesigner); minus.on (fx::TransientDesigner);
        plus[glob::TransAttack] = 1; minus[glob::TransAttack] = -1;
        CHECK (test::rms (plus.run (burst), 4800, 960) > 1.5 * test::rms (minus.run (burst), 4800, 960));
    }
    {
        Rack r;
        r.on (fx::StereoWidth);
        r[glob::WidthAmount] = 0;
        CHECK (test::rms (r.run (sine (1000, 0.5, 0.2), false, -1.0), 2400) < 1e-3);    // pure side signal vanishes
        Rack low;
        low.on (fx::StereoWidth);
        low[glob::WidthAmount] = 1; low[glob::WidthMono] = 400;
        CHECK (test::rms (low.run (sine (40, 0.5, 0.5), false, -1.0), 9600) < 0.02);    // bass is mono
    }
}

TEST ("dsp", "effect order and parallel path change the result without clicks")
{
    const auto render = [] (bool swapped, bool parallel, bool changeWhileRunning)
    {
        Rack r;
        r.on (fx::Saturation); r.on (fx::BitCrusher);
        r[glob::CrushBits] = 4; r[glob::SatDrive] = 20;
        const auto swap = [&r] { r[glob::fxOrder (1)] = fx::BitCrusher; r[glob::fxOrder (4)] = fx::Saturation; };
        if (swapped) swap();
        if (parallel) r[glob::fxPath (fx::Saturation)] = 1;
        auto a = r.run (sine (200, 0.4, 0.1));
        if (changeWhileRunning) { swap(); a = r.run (sine (200, 0.4, 0.1)); }
        return a;
    };
    const auto normal = render (false, false, false), swapped = render (true, false, false), parallel = render (false, true, false);
    double d1 = 0, d2 = 0;
    for (std::size_t i = 0; i < normal.size(); ++i) { d1 += std::abs (normal[i] - swapped[i]); d2 += std::abs (normal[i] - parallel[i]); }
    CHECK (d1 > 1.0);
    CHECK (d2 > 1.0);
    CHECK (test::rms (render (false, false, true)) > 0.05);

    // Broken order parameters (duplicates) still give every effect exactly one place.
    Rack r;
    for (int i = 0; i < fx::Count; ++i) r[glob::fxOrder (i)] = 3;
    CHECK_NEAR (test::rms (r.run (sine (200, 0.5, 0.2)), 4800), 0.5 / std::sqrt (2.0), 0.01);
}

TEST ("dsp", "distortion depends on the drive, not on how many drums arrive at once")
{
    for (const int effect : { fx::Saturation, fx::TubeDrive, fx::MultibandDistortion })
    {
        const auto measure = [effect] (double level)
        {
            Rack r;
            r.on (effect);
            r[glob::SatDrive] = r[glob::TubeDrive] = r[glob::MbdMid] = 9;
            const auto out = r.run (sine (700, level, 1.0));
            const double tone = test::toneLevel (out, 700, 48000, 24000);
            return std::pair { toDb (test::toneLevel (out, 2100, 48000, 24000) / tone), toDb (tone) };
        };
        const auto normal = measure (0.5), stacked = measure (2.0);         // four times the level: +12 dB
        CHECK_NEAR (stacked.first, normal.first, 1.0);                      // same colour ...
        CHECK_NEAR (stacked.second - normal.second, 6.0, 1.0);              // ... and still a bigger hit
    }
}
