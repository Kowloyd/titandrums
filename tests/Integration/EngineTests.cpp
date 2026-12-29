#include "Test.h"

#include "Utilities/Math.h"

using namespace titan;

TEST ("integration", "16 voices sound together, the 17th steals, the limit is configurable")
{
    test::Player p;
    for (int i = 0; i < 16; ++i) p.note (i % 12, 100, i * 100);
    p.run (0.06);
    CHECK (p.engine.telemetry().activeVoices == 16);
    for (int i = 0; i < 20; ++i) p.note (i % 12, 100, p.position + i * 50);
    p.run (0.05);
    CHECK (p.engine.telemetry().activeVoices == 16);
    p.engine.parameters().set (glob::Polyphony, 4);
    p.note (0, 100, p.position + 100);
    p.run (0.05);
    CHECK (p.engine.telemetry().activeVoices == 4);
}

TEST ("integration", "every factory preset: all pads and the sequencer are audible, finite and below full scale")
{
    for (int i = 0; i < numFactoryPresets(); ++i)
    {
        test::Player p (44100.0, 512);
        p.engine.loadPreset (makeFactoryPreset (i));
        for (int k = 0; k < kNumPads; ++k) p.note (k, 127, 100 + k * 4410);
        p.run (2.5);
        for (int k = 0; k < kNumPads; ++k)
            if (p.engine.parameters().get (padParameter (k, pad::VoiceReverse)) < 0.5)     // swells start silent
                CHECK (p.peak (0.1 * k + 0.004, 0.1 * k + 0.1) > 0.01);
        p.engine.play();
        p.run (5.0);
        CHECK (p.peak (2.5) > 0.05);
        CHECK (p.peak() <= 1.0);
        CHECK (p.engine.telemetry().recoveredFaults == 0);
        double mean = 0.0;
        for (const double x : p.left) mean += x / static_cast<double> (p.left.size());
        CHECK (std::abs (mean) < 2e-3);                              // below -54 dBFS
    }
}

TEST ("integration", "each default pad alone is audible and ends")
{
    for (int k = 0; k < kNumPads; ++k)
    {
        test::Player p;
        p.note (k, 110, 0);
        p.run (1.0);
        CHECK (p.peak (0.0, 1.0) > 0.03);
        p.run (24.0);
        CHECK (p.engine.telemetry().activeVoices == 0);
        CHECK (p.peak (24.0) < 1e-3);
    }
}

TEST ("integration", "output is identical for every buffer size")
{
    std::vector<double> reference;
    for (const int size : { 512, 1, 17, 32, 100, 2048 })
    {
        test::Player p (48000.0, size);
        p.engine.loadPreset (makeFactoryPreset (16));
        p.run (0.0);
        p.engine.play();
        p.note (4, 120, 5001);
        p.note (14, 90, 9777);
        p.run (1.5);
        if (reference.empty()) { reference = p.left; continue; }
        double error = 0.0;
        for (std::size_t i = 0; i < reference.size(); ++i) error = std::max (error, std::abs (reference[i] - p.left[i]));
        CHECK (error < 1e-6);
    }
}

TEST ("integration", "all sample rates give the same pitch and level")
{
    double level = 0.0;
    for (const double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        test::Player p (fs, 256);
        for (int e = 0; e < fx::Count; ++e) p.engine.parameters().set (glob::fxOn (e), 0);
        p.note (9, 127, 0);
        p.run (1.5);
        const double r = test::rms (p.left);
        if (level == 0.0) level = r;
        CHECK_NEAR (20.0 * std::log10 (r / level), 0.0, 0.5);
        CHECK (p.engine.telemetry().recoveredFaults == 0);
    }
}

TEST ("integration", "re-preparing with another sample rate works repeatedly")
{
    test::Player p;
    for (const double fs : { 96000.0, 44100.0, 192000.0, 48000.0 })
    {
        p.engine.prepare ({ fs, 16, 1, false });
        const auto start = p.left.size();
        p.note (0, 120, p.position);
        p.run (0.2);
        CHECK (test::rms (p.left, start) > 0.005);
    }
    p.engine.shutdown();
    const auto start = p.left.size();
    p.run (0.1);
    CHECK (test::rms (p.left, start) == 0.0);
}

