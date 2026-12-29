// Turns host or internal transport into one continuous musical timeline.
//
// The sequencer needs windows [from, to) that touch each other exactly, otherwise events are lost
// or doubled. Host positions carry rounding noise and drift during tempo ramps, so small differences
// are absorbed by stretching the next block; large ones are reported as a jump.
#pragma once

#include "titan/Types.h"

#include <algorithm>
#include <cmath>

namespace titan
{
struct TimeWindow
{
    double from = 0.0, to = 0.0;    // quarter notes
    bool   jumped = false;          // first window after start, relocation or loop
    int    samples = 0;
};

class TransportTracker
{
public:
    void reset() { playing = false; pendingJump = true; position = 0.0; }

    void beginBlock (const TitanTransportState& host, bool useHost, bool internalPlaying, double internalTempo, int numSamples, double sampleRate)
    {
        const bool hostTempo = host.hasTempo && std::isfinite (host.tempoBpm) && host.tempoBpm > 1.0;
        tempo = std::clamp (useHost && hostTempo ? host.tempoBpm : internalTempo, 1.0, 999.0);
        const bool wantsToPlay = useHost ? host.isPlaying : internalPlaying;

        const int num = std::clamp (host.timeSigNumerator, 1, 64), den = std::clamp (host.timeSigDenominator, 1, 64);
        barLength = useHost ? num * 4.0 / den : 4.0;
        barStart = useHost && host.hasBarStart && std::isfinite (host.ppqBarStart) ? host.ppqBarStart : 0.0;

        const double nominal = tempo / 60.0 / sampleRate;
        rate = nominal;
        looping = false;

        const bool hasPosition = useHost && host.hasPosition && std::isfinite (host.ppqPosition) && std::abs (host.ppqPosition) < 1.0e7;
        if (wantsToPlay && ! playing)
        {
            position = hasPosition ? host.ppqPosition : 0.0;
            pendingJump = true;
        }
        else if (wantsToPlay && hasPosition)
        {
            const double error = host.ppqPosition - position;
            if (std::abs (error) > maxDrift)
            {
                position = host.ppqPosition;
                pendingJump = true;
            }
            else if (numSamples > 0)
                rate = nominal * std::clamp (1.0 + error / (numSamples * nominal), 0.5, 1.5);
        }
        playing = wantsToPlay;

        if (useHost && host.isLooping && std::isfinite (host.loopStartPpq) && std::isfinite (host.loopEndPpq)
            && host.loopEndPpq > host.loopStartPpq + 1.0e-3 && position < host.loopEndPpq + 1.0e-9)
        {
            looping = true;
            loopStart = host.loopStartPpq;
            loopEnd = host.loopEndPpq;
        }
    }

    /** Samples that can be processed before the loop point splits the timeline (at least 1). */
    int samplesUntilSplit (int wanted) const
    {
        if (! playing || ! looping)
            return wanted;
        const double remaining = (loopEnd - position) / rate;
        return remaining >= wanted ? wanted : std::max (1, static_cast<int> (std::ceil (remaining - 1.0e-6)));
    }

    TimeWindow advance (int numSamples)
    {
        TimeWindow window;
        window.samples = numSamples;
        if (playing && looping && position >= loopEnd - 1.0e-9)
        {
            // Keep the fraction of a sample by which the loop end was passed, but start the window
            // at the loop start itself so that an event sitting exactly there is not lost.
            const double excess = std::fmod (std::max (0.0, position - loopEnd), loopEnd - loopStart);
            window.from = loopStart;
            position = loopStart + excess;
            pendingJump = true;
        }
        else
            window.from = position;
        window.to = window.from;
        if (playing)
        {
            position += numSamples * rate;
            window.to = looping ? std::min (position, loopEnd) : position;
            window.jumped = pendingJump;
            pendingJump = false;
        }
        return window;
    }

    bool   isPlaying() const { return playing; }
    double currentPosition() const { return position; }
    double bpm() const { return tempo; }
    double barLengthPpq() const { return barLength; }
    double barStartPpq() const { return barStart; }

private:
    static constexpr double maxDrift = 0.02; // quarter notes: 10 ms at 120 BPM
    double position = 0.0, rate = 0.0, tempo = 120.0;
    double barLength = 4.0, barStart = 0.0;
    double loopStart = 0.0, loopEnd = 0.0;
    bool playing = false, looping = false, pendingJump = true;
};
} // namespace titan
