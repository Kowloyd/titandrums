#include "titan/Engine.h"

#include "Effects/FxRack.h"
#include "Sequencer/Sequencer.h"
#include "Synthesis/MembraneModes.h"
#include "Timing/TransportTracker.h"
#include "Utilities/Realtime.h"
#include "Voice/VoiceManager.h"

#include <chrono>
#include <mutex>

namespace titan
{
namespace
{
struct Command
{
    enum class Type { SetState, SetPattern, SetStep, SetLane, SetPatternSettings, SelectPattern, Restart,
                      Play, Stop, TriggerPad, Fill, Roll, SoundOff, FadeVoices };
    Type type = Type::Stop;
    int  a = 0, b = 0, c = 0;
    float value = 0.0f;
    Step step {};
    LaneSettings lane {};
    PatternSettings pattern {};
    TitanSequencerState* newState = nullptr;    // ownership travels with the command
    Pattern* newPattern = nullptr;
};

/** Objects the audio thread is done with. The control thread deletes them. */
struct Retired
{
    TitanSequencerState* state = nullptr;
    Pattern* pattern = nullptr;
};

struct PendingHit { long long time = 0; VoiceTrigger trigger {}; };

double softCeiling (double x)
{
    // Transparent below 0.95, can never pass 1.0: the last line of defence behind the limiter.
    const double magnitude = std::abs (x);
    if (magnitude <= 0.95)
        return x;
    return std::copysign (0.95 + 0.05 * std::tanh ((magnitude - 0.95) / 0.05), x);
}
} // namespace

struct TitanEngine::Impl
{
    static constexpr std::size_t QueueSize = 1024;
    static constexpr int MaxPending = 512;

    // ------------------------------------------------------------ shared, lock-free
    TitanParameterState parameterState;
    SpscQueue<Command, QueueSize> commands;         // control -> audio
    SpscQueue<Retired, QueueSize> retired;          // audio -> control
    SpscQueue<RecordedStep, 256> recorded;          // audio -> control
    std::array<std::atomic<int>, 128> controllerMap;
    std::atomic<int> learnTarget { -1 };
    struct
    {
        std::atomic<float> peakLeft { 0 }, peakRight { 0 }, load { 0 };
        std::atomic<int> voices { 0 }, pattern { 0 }, step { 0 };
        std::array<std::atomic<int>, kNumLanes> laneSteps {};
        std::atomic<bool> playing { false };
        std::atomic<double> ppq { 0 }, bpm { 0 };
        std::atomic<std::uint32_t> faults { 0 }, dropped { 0 };
    } meters;

    // ------------------------------------------------------------ control side, guarded by controlMutex
    mutable std::mutex controlMutex;                // never touched by the audio thread
    std::unique_ptr<TitanSequencerState> controlSequence = std::make_unique<TitanSequencerState>();
    std::array<std::string, kNumPads> padNames;
    std::uint32_t revision = 0, presetRevision = 0;
    bool needsFullSync = false;

    // ------------------------------------------------------------ audio side
    TitanConfig config;
    bool prepared = false;
    std::unique_ptr<TitanSequencerState> audioSequence = std::make_unique<TitanSequencerState>();
    std::vector<double> scratch, live, work;        // latest values, values for the running block
    std::vector<char> isSmoothed;                   // globals that glide
    std::uint64_t seenVersion = 0;
    PerformanceState performance;
    VoiceManager voices;
    FxRack effects;
    Sequencer sequencer;
    TransportTracker transportTracker;
    VoiceBus bus;
    std::array<PendingHit, MaxPending> pending {};
    int numPending = 0;
    long long sampleTime = 0;
    std::uint64_t hitCounter = 0;
    int  gridPosition = 0;
    bool internalPlaying = false;
    int  lastPad = 0;
    int  panicRemaining = 0, panicLength = 1;
    double masterGain = 1.0, masterStep = 0.0, smoothing = 1.0;
    double dcState[4] {}, dcCoefficient = 0.001;
    std::vector<double> directDelay[2];             // keeps the direct bus aligned with the limiter
    std::size_t directPosition = 0;

    struct { int pad = -1; double nextHit = 0, start = 0; std::uint64_t count = 0; } roll;
    struct { double load = 0, cooldown = 0; int pressure = 0; } guard;

    Impl()
    {
        for (auto& c : controllerMap)
            c.store (-1, std::memory_order_relaxed);
        ParameterRegistry::get();
    }
    ~Impl()
    {
        Command c;
        while (commands.pop (c)) { delete c.newState; delete c.newPattern; }
        collectGarbage();
    }

    // ============================================================ control thread

    void collectGarbage()
    {
        Retired r;
        while (retired.pop (r)) { delete r.state; delete r.pattern; }
        RecordedStep s;
        while (recorded.pop (s))
        {
            ++revision;
            controlSequence->patterns[static_cast<std::size_t> (s.pattern)].lanes[static_cast<std::size_t> (s.lane)].steps[static_cast<std::size_t> (s.step)] = s.data;
        }
    }