TEST ("integration", "velocity changes level and tone")
{
    const auto hit = [] (int velocity)
    {
        test::Player p;
        for (int e = 0; e < fx::Count; ++e) p.engine.parameters().set (glob::fxOn (e), 0);
        p.engine.parameters().set (padParameter (1, pad::VoiceVelMorph), 1.0);
        p.note (1, velocity, 0);
        p.run (0.3);
        return p.left;
    };
    const auto soft = hit (40), hard = hit (127);
    CHECK (test::rms (hard) > 3.0 * test::rms (soft));
    CHECK (test::brightness (hard, 48000) > 1.15 * test::brightness (soft, 48000));
}

TEST ("integration", "sample-accurate automation and step locks reach the sound")
{
    TitanEngine e;
    e.prepare ({ 48000, 16, 1, false });
    std::vector<float> l (2048), r (2048);
    float* channels[2] = { l.data(), r.data() };
    const TitanMidiEvent midi[] = { TitanMidiEvent::noteOn (1000, 36, 127) };
    const TitanParameterEvent mute[] = { { 1000, padParameter (0, pad::VoiceLevel), 0.0 } };
    e.process (TitanAudioBuffer { channels, 2, 2048 }, midi, {}, mute);
    CHECK (e.parameters().get (padParameter (0, pad::VoiceLevel)) == 0.0);
    double peak = 0.0;
    for (const float x : l) peak = std::max (peak, static_cast<double> (std::abs (x)));
    CHECK (peak < 1e-6);

    const auto play = [] (bool lock)
    {
        test::Player p;
        auto s = std::make_unique<TitanSequencerState>();
        auto& step = s->patterns[0].lanes[0].steps[0];
        step.enabled = true;
        if (lock)
        {
            step.setLock (StepLock::Pitch, 24.0);
            step.setLock (StepLock::SubAmount, 0.0);
            step.setLock (StepLock::Pan, 1.0);
        }
        for (int i = 0; i < fx::Count; ++i) p.engine.parameters().set (glob::fxOn (i), 0);
        p.engine.setSequencerState (*s);
        p.engine.play();
        p.run (0.5);
        return std::pair { p.left, p.right };
    };
    const auto plain = play (false), locked = play (true);
    CHECK (test::brightness (locked.second, 48000) > 1.8 * test::brightness (plain.second, 48000));
    CHECK (test::rms (locked.first) < 0.01 * test::rms (locked.second));
}

TEST ("integration", "state survives capture, JSON and restore; both engines sound the same")
{
    test::Player a;
    a.engine.loadPreset (makeFactoryPreset (24));
    a.engine.parameters().set (padParameter (4, pad::BodyDiameter), 1.77);
    Step step;
    step.enabled = true;
    step.ratchets = 3;
    a.engine.setStep (0, 9, 5, step);
    TitanPreset restored;
    CHECK (TitanPreset::fromJson (a.engine.capturePreset().toJson(), restored));
    test::Player b;
    b.engine.loadPreset (restored);
    CHECK_NEAR (b.engine.parameters().get (padParameter (4, pad::BodyDiameter)), 1.77, 1e-12);
    CHECK (b.engine.sequencerState()->patterns[0].lanes[9].steps[5] == step);
    a.engine.play(); b.engine.play();
    a.run (2.0); b.run (2.0);
    double error = 0.0;
    for (std::size_t i = 0; i < a.left.size(); ++i) error = std::max (error, std::abs (a.left[i] - b.left[i]));
    CHECK (error < 1e-6);
}

