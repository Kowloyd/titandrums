// TITAN DRUMS - framework-independent DSP core. Public basic types.
#pragma once

#include <cstdint>

namespace titan
{
inline constexpr int kNumPads        = 16;  // drum sounds in a kit == sequencer lanes
inline constexpr int kDefaultVoices  = 16;
inline constexpr int kMaxVoices      = 32;
inline constexpr int kControlInterval = 32; // samples between control-rate updates

/** Static configuration. Changing it requires TitanEngine::prepare() (not realtime safe). */
struct TitanConfig
{
    double        sampleRate   = 48000.0;
    int           maxVoices    = kDefaultVoices;  // 1..kMaxVoices, upper bound for the polyphony parameter
    std::uint64_t randomSeed   = 0x7174616eULL;
    bool          adaptiveLoad = true;            // reduce polyphony/modes when the CPU budget is exceeded
};

/** A raw three byte MIDI message, positioned inside the current block. */
struct TitanMidiEvent
{
    int          sampleOffset = 0;
    std::uint8_t status = 0, data1 = 0, data2 = 0;

    static TitanMidiEvent noteOn (int offset, int note, int velocity, int channel = 0)
    {
        return { offset, std::uint8_t (0x90 | (channel & 15)), std::uint8_t (note & 127), std::uint8_t (velocity & 127) };
    }
    static TitanMidiEvent noteOff (int offset, int note, int channel = 0)
    {
        return { offset, std::uint8_t (0x80 | (channel & 15)), std::uint8_t (note & 127), 0 };
    }
    static TitanMidiEvent controlChange (int offset, int cc, int value, int channel = 0)
    {
        return { offset, std::uint8_t (0xB0 | (channel & 15)), std::uint8_t (cc & 127), std::uint8_t (value & 127) };
    }
};

/** Sample-accurate parameter change. value is in the parameter's own unit, not normalised. */
struct TitanParameterEvent
{
    int    sampleOffset = 0;
    int    parameterIndex = 0;
    double value = 0.0;
};

/** Host transport at the first sample of the block. Leave the has* flags false when unknown. */
struct TitanTransportState
{
    bool   isValid = false;         // false: the engine runs on its internal transport
    bool   isPlaying = false;
    bool   hasTempo = false;
    bool   hasPosition = false;
    bool   hasBarStart = false;
    bool   isLooping = false;
    bool   isOffline = false;       // bouncing: disables the adaptive load guard
    double tempoBpm = 120.0;
    double ppqPosition = 0.0;       // in quarter notes
    double ppqBarStart = 0.0;
    double loopStartPpq = 0.0;
    double loopEndPpq = 0.0;
    int    timeSigNumerator = 4;
    int    timeSigDenominator = 4;
};

/** Non-owning view of planar audio. The engine overwrites the contents. Channels beyond 2 are cleared. */
template <typename Sample>
struct TitanAudioBufferView
{
    Sample* const* channels = nullptr;
    int numChannels = 0;
    int numFrames   = 0;
};
using TitanAudioBuffer       = TitanAudioBufferView<float>;
using TitanAudioBufferDouble = TitanAudioBufferView<double>;
} // namespace titan