    void send (Command c)
    {
        if (c.type <= Command::Type::SetPatternSettings)
            ++revision;
        collectGarbage();
        if (needsFullSync)
        {
            Command full;
            full.type = Command::Type::SetState;
            full.newState = new TitanSequencerState (*controlSequence);
            if (commands.push (full))
                needsFullSync = false;
            else
                delete full.newState;
        }
        if (! commands.push (c))
        {
            // Audio is not running and the queue is full. The control copy is already up to date, so the
            // complete state is sent again as soon as there is room.
            delete c.newState;
            delete c.newPattern;
            needsFullSync = true;
            meters.dropped.fetch_add (1, std::memory_order_relaxed);
        }
    }

    // ============================================================ audio thread

    void drainCommands()
    {
        Command c;
        while (commands.pop (c))
        {
            const auto patternIndex = static_cast<std::size_t> (std::clamp (c.a, 0, kNumPatterns - 1));
            const auto laneIndex = static_cast<std::size_t> (std::clamp (c.b, 0, kNumLanes - 1));
            const auto stepIndex = static_cast<std::size_t> (std::clamp (c.c, 0, kMaxSteps - 1));
            switch (c.type)
            {
                case Command::Type::SetState:
                    retired.push ({ audioSequence.release(), nullptr });
                    audioSequence.reset (c.newState);
                    sequencer.setState (c.newState);
                    break;
                case Command::Type::SetPattern:
                    audioSequence->patterns[patternIndex] = *c.newPattern;
                    retired.push ({ nullptr, c.newPattern });
                    break;
                case Command::Type::SetStep:            audioSequence->patterns[patternIndex].lanes[laneIndex].steps[stepIndex] = c.step; break;
                case Command::Type::SetLane:            audioSequence->patterns[patternIndex].lanes[laneIndex].settings = c.lane; break;
                case Command::Type::SetPatternSettings: audioSequence->patterns[patternIndex].settings = c.pattern; break;
                case Command::Type::SelectPattern:      selectPattern (c.a); break;
                case Command::Type::Restart:            sequencer.requestRestart(); break;
                case Command::Type::Play:               internalPlaying = true; break;
                case Command::Type::Stop:               internalPlaying = false; break;
                case Command::Type::TriggerPad:         playPad (c.a, c.value, sampleTime); break;
                case Command::Type::Fill:               requestFill(); break;
                case Command::Type::Roll:               setRoll (c.a, c.b != 0); break;
                case Command::Type::SoundOff:           soundOff(); break;
                case Command::Type::FadeVoices:         voices.fadeAll(); numPending = 0; break;
            }
        }
    }

    void selectPattern (int index)
    {
        if (transportTracker.isPlaying())
            sequencer.requestPattern (index);
        else
            audioSequence->selectedPattern = std::clamp (index, 0, kNumPatterns - 1);
    }

    void requestFill()
    {
        GeneratorSettings s;
        s.intensity = work[glob::FillIntensity];
        s.density = work[glob::FillDensity];
        s.seed = config.randomSeed;
        sequencer.requestFill (s);
    }

    void setRoll (int padIndex, bool active)
    {
        if (active)
        {
            roll.pad = std::clamp (padIndex, 0, kNumPads - 1);
            roll.start = roll.nextHit = static_cast<double> (sampleTime);
            ++roll.count;
        }
        else if (roll.pad >= 0)
        {
            if (work[glob::RollFinal] > 0.5)
                playPad (roll.pad, 1.0, sampleTime);
            roll.pad = -1;
        }
    }

    void soundOff()
    {
        // The whole output fades for 5 ms, then everything is cleared (see finishSegment).
        if (panicRemaining == 0)
            panicRemaining = panicLength = std::max (1, static_cast<int> (0.005 * config.sampleRate));
        numPending = 0;
        roll.pad = -1;
    }

    /** A step can lock any pad parameter, including the ones that shape the event itself. */
    static double lockedValue (const VoiceTrigger& t, const double* padValues, int parameter)
    {
        if (t.hasLocks)
            for (const auto& lock : t.locks.genericLocks)
                if (lock.padParameter == parameter)
                    return padRange (parameter).clamp (lock.value);
        return padValues[parameter];
    }

    void addPending (const VoiceTrigger& t, long long time)
    {
        if (numPending < MaxPending)
            pending[static_cast<std::size_t> (numPending++)] = { time, t };
    }

