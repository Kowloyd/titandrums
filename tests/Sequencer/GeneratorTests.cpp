#include "Sequencer/SequencerHarness.h"

using namespace titan;

namespace
{
std::string text (const Pattern& p, int lane, int length)
{
    std::string s;
    for (int i = 0; i < length; ++i) s += p.lanes[static_cast<std::size_t> (lane)].steps[static_cast<std::size_t> (i)].enabled ? 'x' : '.';
    return s;
}
int hitCount (const Pattern& p)
{
    int n = 0;
    for (const auto& lane : p.lanes) for (const auto& s : lane.steps) n += s.enabled;
    return n;
}
bool same (const Pattern& a, const Pattern& b)
{
    for (std::size_t l = 0; l < a.lanes.size(); ++l)
        if (! (a.lanes[l].steps == b.lanes[l].steps && a.lanes[l].settings == b.lanes[l].settings)) return false;
    return true;
}
} // namespace

TEST ("sequencer", "euclidean rhythms")
{
    Pattern p;
    generateEuclidean (p, 0, 3, 8, 0);
    CHECK (text (p, 0, 8) == "x..x..x.");
    generateEuclidean (p, 0, 4, 16, 0);
    CHECK (text (p, 0, 16) == "x...x...x...x...");
    generateEuclidean (p, 0, 3, 8, 1);
    CHECK (text (p, 0, 8) == ".x..x..x");
    for (int length = 1; length <= 64; ++length)
        for (int pulses = 0; pulses <= length; ++pulses)
        {
            int count = 0, last = -1, shortest = 99, longest = 0, first = -1;
            for (int i = 0; i < length; ++i)
                if (euclideanHit (i, pulses, length))
                {
                    ++count;
                    if (last >= 0) { shortest = std::min (shortest, i - last); longest = std::max (longest, i - last); }
                    else first = i;
                    last = i;
                }
            CHECK (count == pulses);
            if (count > 1) { const int wrap = first + length - last; shortest = std::min (shortest, wrap); longest = std::max (longest, wrap); CHECK (longest - shortest <= 1); }
        }
}

TEST ("sequencer", "polyrhythm divides the bar exactly")
{
    for (const auto& [a, b] : { std::pair { 3, 4 }, { 5, 7 }, { 2, 13 }, { 1, 11 } })
    {
        SequencerHarness h;
        generatePolyrhythm (h.pattern(), 0, a, 1, b, 4.0);
        h.beats (8.0);
        CHECK (h.lane (0).size() == static_cast<std::size_t> (2 * a));
        CHECK (h.lane (1).size() == static_cast<std::size_t> (2 * b));
        for (std::size_t i = 0; i < h.lane (1).size(); ++i)
            CHECK_NEAR (h.lane (1)[i].ppq, 4.0 * static_cast<double> (i) / b, 1e-9);
    }
}

TEST ("sequencer", "rolls: crescendo, decrescendo, final impact, all styles")
{
    for (int style = 0; style < static_cast<int> (RollStyle::Count); ++style)
    {
        Pattern p;
        auto r = RollSettings::forStyle (static_cast<RollStyle> (style));
        r.finalLane = 4;
        generateRoll (p, 1, r);
        const auto& steps = p.lanes[1].steps;
        double early = 0, late = 0; int nEarly = 0, nLate = 0;
        for (int i = 0; i < r.lengthSteps; ++i)
            if (const auto& s = steps[static_cast<std::size_t> (i)]; s.enabled)
                (i < r.lengthSteps / 2 ? (++nEarly, early) : (++nLate, late)) += s.velocity;
        CHECK (nEarly > 0 && nLate > 0);
        CHECK (late / nLate > early / nEarly);
        CHECK (p.lanes[4].steps[static_cast<std::size_t> (r.lengthSteps)].enabled);
    }
    Pattern p;
    RollSettings down;
    down.velocityStart = 1.0; down.velocityEnd = 0.2; down.humanize = 0; down.finalImpact = false;
    generateRoll (p, 0, down);
    for (std::size_t i = 1; i < 16; ++i) CHECK (p.lanes[0].steps[i].velocity < p.lanes[0].steps[i - 1].velocity);
    CHECK (! p.lanes[0].steps[16].enabled);
}

TEST ("sequencer", "all cinematic algorithms: valid, repeatable, reactive to their controls")
{
    for (int a = 0; a < static_cast<int> (CinematicAlgorithm::Count); ++a)
        for (const int length : { 1, 7, 16, 64 })
        {
            const auto algorithm = static_cast<CinematicAlgorithm> (a);
            GeneratorSettings g;
            Pattern p, q, r;
            p.settings.length = q.settings.length = r.settings.length = length;
            generateCinematic (p, algorithm, g);
            generateCinematic (q, algorithm, g);
            CHECK (hitCount (p) > 0);
            CHECK (same (p, q));
            g.seed = 99; g.density = 1.0; g.complexity = 1.0; g.intensity = 0.3;
            generateCinematic (r, algorithm, g);
            if (length == 64) CHECK (! same (p, r));
            for (const auto* x : { &p, &r })
                for (const auto& lane : x->lanes)
                    for (const auto& s : lane.steps)
                        CHECK (s.velocity >= 0.0f && s.velocity <= 1.0f && s.ratchets >= 1 && s.ratchets <= 8 && std::abs (s.microTiming) <= 0.5f);
        }
}

TEST ("sequencer", "random, variation, mutation and rotation")
{
    Pattern sparse, dense;
    GeneratorSettings g;
    g.density = 0.15;
    generateRandom (sparse, 0xFFFF, g);
    g.density = 1.0;
    generateRandom (dense, 0xFFFF, g);
    CHECK (hitCount (dense) > 3 * hitCount (sparse));

    Pattern varied = dense;
    variatePattern (varied, 0.8, 3);
    CHECK (! same (varied, dense));
    CHECK (text (varied, 2, 64) == text (dense, 2, 64));        // same rhythm, other dynamics
    Pattern mutated = dense;
    mutatePattern (mutated, 0.8, 3);
    CHECK (text (mutated, 2, 64) != text (dense, 2, 64));
    Pattern untouched = dense;
    mutatePattern (untouched, 0.0, 3);
    CHECK (same (untouched, dense));

    Pattern p;
    p.settings.length = 8;
    p.lanes[0].steps[7].enabled = true;
    rotateLane (p, 0, 1);
    CHECK (text (p, 0, 8) == "x.......");
    rotateLane (p, 0, -3);
    CHECK (text (p, 0, 8) == ".....x..");
}
