// TITAN DRUMS - the public engine. This header is all a host adapter needs.
//
// Threads
//   setup    prepare(), shutdown()          audio must be stopped
//   audio    process(), reset()             realtime safe: no allocation, lock, file or system wait
//   control  everything else                any non-audio thread; calls are serialised internally
//   any      parameters(), telemetry()      lock-free
#pragma once

#include "titan/Parameters.h"
#include "titan/Preset.h"
#include "titan/Sequence.h"
#include "titan/Types.h"

#include <array>
#include <memory>
#include <span>

namespace titan
{
struct TitanTelemetry
{
    float  peakLeft = 0, peakRight = 0;     // of the last block
    float  cpuLoad = 0;                     // smoothed processing time / block duration
    int    activeVoices = 0;
    bool   isPlaying = false;
    double ppqPosition = 0, tempoBpm = 0;
    int    currentPattern = 0;
    int    currentStep = 0;                 // 16th note inside the pattern
    std::array<int, kNumLanes> laneSteps {}; // sounding step of every lane, -1 while stopped
    std::uint32_t recoveredFaults = 0;      // blocks muted because of a non-finite value, should stay 0
    std::uint32_t droppedCommands = 0;
};

class TitanEngine
{
public:
    TitanEngine();
    ~TitanEngine();
    TitanEngine (const TitanEngine&) = delete;
    TitanEngine& operator= (const TitanEngine&) = delete;

    // --- setup
    void prepare (const TitanConfig&);
    void shutdown();
    const TitanConfig& config() const;
    int  latencySamples() const;

    // --- audio thread
    void process (TitanAudioBuffer output, std::span<const TitanMidiEvent> midi,
                  const TitanTransportState& transport = {},
                  std::span<const TitanParameterEvent> automation = {});
    void process (TitanAudioBufferDouble output, std::span<const TitanMidiEvent> midi,
                  const TitanTransportState& transport = {},
                  std::span<const TitanParameterEvent> automation = {});
    void reset();                           // silences everything, keeps parameters and patterns

    // --- parameters and presets
    TitanParameterState&       parameters();
    const TitanParameterState& parameters() const;
    void        loadPreset (const TitanPreset&);
    TitanPreset capturePreset() const;      // complete current state
    std::string padName (int pad) const;    // from the loaded preset
    void        mapController (int cc, int parameterIndex); // -1 removes the mapping
    int         mappedParameter (int cc) const;
    void        learnController (int parameterIndex);        // the next incoming CC is mapped, -1 cancels

    // --- sequencer editing
    std::unique_ptr<TitanSequencerState> sequencerState() const;
    /** Changes whenever the sequencer content changes, including MIDI recording. Cheap enough for a GUI timer. */
    std::uint32_t sequencerRevision() const;
    std::uint32_t presetRevision() const;   // changes with every loadPreset()
    int  selectedPattern() const;           // last one chosen from the control side
    void copyPattern (int patternIndex, Pattern& destination) const;
    void setSequencerState (const TitanSequencerState&);
    void setPattern (int patternIndex, const Pattern&);
    void setStep (int patternIndex, int lane, int step, const Step&);
    void setLaneSettings (int patternIndex, int lane, const LaneSettings&);
    void setPatternSettings (int patternIndex, const PatternSettings&);

    // --- performance
    void play();                            // internal transport, used when no host transport is active
    void stop();
    void selectPattern (int patternIndex);  // quantised by seq.switchQuantize
    void restartPattern();
    void triggerPad (int pad, float velocity);
    void triggerFill();
    void setRollActive (int pad, bool active);
    void allSoundOff();

    TitanTelemetry telemetry() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace titan