    /** Schedules a hit and the extra impacts of the multi-strike function. */
    void schedule (const VoiceTrigger& t, long long time)
    {
        const double* p = performance.pad (t.pad);
        const int strikes = static_cast<int> (std::lround (lockedValue (t, p, pad::VoiceStrikes)));
        const double spacing = lockedValue (t, p, pad::VoiceStrikeTime) * 0.001 * config.sampleRate;
        const double ramp = lockedValue (t, p, pad::VoiceStrikeRamp);
        addPending (t, time);
        for (int i = 1; i < strikes; ++i)
        {
            VoiceTrigger extra = t;
            extra.velocity = std::clamp (t.velocity * (1.0 + ramp * i / (strikes - 1.0)), 0.03, 1.0);
            const double jitter = 0.12 * p[pad::VoiceHumanize] * (2.0 * hash01 (config.randomSeed, hitCounter, static_cast<std::uint64_t> (i)) - 1.0);
            addPending (extra, time + static_cast<long long> (spacing * (i + jitter)));
        }
    }

    void playPad (int padIndex, double velocity, long long time)
    {
        if (padIndex < 0 || padIndex >= kNumPads)
            return;
        VoiceTrigger t;
        t.pad = padIndex;
        t.velocity = std::clamp (velocity, 0.0, 1.0);
        schedule (t, time);
        lastPad = padIndex;
    }

    void setLiveParameter (int index, double value)
    {
        if (index < 0 || index >= kNumParameters)
            return;
        parameterState.set (index, value);
        const auto i = static_cast<std::size_t> (index);
        live[i] = parameterState.get (index);
        if (index >= glob::Count || ! isSmoothed[i])
            work[i] = live[i];
    }

    void handleMidi (const TitanMidiEvent& e)
    {
        if (e.status == 0xFA) { internalPlaying = true; sequencer.requestRestart(); return; }
        if (e.status == 0xFB) { internalPlaying = true; return; }
        if (e.status == 0xFC) { internalPlaying = false; return; }
        if (e.status < 0x80 || e.status >= 0xF0)
            return;
        const int wantedChannel = static_cast<int> (work[glob::MidiChannel]);
        if (wantedChannel != 0 && (e.status & 15) != wantedChannel - 1)
            return;

        const int d1 = e.data1 & 127, d2 = e.data2 & 127;
        switch (e.status & 0xF0)
        {
            case 0x90: if (d2 > 0) noteOn (d1, d2 / 127.0); else noteOff (d1); break;
            case 0x80: noteOff (d1); break;
            case 0xA0: performance.keyPressure[static_cast<std::size_t> (d1)] = d2 / 127.0; break;
            case 0xD0: performance.aftertouch = d1 / 127.0; break;
            case 0xE0: performance.pitchBend = ((d2 << 7 | d1) - 8192) / 8192.0 * work[glob::BendRange]; break;
            case 0xB0: controller (d1, d2); break;
            default: break;
        }
    }

    void controller (int cc, int value)
    {
        performance.controllers[static_cast<std::size_t> (cc)] = value / 127.0;
        if (cc == 1) performance.modWheel = value / 127.0;
        if (cc == 120) { soundOff(); return; }
        if (cc == 123)
        {
            for (int p = 0; p < kNumPads; ++p)
                if (performance.pad (p)[pad::VoiceNoteOff] > 0.5) voices.releasePad (p);
            return;
        }
        auto& slot = controllerMap[static_cast<std::size_t> (cc)];
        if (const int target = learnTarget.exchange (-1, std::memory_order_acq_rel); target >= 0)
            slot.store (target, std::memory_order_relaxed);
        if (const int target = slot.load (std::memory_order_relaxed); target >= 0)
            setLiveParameter (target, ParameterRegistry::get()[target].fromNormalised (value / 127.0));
    }

    /** 0..15 pattern, 16 fill, 17 roll, 18 start, 19 stop; -1 for ordinary notes. */
    int performanceFunction (int note) const
    {
        const int offset = note - static_cast<int> (work[glob::MidiPerformBase]);
        return work[glob::MidiPerform] > 0.5 && offset >= 0 && offset < 20 ? offset : -1;
    }

    void noteOn (int note, double velocity)
    {
        if (const int function = performanceFunction (note); function >= 0)
        {
            if (function < kNumPatterns)  selectPattern (function);
            else if (function == 16)      requestFill();
            else if (function == 17)      setRoll (lastPad, true);
            else                          internalPlaying = function == 18;
            return;
        }
        for (int p = 0; p < kNumPads; ++p)
        {
            if (static_cast<int> (performance.pad (p)[pad::VoiceNote]) != note)
                continue;
            playPad (p, velocity, sampleTime);
            if (work[glob::SeqRecord] > 0.5 && work[glob::SeqEnable] > 0.5 && transportTracker.isPlaying())
            {
                const auto step = sequencer.record (p, velocity, transportTracker.currentPosition(), work[glob::SeqRecordQuant] > 0.5, sequencerSettings());
                if (step.pattern >= 0)
                    recorded.push (step);
            }
        }
    }

    void noteOff (int note)
    {
        if (const int function = performanceFunction (note); function >= 0)
        {
            if (function == 17) setRoll (0, false);
            return;
        }
        for (int p = 0; p < kNumPads; ++p)
        {
            const double* values = performance.pad (p);
            if (static_cast<int> (values[pad::VoiceNote]) == note && values[pad::VoiceNoteOff] > 0.5)
                voices.releasePad (p);
        }
    }

