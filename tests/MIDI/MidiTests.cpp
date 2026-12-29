#include "Test.h"

using namespace titan;

namespace
{
int voicesAfter (test::Player& p, double seconds = 0.02) { p.run (seconds); return p.engine.telemetry().activeVoices; }
} // namespace

TEST ("midi", "default drum map C1..D#2, remapping and channel filter")
{
    for (int i = 0; i < kNumPads; ++i)
    {
        test::Player p;
        p.note (i, 110, 0);
        CHECK (voicesAfter (p) == 1);
    }
    test::Player p;
    p.engine.parameters().set (padParameter (4, pad::VoiceNote), 90);
    p.note (4, 110, 0);                                          // old note: silent now
    CHECK (voicesAfter (p) == 0);
    p.add (TitanMidiEvent::noteOn (0, 90, 110), p.position);
    CHECK (voicesAfter (p) == 1);

    test::Player c;
    c.engine.parameters().set (glob::MidiChannel, 10);
    c.add (TitanMidiEvent::noteOn (0, 36, 110, 0), 0);
    CHECK (voicesAfter (c) == 0);
    c.add (TitanMidiEvent::noteOn (0, 36, 110, 9), c.position);
    CHECK (voicesAfter (c) == 1);
}

TEST ("midi", "note off keeps the natural decay unless the pad asks for release")
{
    const auto tail = [] (bool sendOff, bool release)
    {
        test::Player p;
        p.engine.parameters().set (glob::fxOn (fx::Reverb), 0);
        p.engine.parameters().set (padParameter (3, pad::VoiceNoteOff), release);
        p.note (3, 120, 0);
        if (sendOff) p.add (TitanMidiEvent::noteOff (0, 39), 2400);
        p.run (0.6);
        return p.peak (0.4, 0.6);
    };
    const double natural = tail (false, false);
    CHECK (natural > 0.02);
    CHECK_NEAR (tail (true, false), natural, 1e-9);
    CHECK (tail (true, true) < 0.05 * natural);
}

TEST ("midi", "control change: mapping, learning and removal")
{
    test::Player p;
    p.engine.mapController (20, glob::MorphX);
    p.add (TitanMidiEvent::controlChange (0, 20, 127), 0);
    p.run (0.01);
    CHECK (p.engine.parameters().get (glob::MorphX) == 1.0);

    p.engine.learnController (glob::MorphY);
    p.add (TitanMidiEvent::controlChange (0, 33, 0), p.position);
    p.run (0.01);
    CHECK (p.engine.mappedParameter (33) == glob::MorphY);
    p.engine.mapController (33, -1);
    CHECK (p.engine.mappedParameter (33) == -1);
}

TEST ("midi", "performance notes: start, stop, pattern select, fill and roll")
{
    test::Player p;
    auto state = std::make_unique<TitanSequencerState>();
    state->patterns[5].lanes[0].steps[0].enabled = true;
    p.engine.setSequencerState (*state);
    p.add (TitanMidiEvent::noteOn (0, 5, 100), 0);
    p.add (TitanMidiEvent::noteOn (0, 18, 100), 480);
    p.run (0.1);
    CHECK (p.engine.telemetry().isPlaying);
    CHECK (p.engine.telemetry().currentPattern == 5);
    p.add (TitanMidiEvent::noteOn (0, 19, 100), p.position);
    p.run (0.1);
    CHECK (! p.engine.telemetry().isPlaying);
    p.add ({ 0, 0xFA, 0, 0 }, p.position);
    p.run (0.05);
    CHECK (p.engine.telemetry().isPlaying);
    p.add ({ 0, 0xFC, 0, 0 }, p.position);
    p.run (0.05);
    CHECK (! p.engine.telemetry().isPlaying);

    test::Player roll;                                            // the held roll gets louder, then the final hit lands
    roll.engine.parameters().set (glob::fxOn (fx::Reverb), 0);
    roll.engine.parameters().set (glob::fxOn (fx::Limiter), 0);
    roll.engine.parameters().set (glob::Tempo, 120);
    roll.note (1, 40, 0);
    roll.add (TitanMidiEvent::noteOn (0, 17, 100), 48000);
    roll.add (TitanMidiEvent::noteOff (0, 17), 144000);
    roll.run (5.0);
    CHECK (roll.peak (1.0, 1.4) > 0.001);
    CHECK (roll.peak (2.6, 3.0) > 3.0 * roll.peak (1.0, 1.4));
    CHECK (roll.peak (3.0, 3.1) > 0.1);
    CHECK (roll.peak (4.7, 5.0) < 0.1 * roll.peak (3.0, 3.1));
}

TEST ("midi", "recording into the sequencer")
{
    test::Player p;
    p.engine.setSequencerState (*std::make_unique<TitanSequencerState>());
    p.engine.parameters().set (glob::Tempo, 120);
    p.engine.parameters().set (glob::SeqRecord, 1);
    p.engine.play();
    p.note (2, 100, 24100);                                       // beat 2, slightly late
    p.run (1.0);
    const auto state = p.engine.sequencerState();
    CHECK (state->patterns[0].lanes[2].steps[4].enabled);
    CHECK_NEAR (state->patterns[0].lanes[2].steps[4].velocity, 100.0 / 127.0, 1e-6);
    p.run (8.2);
    CHECK (p.engine.telemetry().activeVoices >= 1);               // it plays back one pattern later
}

TEST ("midi", "malformed messages are ignored")
{
    test::Player p;
    for (int status = 0; status < 256; ++status)
        p.add ({ 0, static_cast<std::uint8_t> (status), 255, 255 }, status);
    p.run (0.5);
    CHECK (p.engine.telemetry().recoveredFaults == 0);
}
