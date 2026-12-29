// JUCE adapter. Translates between a JUCE host and titan::TitanEngine and contains no DSP.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "titan/Engine.h"

class TitanHostParameter;

class TitanAudioProcessor final : public juce::AudioProcessor
{
public:
    TitanAudioProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override { return true; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TITAN DRUMS"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return titan::numFactoryPresets(); }
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    titan::TitanEngine& getEngine() { return engine; }
    void loadPreset (const titan::TitanPreset&);
    titan::TitanPreset currentPreset() const;           // complete sound with name, category, author and notes
    std::string currentPresetName() const;
    juce::File presetFolder;                            // user presets, "TITAN DRUMS/Presets" in the documents folder
    juce::AudioProcessorParameter* hostParameterFor (int coreIndex) const;  // nullptr when not published to the host

private:
    template <typename Sample>
    void render (juce::AudioBuffer<Sample>&, juce::MidiBuffer&);
    titan::TitanTransportState readTransport() const;
    void refreshHostParameters();

    titan::TitanEngine engine;
    std::vector<titan::TitanMidiEvent> midiEvents;      // reserved in the constructor, never grows while playing
    std::vector<TitanHostParameter*> hostParameters;    // owned by the AudioProcessor base class
    std::vector<juce::AudioProcessorParameter*> hostByCoreIndex;
    juce::StringArray programNames;
    std::atomic<int> currentProgram { 0 };
    struct Identity { std::string name, category, author, description; };
    Identity identity;
    juce::CriticalSection identityLock;                 // message thread and host threads, never the audio thread

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TitanAudioProcessor)
};