    SequencerSettings sequencerSettings() const
    {
        SequencerSettings s;
        s.mode = static_cast<int> (work[glob::SeqMode]);
        s.switchQuantize = static_cast<int> (work[glob::SeqSwitchQuant]);
        s.swing = work[glob::SeqSwing];
        s.density = work[glob::SeqDensity];
        s.barLength = transportTracker.barLengthPpq();
        s.barStart = transportTracker.barStartPpq();
        return s;
    }

    /** Runs every 32 samples on a fixed grid, whatever the host block size is. */
    void controlTick()
    {
        const double seconds = kControlInterval / config.sampleRate;
        for (int i = 0; i < glob::Count; ++i)
        {
            const auto n = static_cast<std::size_t> (i);
            work[n] = isSmoothed[n] ? work[n] + smoothing * (live[n] - work[n]) : live[n];
        }
        std::copy (live.begin() + glob::Count, live.end(), work.begin() + glob::Count);

        performance.bpm = transportTracker.bpm();
        for (int i = 0; i < lfo::NumLfos; ++i)
        {
            const double* p = work.data() + glob::lfoParam (i, 0);
            auto& cycles = performance.lfoCycles[static_cast<std::size_t> (i)];
            if (p[lfo::Sync] > 0.5 && transportTracker.isPlaying())
                cycles = transportTracker.currentPosition() / lfoPeriodInBeats (static_cast<int> (p[lfo::Division]));
            else
                cycles += LfoVoice::cyclesPerSecond (p, performance.bpm) * seconds;
        }
        for (int i = 0; i < kNumPads; ++i)
        {
            auto& phase = performance.subPhase[static_cast<std::size_t> (i)];
            phase = wrapPhase (phase + performance.pad (i)[pad::SubFrequency] * seconds);
        }
        constexpr int modeLimits[] = { 32, 20, 12, 8 };
        performance.modeLimit = modeLimits[guard.pressure];

        effects.update (work.data());
        masterStep = (dbToGain (work[glob::MasterGain]) - masterGain) / kControlInterval;
    }

    int polyphony() const
    {
        constexpr double share[] = { 1.0, 0.75, 0.5, 0.35 };
        const int wanted = std::min (static_cast<int> (work[glob::Polyphony]), config.maxVoices);
        return std::max (1, static_cast<int> (wanted * share[guard.pressure]));
    }

    void runSequencer (int numSamples)
    {
        const auto window = transportTracker.advance (numSamples);
        if (! transportTracker.isPlaying() || work[glob::SeqEnable] < 0.5)
            return;
        const int count = sequencer.process (window, sequencerSettings());
        for (int i = 0; i < count; ++i)
        {
            const auto& hit = sequencer.hit (i);
            VoiceTrigger t;
            t.pad = hit.pad;
            t.velocity = hit.velocity;
            t.hasLocks = true;
            t.locks = *hit.step;
            t.pitchOffset = hit.pitchOffset;
            t.sequencerPosition = hit.position;
            t.accent = hit.step->accent ? 1.0 : 0.0;
            t.gateSeconds = hit.gatePpq * 60.0 / transportTracker.bpm();
            schedule (t, sampleTime + hit.sampleOffset);
        }
    }

    void runRoll (int numSamples)
    {
        if (roll.pad < 0)
            return;
        const double beat = 60.0 / transportTracker.bpm() * config.sampleRate;
        while (roll.nextHit < static_cast<double> (sampleTime + numSamples))
        {
            const double progress = std::clamp ((roll.nextHit - roll.start) / beat / work[glob::RollLength], 0.0, 1.0);
            const double c = work[glob::RollCrescendo];
            const double quiet = 1.0 - 0.9 * std::abs (c);
            double velocity = c >= 0.0 ? lerp (quiet, 0.95, progress * progress) : lerp (0.95, quiet, progress);
            const auto n = static_cast<std::uint64_t> (roll.nextHit);
            const double human = work[glob::RollHumanize];
            velocity *= 1.0 + 0.3 * human * (hash01 (roll.count, n, 1) - 0.5);
            const double interval = beat / work[glob::RollSpeed];
            if (hash01 (roll.count, n, 2) < work[glob::RollDensity])
            {
                VoiceTrigger t;
                t.pad = roll.pad;
                t.velocity = std::clamp (velocity, 0.02, 1.0);
                addPending (t, static_cast<long long> (roll.nextHit + 0.3 * human * interval * hash01 (roll.count, n, 3)));
            }
            roll.nextHit += interval;
        }
    }

