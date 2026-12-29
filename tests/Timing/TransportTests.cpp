#include "Sequencer/SequencerHarness.h"
#include "Utilities/Math.h"

#include <limits>

using namespace titan;

namespace
{
/** A simulated DAW: position advances with the tempo, optionally loops, optionally splits blocks at the loop end. */
struct Host
{
    double ppq = 0.0, bpm = 120.0, loopStart = 0.0, loopEnd = 0.0;
    void apply (SequencerHarness& h)
    {
        h.host.isValid = h.host.isPlaying = h.host.hasTempo = h.host.hasPosition = true;
        h.host.tempoBpm = bpm;
        h.host.ppqPosition = ppq;
        h.host.isLooping = loopEnd > loopStart;
        h.host.loopStartPpq = loopStart;
        h.host.loopEndPpq = loopEnd;
    }
    void block (SequencerHarness& h, int size)
    {
        apply (h);
        h.block (size, true);
        ppq += size * bpm / 60.0 / h.fs;
        if (loopEnd > loopStart && ppq >= loopEnd) ppq = loopStart + (ppq - loopEnd);
    }
};
} // namespace

TEST ("timing", "follows the host position and tempo changes without losing or doubling hits")
{
    SequencerHarness h;
    for (int i = 0; i < 64; ++i) h.step (0, i).enabled = true;
    Host host;
    while (host.ppq < 64.0)
    {
        host.bpm = 90.0 + 60.0 * std::sin (host.ppq * 0.3);     // continuous ramp, changes every block
        host.block (h, 441);
    }
    CHECK (std::abs (static_cast<int> (h.hits.size()) - 256) <= 1);
    for (std::size_t i = 0; i < h.hits.size(); ++i) CHECK_NEAR (h.hits[i].ppq, 0.25 * static_cast<double> (i), 1e-9);
}

TEST ("timing", "rounding noise in host positions is harmless")
{
    SequencerHarness h;
    for (int i = 0; i < 64; ++i) h.step (0, i).enabled = true;
    Host host;
    Random random (8);
    while (host.ppq < 32.0)
    {
        const double exact = host.ppq;
        host.ppq += 1e-4 * random.bipolar();
        host.apply (h);
        host.ppq = exact;
        h.block (256, true);
        host.ppq += 256 * host.bpm / 60.0 / h.fs;
    }
    CHECK (std::abs (static_cast<int> (h.hits.size()) - 128) <= 1);
}

TEST ("timing", "loop boundaries inside a block are sample-accurate")
{
    for (const int size : { 64, 333, 1024, 4096 })
    {
        SequencerHarness h;
        h.enable (0, { 0, 4, 8, 12 });
        h.enable (1, { 15 });
        Host host;
        host.loopEnd = 4.0;                                     // one bar = 96000 samples
        while (h.now < 96000 * 5) host.block (h, size);
        const auto beats = h.lane (0);
        CHECK (beats.size() >= 20);
        for (std::size_t i = 0; i < std::min<std::size_t> (20, beats.size()); ++i)
            CHECK (std::abs (beats[i].sample - static_cast<long long> (i) * 24000) <= 2);
        const auto last = h.lane (1);
        CHECK (last.size() >= 5);
        CHECK (std::abs (last[0].sample - 90000) <= 2);
    }
}

TEST ("timing", "start, stop and relocation")
{
    SequencerHarness h;
    h.enable (0, { 0, 8 });
    Host host;
    host.ppq = 1.9;
    for (int i = 0; i < 40; ++i) host.block (h, 480);           // reaches 2.7: hits step 8 at 2.0
    CHECK (h.hits.size() == 1 && std::abs (h.hits[0].sample - 2400) <= 1);

    host.apply (h);
    h.host.isPlaying = false;
    for (int i = 0; i < 100; ++i) h.block (480, true);
    CHECK (h.hits.size() == 1);

    host.ppq = 16.0003;                                         // hosts often report a tiny overshoot after a jump
    host.block (h, 480);
    CHECK (h.hits.size() == 2 && h.hits[1].sample == h.now - 480);

    host.ppq = -2.0;                                            // pre-roll: nothing before zero
    h.hits.clear();
    for (int i = 0; i < 110; ++i) host.block (h, 480);
    CHECK (h.hits.size() == 1);
    CHECK_NEAR (h.hits[0].ppq, 0.0, 1e-9);
}

TEST ("timing", "time signature changes move the bar line")
{
    SequencerHarness h;
    for (int i = 0; i < 64; ++i) { h.step (0, i, 0).enabled = true; h.step (1, i, 1).enabled = true; }
    Host host;
    h.host.timeSigNumerator = 7;
    h.host.timeSigDenominator = 8;
    for (int i = 0; i < 20; ++i) host.block (h, 480);
    h.sequencer->requestPattern (1);
    while (host.ppq < 8.0) host.block (h, 480);
    CHECK_NEAR (h.lane (1).front().ppq, 3.5, 1e-6);
}

TEST ("timing", "missing or broken host information falls back gracefully")
{
    SequencerHarness h;
    for (int i = 0; i < 64; ++i) h.step (0, i).enabled = true;
    h.host.isValid = h.host.isPlaying = true;                   // no tempo, no position
    for (int i = 0; i < 100; ++i) h.block (480, true);
    CHECK (h.hits.size() == 8);

    h.host.hasTempo = h.host.hasPosition = h.host.isLooping = h.host.hasBarStart = true;
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    for (const double bad : { nan, inf, -inf, 0.0, -5.0, 1e300 })
    {
        h.host.tempoBpm = h.host.ppqPosition = h.host.ppqBarStart = h.host.loopStartPpq = bad;
        h.host.loopEndPpq = -bad;
        h.host.timeSigNumerator = h.host.timeSigDenominator = 0;
        for (int i = 0; i < 20; ++i) h.block (480, true);
    }
    CHECK (h.hits.size() < 200);
}
