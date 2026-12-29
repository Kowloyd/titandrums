#pragma once

#include "Test.h"

#include "Sequencer/Sequencer.h"

#include <memory>

struct RecordedHit { long long sample; int lane; int pad; double velocity; double ppq; double gate; double pitch; };

/** Runs the sequencer and the timing engine without any audio. */
struct SequencerHarness
{
    std::unique_ptr<titan::TitanSequencerState> state = std::make_unique<titan::TitanSequencerState>();
    std::unique_ptr<titan::Sequencer> sequencer = std::make_unique<titan::Sequencer>();
    titan::TransportTracker tracker;
    titan::SequencerSettings settings;
    titan::TitanTransportState host;
    double tempo = 120.0, fs = 48000.0;
    long long now = 0;
    std::vector<RecordedHit> hits;

    SequencerHarness() { sequencer->setState (state.get()); sequencer->reset(); tracker.reset(); }

    titan::Pattern& pattern (int i = 0) { return state->patterns[static_cast<std::size_t> (i)]; }
    titan::Step& step (int lane, int index, int patternIndex = 0) { return pattern (patternIndex).lanes[static_cast<std::size_t> (lane)].steps[static_cast<std::size_t> (index)]; }
    void enable (int lane, std::initializer_list<int> steps, int patternIndex = 0) { for (const int s : steps) step (lane, s, patternIndex).enabled = true; }

    /** One audio block, split at loop points like the engine does. */
    void block (int size, bool useHost = false)
    {
        tracker.beginBlock (host, useHost, true, tempo, size, fs);
        settings.barLength = tracker.barLengthPpq();
        settings.barStart = tracker.barStartPpq();
        for (int done = 0; done < size;)
        {
            const int n = std::max (1, tracker.samplesUntilSplit (std::min (32, size - done)));
            const auto window = tracker.advance (n);
            const int count = sequencer->process (window, settings);
            for (int i = 0; i < count; ++i)
            {
                const auto& h = sequencer->hit (i);
                hits.push_back ({ now + done + h.sampleOffset, h.lane, h.pad, h.velocity, h.ppq, h.gatePpq, h.pitchOffset });
            }
            done += n;
        }
        now += size;
    }
    void beats (double quarterNotes, int size = 480)
    {
        const auto end = now + static_cast<long long> (std::llround (quarterNotes * 60.0 / tempo * fs));
        while (now < end) block (static_cast<int> (std::min<long long> (size, end - now)));
    }
    std::vector<RecordedHit> lane (int index) const
    {
        std::vector<RecordedHit> result;
        for (const auto& h : hits) if (h.lane == index) result.push_back (h);
        return result;
    }
};