    void renderVoices (int numSamples)
    {
        bus.clear();
        int position = 0;
        while (position < numSamples)
        {
            const long long now = sampleTime + position;
            long long next = sampleTime + numSamples;
            for (int i = 0; i < numPending;)
            {
                auto& hit = pending[static_cast<std::size_t> (i)];
                if (hit.time <= now)
                {
                    const auto trigger = hit.trigger;
                    // keep the order of the remaining hits: results must not depend on the block size
                    std::move (pending.begin() + i + 1, pending.begin() + numPending, pending.begin() + i);
                    --numPending;
                    voices.trigger (trigger, performance, polyphony(), mix64 (config.randomSeed + ++hitCounter));
                }
                else
                {
                    next = std::min (next, hit.time);
                    ++i;
                }
            }
            const int length = static_cast<int> (next - now);
            voices.render (performance, bus, position, length);
            position += length;
        }
    }

    void updateLoadGuard (double elapsedSeconds, int numFrames, bool offline)
    {
        const double blockSeconds = numFrames / config.sampleRate;
        guard.load += std::min (1.0, blockSeconds / 0.05) * (elapsedSeconds / blockSeconds - guard.load);
        guard.cooldown -= blockSeconds;
        if (! config.adaptiveLoad || offline)
            guard.pressure = 0;
        else if (guard.load > 0.85 && guard.pressure < 3 && guard.cooldown <= 0.0)
        {
            ++guard.pressure;
            guard.cooldown = 0.05;
        }
        else if (guard.load < 0.5 && guard.pressure > 0 && guard.cooldown <= -0.5)
        {
            --guard.pressure;
            guard.cooldown = 0.05;
        }
    }

    template <typename Sample>
    void process (TitanAudioBufferView<Sample> out, std::span<const TitanMidiEvent> midi, const TitanTransportState& transport,
                  std::span<const TitanParameterEvent> automation)
    {
        for (int c = 0; c < out.numChannels; ++c)
            std::fill_n (out.channels[c], std::max (0, out.numFrames), Sample (0));
        if (! prepared || out.numFrames <= 0)
            return;

        const auto startTime = std::chrono::steady_clock::now();
        const ScopedDenormalGuard denormals;

        drainCommands();                        // before the parameters: old voices fade with their old sound
        if (parameterState.copyIfChanged (scratch.data(), seenVersion))
            live.swap (scratch);
        transportTracker.beginBlock (transport, transport.isValid && live[glob::HostSync] > 0.5, internalPlaying,
                                     live[glob::Tempo], out.numFrames, config.sampleRate);

        std::size_t nextMidi = 0, nextAutomation = 0;
        double peak[2] = { 0.0, 0.0 };
        int position = 0;
        while (position < out.numFrames)
        {
            for (; nextAutomation < automation.size() && automation[nextAutomation].sampleOffset <= position; ++nextAutomation)
                setLiveParameter (automation[nextAutomation].parameterIndex, automation[nextAutomation].value);
            if (gridPosition == 0)
                controlTick();
            for (; nextMidi < midi.size() && midi[nextMidi].sampleOffset <= position; ++nextMidi)
                handleMidi (midi[nextMidi]);

            int length = std::min (out.numFrames - position, kControlInterval - gridPosition);
            if (nextMidi < midi.size())
                length = std::min (length, midi[nextMidi].sampleOffset - position);
            if (nextAutomation < automation.size())
                length = std::min (length, automation[nextAutomation].sampleOffset - position);
            length = std::max (1, transportTracker.samplesUntilSplit (length));

            runSequencer (length);
            runRoll (length);
            renderVoices (length);
            removeDc (length);
            effects.process (bus.left, bus.right, bus.sendLeft, bus.sendRight, length);
            finishSegment (out, position, length, peak);

            gridPosition = (gridPosition + length) % kControlInterval;
            sampleTime += length;
            position += length;
        }

        meters.peakLeft.store (static_cast<float> (peak[0]), std::memory_order_relaxed);
        meters.peakRight.store (static_cast<float> (peak[1]), std::memory_order_relaxed);
        meters.voices.store (voices.numSounding(), std::memory_order_relaxed);
        meters.playing.store (transportTracker.isPlaying(), std::memory_order_relaxed);
        meters.ppq.store (transportTracker.currentPosition(), std::memory_order_relaxed);
        meters.bpm.store (transportTracker.bpm(), std::memory_order_relaxed);
        meters.pattern.store (transportTracker.isPlaying() ? sequencer.currentPattern() : audioSequence->selectedPattern, std::memory_order_relaxed);
        meters.step.store (sequencer.currentStep(), std::memory_order_relaxed);
        for (int i = 0; i < kNumLanes; ++i)
            meters.laneSteps[static_cast<std::size_t> (i)].store (transportTracker.isPlaying() ? sequencer.laneStep (i) : -1, std::memory_order_relaxed);

        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - startTime;
        updateLoadGuard (elapsed.count(), out.numFrames, transport.isOffline);
        meters.load.store (static_cast<float> (guard.load), std::memory_order_relaxed);
    }

    /** Before the effects: behind the limiter a high-pass would push peaks above the ceiling again. */
    void removeDc (int length)
    {
        double* signals[4] = { bus.left, bus.right, bus.directLeft, bus.directRight };
        for (int c = 0; c < 4; ++c)
            for (int i = 0; i < length; ++i)
            {
                dcState[c] += dcCoefficient * (signals[c][i] - dcState[c]);
                signals[c][i] -= dcState[c];
            }
    }