TEST ("integration", "choke groups, multi-strike, reverse, freeze and infinite decay")
{
    const auto dry = [] (test::Player& p) { for (int e = 0; e < fx::Count; ++e) p.engine.parameters().set (glob::fxOn (e), 0); };
    {
        test::Player p; dry (p);
        p.engine.parameters().set (padParameter (3, pad::VoiceChoke), 2);
        p.engine.parameters().set (padParameter (6, pad::VoiceChoke), 2);
        p.note (3, 127, 0);
        p.note (6, 127, 9600);
        p.run (0.45);
        CHECK (p.engine.telemetry().activeVoices == 1);
    }
    {
        test::Player p; dry (p);
        p.engine.parameters().set (padParameter (1, pad::VoiceStrikes), 5);
        p.engine.parameters().set (padParameter (1, pad::VoiceStrikeTime), 40);
        p.note (1, 127, 0);
        p.run (0.2);
        CHECK (p.engine.telemetry().activeVoices == 5);
    }
    {
        test::Player p; dry (p);
        p.engine.parameters().set (padParameter (12, pad::VoiceReverseTime), 1.0);
        p.engine.parameters().set (padParameter (12, pad::VoiceReverseHit), 0);
        p.note (12, 127, 0);
        p.run (1.5);
        CHECK (p.peak (0.8, 1.0) > 4.0 * p.peak (0.0, 0.4));
        CHECK (p.peak (1.25, 1.5) < 1e-3);                        // stops dead
    }
    {
        test::Player p; dry (p);
        p.engine.parameters().set (padParameter (7, pad::VoiceInfinite), 1);
        p.note (7, 127, 0);
        p.run (20.0);
        CHECK (p.peak (19.0, 20.0) > 0.02);
        CHECK (p.peak (19.0, 20.0) < 1.2 * p.peak (0.0, 1.0));    // energy stays under control
        p.engine.allSoundOff();
        p.run (0.1);
        CHECK (p.engine.telemetry().activeVoices == 0);
    }
    {
        test::Player p; dry (p);
        p.note (3, 127, 0);
        p.run (0.3);
        p.engine.parameters().set (glob::Freeze, 1);
        p.run (10.0);
        CHECK (p.peak (9.0, 10.0) > 0.3 * p.peak (0.3, 1.0));
        p.engine.parameters().set (glob::Freeze, 0);
        p.run (12.0);
        CHECK (p.engine.telemetry().activeVoices == 0);
    }
}

TEST ("integration", "mono and multichannel buffers, empty blocks")
{
    TitanEngine e;
    e.prepare ({ 48000, 16, 1, false });
    std::vector<float> data[4];
    float* channels[4];
    for (int c = 0; c < 4; ++c) { data[c].assign (256, 1.0f); channels[c] = data[c].data(); }
    const TitanMidiEvent midi[] = { TitanMidiEvent::noteOn (0, 36, 127) };
    e.process (TitanAudioBuffer { channels, 0, 0 }, {});
    e.process (TitanAudioBuffer { channels, 1, 0 }, {});
    e.process (TitanAudioBuffer { channels, 4, 256 }, midi);
    for (const float x : data[2]) CHECK (x == 0.0f);
    e.process (TitanAudioBuffer { channels, 1, 256 }, {});
    float peak = 0;
    for (const float x : data[0]) peak = std::max (peak, std::abs (x));
    CHECK (peak > 0.01f);
}

TEST ("integration", "distortion colours the sound without raising its level")
{
    const auto hit = [] (double amount)
    {
        test::Player p;
        for (int e = 0; e < fx::Count; ++e) p.engine.parameters().set (glob::fxOn (e), 0);
        p.engine.parameters().set (padParameter (0, pad::VoiceDrive), amount);
        p.note (0, 110, 0);
        p.run (0.5);
        return p.peak();
    };
    const double clean = hit (0.0);
    for (const double amount : { 0.1, 0.3, 0.6, 1.0 })
        CHECK (hit (amount) < 1.15 * clean);
}

TEST ("integration", "a swell measured in beats ends on the beat at any tempo")
{
    for (const double bpm : { 80.0, 150.0 })
    {
        test::Player p;
        for (int e = 0; e < fx::Count; ++e) p.engine.parameters().set (glob::fxOn (e), 0);
        p.engine.parameters().set (glob::Tempo, bpm);
        auto s = std::make_unique<TitanSequencerState>();
        auto& step = s->patterns[0].lanes[12].steps[0];
        step.enabled = true;
        step.genericLocks[0] = { pad::VoiceReverseBeats, 3.0f };
        step.genericLocks[1] = { pad::VoiceReverseHit, 0.0f };
        p.engine.setSequencerState (*s);
        p.engine.play();
        const double end = 3.0 * 60.0 / bpm;
        p.run (end + 0.3);
        CHECK (p.peak (end - 0.1, end) > 0.03);
        CHECK (p.peak (end + 0.02, end + 0.3) < 0.07 * p.peak (end - 0.1, end));
    }
}

