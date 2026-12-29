#include "Sequencer/SequencerHarness.h"

#include <set>

using namespace titan;
// 120 BPM at 48 kHz: one 16th note is exactly 6000 samples.

TEST ("sequencer", "64 steps play sample-accurately and wrap")
{
    SequencerHarness h;
    for (int i = 0; i < 64; ++i) h.step (0, i).enabled = true;
    h.beats (32.0, 173);
    CHECK (h.hits.size() == 128);
    for (std::size_t i = 0; i < h.hits.size(); ++i)
        CHECK (std::abs (h.hits[i].sample - static_cast<long long> (i) * 6000) <= 1);
}

TEST ("sequencer", "16 lanes are independent")
{
    SequencerHarness h;
    for (int l = 0; l < 16; ++l) { h.step (l, l).enabled = true; h.pattern().lanes[static_cast<std::size_t> (l)].settings.pad = 15 - l; }
    h.beats (4.0);
    CHECK (h.hits.size() == 16);
    for (const auto& hit : h.hits) { CHECK (hit.sample / 6000 == hit.lane); CHECK (hit.pad == 15 - hit.lane); }

    h.pattern().lanes[3].settings.mute = true;
    h.pattern().lanes[5].settings.solo = true;
    h.pattern().lanes[3].settings.solo = true;
    h.hits.clear();
    h.beats (16.0);
    for (const auto& hit : h.hits) CHECK (hit.lane == 5);
}

TEST ("sequencer", "timing does not depend on the block size")
{
    std::vector<RecordedHit> reference;
    for (const int size : { 1, 7, 64, 512, 4096 })
    {
        SequencerHarness h;
        GeneratorSettings g;
        g.seed = 5;
        generateCinematic (h.pattern(), CinematicAlgorithm::TrailerBuild, g);
        h.pattern().settings.swing = 0.4f;
        for (auto& lane : h.pattern().lanes) { lane.settings.humanize = 0.5f; lane.settings.ratchetRandom = 0.3f; }
        h.beats (16.0, size);
        if (reference.empty()) { reference = h.hits; CHECK (reference.size() > 25); continue; }
        CHECK (h.hits.size() == reference.size());
        for (std::size_t i = 0; i < std::min (reference.size(), h.hits.size()); ++i)
        {
            CHECK (std::abs (h.hits[i].sample - reference[i].sample) <= 1);
            CHECK (h.hits[i].lane == reference[i].lane && h.hits[i].velocity == reference[i].velocity);
        }
    }
}

TEST ("sequencer", "probability follows its value and is repeatable")
{
    const auto count = [] (float probability, std::uint32_t seed)
    {
        SequencerHarness h;
        h.pattern().settings.seed = seed;
        for (int i = 0; i < 64; ++i) { h.step (0, i).enabled = true; h.step (0, i).probability = probability; }
        h.beats (16.0 * 20);
        return h.hits.size();
    };
    CHECK (count (0.0f, 1) == 0);
    CHECK (count (1.0f, 1) == 1280);
    CHECK_NEAR (static_cast<double> (count (0.3f, 1)), 384.0, 60.0);
    CHECK (count (0.3f, 1) == count (0.3f, 1));
}

TEST ("sequencer", "ratchets divide the step, gate shortens")
{
    SequencerHarness h;
    h.enable (0, { 4 });
    h.step (0, 4).ratchets = 4;
    h.step (0, 4).gate = 0.5f;
    h.beats (4.0);
    CHECK (h.hits.size() == 4);
    for (std::size_t i = 0; i < h.hits.size(); ++i)
    {
        CHECK (std::abs (h.hits[i].sample - (24000 + 1500 * static_cast<long long> (i))) <= 1);
        CHECK_NEAR (h.hits[i].gate, 0.5 * 0.25 / 4, 1e-6);
    }
}

TEST ("sequencer", "swing, micro timing and groove move hits by the right amount")
{
    SequencerHarness h;
    h.enable (0, { 0, 1, 2, 3 });
    h.pattern().settings.swing = 0.5f;
    h.step (0, 2).microTiming = -0.25f;
    h.beats (4.0);
    const long long expected[] = { 0, 6000 + 1500, 12000 - 1500, 18000 + 1500 };
    CHECK (h.hits.size() == 4);
    for (std::size_t i = 0; i < 4; ++i) CHECK (std::abs (h.hits[i].sample - expected[i]) <= 1);

    SequencerHarness early;                      // an early first step sounds on the loop start instead of vanishing
    early.enable (0, { 0 });
    early.step (0, 0).microTiming = -0.4f;
    early.beats (1.0);
    CHECK (early.hits.size() == 1 && early.hits[0].sample == 0);

    SequencerHarness groove;
    groove.enable (0, { 0, 3 });
    applyGroove (groove.pattern(), GrooveTemplate::TaikoShuffle, 1.0f);
    groove.beats (4.0);
    CHECK (std::abs (groove.hits[1].sample - (18000 + 1800)) <= 1);
}