    template <typename Sample>
    void finishSegment (TitanAudioBufferView<Sample> out, int position, int length, double (&peak)[2])
    {
        double check = 0.0;
        bool panicFinished = false;
        for (int i = 0; i < length; ++i)
        {
            const double x[2] = { bus.left[i] + directDelay[0][directPosition], bus.right[i] + directDelay[1][directPosition] };
            directDelay[0][directPosition] = bus.directLeft[i];
            directDelay[1][directPosition] = bus.directRight[i];
            directPosition = directPosition + 1 == directDelay[0].size() ? 0 : directPosition + 1;
            double y[2], panicGain = 1.0;
            if (panicRemaining > 0)
            {
                const double x01 = static_cast<double> (panicRemaining) / panicLength;
                panicGain = x01 * x01 * (3.0 - 2.0 * x01);
                panicFinished = --panicRemaining == 0;
            }
            else if (panicFinished)
                panicGain = 0.0;
            for (int c = 0; c < 2; ++c)
            {
                y[c] = softCeiling (x[c] * masterGain * panicGain);
                peak[c] = std::max (peak[c], std::abs (y[c]));
                check += y[c];
            }
            masterGain += masterStep;
            if (out.numChannels == 1)
                out.channels[0][position + i] = static_cast<Sample> (0.5 * (y[0] + y[1]));
            else if (out.numChannels > 1)
            {
                out.channels[0][position + i] = static_cast<Sample> (y[0]);
                out.channels[1][position + i] = static_cast<Sample> (y[1]);
            }
        }
        if (! std::isfinite (check))            // must not happen; if it does, recover instead of staying broken
        {
            for (int c = 0; c < std::min (2, out.numChannels); ++c)
                std::fill_n (out.channels[c] + position, length, Sample (0));
            silence();
            meters.faults.fetch_add (1, std::memory_order_relaxed);
        }
        else if (panicFinished)
            silence();
    }