TEST ("integration", "GUI access: revision, pattern copy, lane positions and pad names")
{
    test::Player p;
    p.engine.loadPreset (makeFactoryPreset (1));                 // the lead drum moved to pad 1
    CHECK (p.engine.padName (0) == "Grand Taiko" && p.engine.padName (1) == "Deep Taiko");
    TitanPreset restored;
    CHECK (TitanPreset::fromJson (p.engine.capturePreset().toJson(), restored));
    CHECK (restored.padNames[0] == "Grand Taiko");

    p.engine.setSequencerState (*std::make_unique<TitanSequencerState>());
    const auto before = p.engine.sequencerRevision();
    CHECK (p.engine.sequencerRevision() == before);
    Step step;
    step.enabled = true;
    p.engine.setStep (2, 3, 4, step);
    CHECK (p.engine.sequencerRevision() != before);
    const auto copy = std::make_unique<Pattern>();
    p.engine.copyPattern (2, *copy);
    CHECK (copy->lanes[3].steps[4] == step);

    p.run (0.05);
    CHECK (p.engine.telemetry().laneSteps[0] == -1);
    LaneSettings lane;
    lane.length = 3;
    p.engine.setLaneSettings (0, 5, lane);
    p.engine.parameters().set (glob::Tempo, 120);
    p.engine.play();
    p.run (0.55);                                                 // inside the fifth 16th note
    CHECK (p.engine.telemetry().laneSteps[0] == 4);
    CHECK (p.engine.telemetry().laneSteps[5] == 1);

    const auto beforeRecording = p.engine.sequencerRevision();
    p.engine.parameters().set (glob::SeqRecord, 1);
    p.note (2, 100, p.position + 10);
    p.run (0.05);
    CHECK (p.engine.sequencerRevision() != beforeRecording);
}

TEST ("integration", "a loud sub bass stays clean through pad drive, saturation, tube, dynamics and limiter")
{
    test::Player p;
    const auto set = [&p] (int parameter, double v) { p.engine.parameters().set (padParameter (9, parameter), v); };
    set (pad::BodyLevel, 0); set (pad::ImpactLevel, 0); set (pad::NoiseLevel, 0); set (pad::SubLevel, 1);
    set (pad::SubWave, 0); set (pad::SubDive, 0); set (pad::SubPunch, 0); set (pad::SubDrop, 0); set (pad::SubHarmonics, 0);
    set (pad::SubDecay, 12); set (pad::SubFrequency, 42); set (pad::VoiceLevel, 1); set (pad::VoiceDrive, 0.8);
    set (pad::VoicePitch, 0); set (pad::VoiceHumanize, 0); set (pad::VoiceRandomHit, 0);
    for (const int e : { fx::TransientDesigner, fx::Saturation, fx::TubeDrive, fx::MultibandCompressor, fx::Limiter })
        p.engine.parameters().set (glob::fxOn (e), 1);
    p.engine.parameters().set (glob::fxOn (fx::Reverb), 0);
    p.engine.parameters().set (glob::SatDrive, 18);
    p.engine.parameters().set (glob::TubeDrive, 18);
    p.engine.parameters().set (glob::LimGain, 9);
    p.note (9, 127, 0);
    p.run (1.5);
    CHECK (p.peak (0.2, 1.0) > 0.5);                              // the limiter is really working
    double tone = 0.0, frequency = 42.0;
    for (double f = 40.0; f < 44.0; f += 0.05)
        if (const double level = test::toneLevel (p.left, f, 48000, 9600, 38400); level > tone) { tone = level; frequency = f; }
    for (int h = 2; h <= 7; ++h)
        CHECK (20.0 * std::log10 (test::toneLevel (p.left, h * frequency, 48000, 9600, 38400) / tone) < -40.0);
}