TEST ("sequencer", "directions, rotation, divisions, speed and polymeter")
{
    CHECK (laneStepIndex (5, 4, PlayDirection::Forward, 0, 0) == 1);
    CHECK (laneStepIndex (1, 4, PlayDirection::Reverse, 0, 0) == 2);
    const int pingPong[] = { 0, 1, 2, 3, 2, 1, 0, 1 };
    for (int i = 0; i < 8; ++i) CHECK (laneStepIndex (i, 4, PlayDirection::PingPong, 0, 0) == pingPong[i]);
    CHECK (laneStepIndex (0, 1, PlayDirection::PingPong, 0, 0) == 0);
    CHECK (laneStepIndex (0, 8, PlayDirection::Forward, 3, 0) == 5);
    std::set<int> visited;
    for (int i = 0; i < 400; ++i) visited.insert (laneStepIndex (i, 16, PlayDirection::Random, 0, 7));
    CHECK (visited.size() == 16);

    LaneSettings s;
    s.division = StepDivision::Eighth; s.feel = StepFeel::Triplet;
    CHECK_NEAR (s.stepLengthPpq(), 1.0 / 3.0, 1e-12);
    s.feel = StepFeel::Dotted; s.speed = 2.0;
    CHECK_NEAR (s.stepLengthPpq(), 0.375, 1e-12);
    s = {}; s.division = StepDivision::SixtyFourth;
    CHECK_NEAR (s.stepLengthPpq(), 0.0625, 1e-12);

    SequencerHarness h;                          // 3 steps against 16
    h.enable (0, { 0 }); h.enable (1, { 0 });
    h.pattern().settings.length = 16;
    h.pattern().lanes[1].settings.length = 3;
    h.beats (12.0);
    CHECK (h.lane (0).size() == 3);
    CHECK (h.lane (1).size() == 16);
    h.pattern().settings.resetLanesOnLoop = true;
    h.hits.clear();
    h.beats (4.0);
    CHECK (h.lane (1).size() == 6);              // steps 0 3 6 9 12 15
}

TEST ("sequencer", "pattern switching waits for the chosen boundary")
{
    const double expected[] = { 0.5, 1.0, 4.0, 16.0 };
    for (int quantize = 0; quantize < 4; ++quantize)
    {
        SequencerHarness h;
        for (int i = 0; i < 64; ++i) { h.step (0, i, 0).enabled = true; h.step (1, i, 1).enabled = true; }
        h.settings.switchQuantize = quantize;
        h.beats (0.5);
        h.sequencer->requestPattern (1);
        h.beats (20.0);
        CHECK_NEAR (h.lane (1).front().ppq, expected[quantize], 1e-6);
        CHECK (h.lane (0).back().ppq < expected[quantize]);
        CHECK (h.lane (0).size() == static_cast<std::size_t> (expected[quantize] * 4));
        CHECK (h.sequencer->currentPattern() == 1);
    }
}

TEST ("sequencer", "chain, song, scenes and song loop")
{
    SequencerHarness h;
    for (int p = 0; p < 3; ++p) { h.pattern (p).settings.length = 16; h.enable (p, { 0 }, p); }
    h.state->chain[0] = { 0, 2, 0 };
    h.state->chain[1] = { 1, 1, 0 };
    h.state->chainLength = 2;
    h.settings.mode = 1;
    h.beats (24.0);
    std::string order;
    for (const auto& hit : h.hits) order += static_cast<char> ('A' + hit.lane);
    CHECK (order == "AABAAB");

    SequencerHarness song;
    for (int p = 0; p < 3; ++p) { song.pattern (p).settings.length = 16; song.enable (p, { 0 }, p); }
    song.state->song[0] = { 0, 1, 0 };
    song.state->song[1] = { 1, 1, 1 };
    song.state->song[2] = { 2, 1, 2 };
    song.state->songLength = 3;
    song.state->scenes[1].velocityScale = 0.5f;
    song.state->scenes[1].pitchOffset = -5.0f;
    song.state->scenes[2].muteMask = 1u << 2;
    song.settings.mode = 2;
    song.beats (40.0);
    CHECK (song.hits.size() == 2);               // C is muted by its scene and the song ends
    CHECK_NEAR (song.hits[1].velocity, 0.4, 1e-6);
    CHECK (song.hits[1].pitch == -5.0);

    song.state->songLoop = true;
    song.state->songLoopStart = 0;
    song.state->songLoopEnd = 2;
    song.tracker.reset(); song.sequencer->reset(); song.hits.clear(); song.now = 0;
    song.beats (32.0);
    order.clear();
    for (const auto& hit : song.hits) order += static_cast<char> ('A' + hit.lane);
    CHECK (order == "ABABABAB");
}

TEST ("sequencer", "fill replaces the rest of the bar, then the pattern continues")
{
    SequencerHarness h;
    h.enable (15, { 0, 4, 8, 12, 16, 20, 24, 28 });
    h.beats (2.0);
    GeneratorSettings g;
    g.density = 1.0;
    h.sequencer->requestFill (g);
    h.beats (4.0);
    int fill = 0;
    for (const auto& hit : h.hits) if (hit.lane != 15) { ++fill; CHECK (hit.ppq >= 2.0 && hit.ppq < 4.0); }
    CHECK (fill >= 6);
    std::vector<double> times;
    for (const auto& hit : h.lane (15)) times.push_back (hit.ppq);
    CHECK ((times == std::vector<double> { 0.0, 1.0, 4.0, 5.0 }));
}

TEST ("sequencer", "recording writes the nearest step and does not double the note")
{
    SequencerHarness h;
    h.beats (0.95);
    auto r = h.sequencer->record (6, 0.7, h.tracker.currentPosition(), true, h.settings);
    CHECK (r.pattern == 0 && r.lane == 6 && r.step == 4);
    h.beats (1.0);
    CHECK (h.hits.empty());
    h.beats (16.0);
    CHECK (h.hits.size() == 1 && std::abs (h.hits[0].ppq - 17.0) < 1e-6);
    r = h.sequencer->record (6, 0.7, 20.05, false, h.settings);
    CHECK_NEAR (r.data.microTiming, 0.2, 1e-4);
}