    void silence()
    {
        voices.killAll();
        effects.reset();
        numPending = 0;
        roll.pad = -1;
        panicRemaining = 0;
        std::fill (std::begin (dcState), std::end (dcState), 0.0);
        for (auto& d : directDelay)
            std::fill (d.begin(), d.end(), 0.0);
        masterGain = dbToGain (live[glob::MasterGain]);
        masterStep = 0.0;
    }
};

// ==================================================================== public interface

TitanEngine::TitanEngine() : impl (std::make_unique<Impl>()) 
{
    impl->sequencer.setState (impl->audioSequence.get());
    loadPreset (TitanPreset {});                // a playable kit from the first moment
}
TitanEngine::~TitanEngine() = default;

void TitanEngine::prepare (const TitanConfig& wanted)
{
    const std::lock_guard lock (impl->controlMutex);
    auto& s = *impl;
    s.config = wanted;
    s.config.sampleRate = std::isfinite (wanted.sampleRate) ? std::clamp (wanted.sampleRate, 8000.0, 768000.0) : 48000.0;
    s.config.maxVoices = std::clamp (wanted.maxVoices, 1, kMaxVoices);

    const auto& registry = ParameterRegistry::get();
    s.scratch.assign (static_cast<std::size_t> (kNumParameters), 0.0);
    s.live.assign (s.scratch.size(), 0.0);
    s.isSmoothed.assign (static_cast<std::size_t> (glob::Count), 0);
    for (int i = 0; i < kNumParameters; ++i)
        s.live[static_cast<std::size_t> (i)] = s.parameterState.get (i);
    for (int i = 0; i < glob::Count; ++i)
        s.isSmoothed[static_cast<std::size_t> (i)] = registry[i].type == ParameterType::Float && i < glob::ScalarCount && i != glob::Tempo;
    s.work = s.live;
    s.seenVersion = 0;

    s.performance = PerformanceState {};
    s.performance.parameters = s.work.data();
    s.performance.sampleRate = s.config.sampleRate;
    padRange (0);                               // builds the lookup tables before audio starts
    MembraneModeTable::get();
    s.voices.prepare (s.config.sampleRate, s.config.maxVoices);
    s.effects.prepare (s.config.sampleRate);
    for (auto& d : s.directDelay)
        d.assign (static_cast<std::size_t> (std::max (1, s.effects.latency())), 0.0);
    s.directPosition = 0;
    s.dcCoefficient = 1.0 - std::exp (-kTwoPi * 5.0 / s.config.sampleRate);
    s.smoothing = onePole (0.012, s.config.sampleRate / kControlInterval);
    s.guard = {};
    s.gridPosition = 0;
    s.sampleTime = 0;
    s.hitCounter = 0;
    s.sequencer.reset();
    s.transportTracker.reset();

    // Audio is stopped, so outstanding edits can be applied right here.
    s.prepared = true;
    s.drainCommands();
    s.collectGarbage();
    const int selected = s.audioSequence->selectedPattern;
    *s.audioSequence = *s.controlSequence;
    s.audioSequence->selectedPattern = selected;
    s.needsFullSync = false;
    s.silence();
}

void TitanEngine::shutdown()
{
    const std::lock_guard lock (impl->controlMutex);
    impl->prepared = false;
    impl->internalPlaying = false;
    impl->collectGarbage();
}

const TitanConfig& TitanEngine::config() const { return impl->config; }
int TitanEngine::latencySamples() const { return impl->prepared ? impl->effects.latency() : 0; }

void TitanEngine::process (TitanAudioBuffer out, std::span<const TitanMidiEvent> midi, const TitanTransportState& t, std::span<const TitanParameterEvent> a)
{
    impl->process (out, midi, t, a);
}
void TitanEngine::process (TitanAudioBufferDouble out, std::span<const TitanMidiEvent> midi, const TitanTransportState& t, std::span<const TitanParameterEvent> a)
{
    impl->process (out, midi, t, a);
}

void TitanEngine::reset()
{
    if (! impl->prepared)
        return;
    impl->silence();
    impl->sequencer.reset();
    impl->transportTracker.reset();
}

TitanParameterState&       TitanEngine::parameters()       { return impl->parameterState; }
const TitanParameterState& TitanEngine::parameters() const { return impl->parameterState; }

void TitanEngine::loadPreset (const TitanPreset& preset)
{
    const std::lock_guard lock (impl->controlMutex);
    Command fade;
    fade.type = Command::Type::FadeVoices;      // sounds of the old kit end cleanly
    impl->send (fade);
    impl->parameterState.setAll (preset.parameters);
    for (std::size_t i = 0; i < preset.midiControllerMap.size(); ++i)
        impl->controllerMap[i].store (preset.midiControllerMap[i], std::memory_order_relaxed);

    ++impl->presetRevision;
    impl->padNames = preset.padNames;
    *impl->controlSequence = *preset.sequence;
    Command c;
    c.type = Command::Type::SetState;
    c.newState = new TitanSequencerState (*preset.sequence);
    impl->send (c);
}

TitanPreset TitanEngine::capturePreset() const
{
    const std::lock_guard lock (impl->controlMutex);
    impl->collectGarbage();
    TitanPreset p;
    for (int i = 0; i < kNumParameters; ++i)
        p[i] = impl->parameterState.get (i);
    for (std::size_t i = 0; i < p.midiControllerMap.size(); ++i)
        p.midiControllerMap[i] = impl->controllerMap[i].load (std::memory_order_relaxed);
    p.padNames = impl->padNames;
    *p.sequence = *impl->controlSequence;
    return p;
}

void TitanEngine::mapController (int cc, int parameterIndex)
{
    if (cc >= 0 && cc < 128)
        impl->controllerMap[static_cast<std::size_t> (cc)].store (parameterIndex >= 0 && parameterIndex < kNumParameters ? parameterIndex : -1);
}
int  TitanEngine::mappedParameter (int cc) const { return cc >= 0 && cc < 128 ? impl->controllerMap[static_cast<std::size_t> (cc)].load() : -1; }
void TitanEngine::learnController (int index)    { impl->learnTarget.store (index >= 0 && index < kNumParameters ? index : -1); }

std::unique_ptr<TitanSequencerState> TitanEngine::sequencerState() const
{
    const std::lock_guard lock (impl->controlMutex);
    impl->collectGarbage();
    return std::make_unique<TitanSequencerState> (*impl->controlSequence);
}

std::uint32_t TitanEngine::sequencerRevision() const
{
    const std::lock_guard lock (impl->controlMutex);
    impl->collectGarbage();
    return impl->revision;
}

std::uint32_t TitanEngine::presetRevision() const
{
    const std::lock_guard lock (impl->controlMutex);
    return impl->presetRevision;
}

int TitanEngine::selectedPattern() const
{
    const std::lock_guard lock (impl->controlMutex);
    return impl->controlSequence->selectedPattern;
}

void TitanEngine::copyPattern (int index, Pattern& destination) const
{
    const std::lock_guard lock (impl->controlMutex);
    impl->collectGarbage();
    destination = impl->controlSequence->patterns[static_cast<std::size_t> (std::clamp (index, 0, kNumPatterns - 1))];
}

std::string TitanEngine::padName (int index) const
{
    const std::lock_guard lock (impl->controlMutex);
    return index >= 0 && index < kNumPads ? impl->padNames[static_cast<std::size_t> (index)] : std::string();
}

void TitanEngine::setSequencerState (const TitanSequencerState& state)
{
    const std::lock_guard lock (impl->controlMutex);
    *impl->controlSequence = state;
    Command c;
    c.type = Command::Type::SetState;
    c.newState = new TitanSequencerState (state);
    impl->send (c);
}

namespace
{
bool validIndex (int value, int count) { return value >= 0 && value < count; }
} // namespace

void TitanEngine::setPattern (int index, const Pattern& pattern)
{
    if (! validIndex (index, kNumPatterns)) return;
    const std::lock_guard lock (impl->controlMutex);
    impl->controlSequence->patterns[static_cast<std::size_t> (index)] = pattern;
    Command c;
    c.type = Command::Type::SetPattern;
    c.a = index;
    c.newPattern = new Pattern (pattern);
    impl->send (c);
}

void TitanEngine::setStep (int pattern, int lane, int step, const Step& data)
{
    if (! validIndex (pattern, kNumPatterns) || ! validIndex (lane, kNumLanes) || ! validIndex (step, kMaxSteps)) return;
    const std::lock_guard lock (impl->controlMutex);
    impl->controlSequence->patterns[static_cast<std::size_t> (pattern)].lanes[static_cast<std::size_t> (lane)].steps[static_cast<std::size_t> (step)] = data;
    Command c;
    c.type = Command::Type::SetStep;
    c.a = pattern; c.b = lane; c.c = step;
    c.step = data;
    impl->send (c);
}

void TitanEngine::setLaneSettings (int pattern, int lane, const LaneSettings& settings)
{
    if (! validIndex (pattern, kNumPatterns) || ! validIndex (lane, kNumLanes)) return;
    const std::lock_guard lock (impl->controlMutex);
    impl->controlSequence->patterns[static_cast<std::size_t> (pattern)].lanes[static_cast<std::size_t> (lane)].settings = settings;
    Command c;
    c.type = Command::Type::SetLane;
    c.a = pattern; c.b = lane;
    c.lane = settings;
    impl->send (c);
}

void TitanEngine::setPatternSettings (int pattern, const PatternSettings& settings)
{
    if (! validIndex (pattern, kNumPatterns)) return;
    const std::lock_guard lock (impl->controlMutex);
    impl->controlSequence->patterns[static_cast<std::size_t> (pattern)].settings = settings;
    Command c;
    c.type = Command::Type::SetPatternSettings;
    c.a = pattern;
    c.pattern = settings;
    impl->send (c);
}

void TitanEngine::selectPattern (int index)
{
    if (! validIndex (index, kNumPatterns)) return;
    const std::lock_guard lock (impl->controlMutex);
    impl->controlSequence->selectedPattern = index;
    Command c;
    c.type = Command::Type::SelectPattern;
    c.a = index;
    impl->send (c);
}

#define TITAN_SIMPLE_COMMAND(commandType, first, second, amount) \
    const std::lock_guard lock (impl->controlMutex); \
    Command c; \
    c.type = Command::Type::commandType; \
    c.a = first; c.b = second; c.value = amount; \
    impl->send (c)

void TitanEngine::play()                                 { TITAN_SIMPLE_COMMAND (Play, 0, 0, 0.0f); }
void TitanEngine::stop()                                 { TITAN_SIMPLE_COMMAND (Stop, 0, 0, 0.0f); }
void TitanEngine::restartPattern()                       { TITAN_SIMPLE_COMMAND (Restart, 0, 0, 0.0f); }
void TitanEngine::triggerPad (int padIndex, float v)     { TITAN_SIMPLE_COMMAND (TriggerPad, padIndex, 0, v); }
void TitanEngine::triggerFill()                          { TITAN_SIMPLE_COMMAND (Fill, 0, 0, 0.0f); }
void TitanEngine::setRollActive (int padIndex, bool on)  { TITAN_SIMPLE_COMMAND (Roll, padIndex, on ? 1 : 0, 0.0f); }
void TitanEngine::allSoundOff()                          { TITAN_SIMPLE_COMMAND (SoundOff, 0, 0, 0.0f); }
#undef TITAN_SIMPLE_COMMAND

TitanTelemetry TitanEngine::telemetry() const
{
    const auto& m = impl->meters;
    TitanTelemetry t;
    t.peakLeft = m.peakLeft.load (std::memory_order_relaxed);
    t.peakRight = m.peakRight.load (std::memory_order_relaxed);
    t.cpuLoad = m.load.load (std::memory_order_relaxed);
    t.activeVoices = m.voices.load (std::memory_order_relaxed);
    t.isPlaying = m.playing.load (std::memory_order_relaxed);
    t.ppqPosition = m.ppq.load (std::memory_order_relaxed);
    t.tempoBpm = m.bpm.load (std::memory_order_relaxed);
    t.currentPattern = m.pattern.load (std::memory_order_relaxed);
    for (std::size_t i = 0; i < t.laneSteps.size(); ++i)
        t.laneSteps[i] = m.laneSteps[i].load (std::memory_order_relaxed);
    t.currentStep = m.step.load (std::memory_order_relaxed);
    t.recoveredFaults = m.faults.load (std::memory_order_relaxed);
    t.droppedCommands = m.dropped.load (std::memory_order_relaxed);
    return t;
}
} // namespace titan
