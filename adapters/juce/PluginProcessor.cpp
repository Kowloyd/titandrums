#include "PluginProcessor.h"

#include "PluginEditor.h"

/** Publishes one core parameter to the host. The value itself stays in the core's lock-free state. */
class TitanHostParameter final : public juce::AudioProcessorParameterWithID
{
public:
    TitanHostParameter (titan::TitanEngine& e, const titan::TitanParameter& p)
        : AudioProcessorParameterWithID (juce::ParameterID { juce::String (p.id), 1 }, juce::String (p.name),
                                         juce::AudioProcessorParameterWithIDAttributes().withLabel (juce::String (p.unit))),
          engine (e), definition (p) {}

    float getValue() const override         { return static_cast<float> (engine.parameters().getNormalised (definition.index)); }
    void  setValue (float n) override       { engine.parameters().setNormalised (definition.index, n); }
    float getDefaultValue() const override  { return static_cast<float> (definition.toNormalised (definition.defaultValue)); }
    juce::String getText (float n, int) const override { return juce::String (definition.toText (definition.fromNormalised (n))); }
    float getValueForText (const juce::String& text) const override
    {
        return static_cast<float> (definition.toNormalised (definition.fromText (text.toStdString())));
    }
    bool isDiscrete() const override { return definition.type != titan::ParameterType::Float; }
    bool isBoolean() const override  { return definition.type == titan::ParameterType::Boolean; }
    int  getNumSteps() const override
    {
        return isDiscrete() ? static_cast<int> (definition.maximum - definition.minimum) + 1 : AudioProcessorParameter::getNumSteps();
    }

private:
    titan::TitanEngine& engine;
    const titan::TitanParameter& definition;
};

TitanAudioProcessor::TitanAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    midiEvents.reserve (4096);
    hostByCoreIndex.assign (static_cast<std::size_t> (titan::kNumParameters), nullptr);
    for (const auto& p : titan::ParameterRegistry::get().all())
        if (p.automatable)
        {
            auto* parameter = new TitanHostParameter (engine, p);
            hostParameters.push_back (parameter);
            hostByCoreIndex[static_cast<std::size_t> (p.index)] = parameter;
            addParameter (parameter);
        }
    for (int i = 0; i < titan::numFactoryPresets(); ++i)
        programNames.add (juce::String (titan::makeFactoryPreset (i).name));
    presetFolder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("TITAN DRUMS").getChildFile ("Presets");
    const auto first = titan::makeFactoryPreset (0);
    engine.loadPreset (first);
    identity = { first.name, first.category, first.author, first.description };
}

void TitanAudioProcessor::prepareToPlay (double sampleRate, int)
{
    titan::TitanConfig config;
    config.sampleRate = sampleRate;
    engine.prepare (config);
    setLatencySamples (engine.latencySamples());
}

bool TitanAudioProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto output = layout.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::stereo() || output == juce::AudioChannelSet::mono();
}

titan::TitanTransportState TitanAudioProcessor::readTransport() const
{
    titan::TitanTransportState t;
    t.isOffline = isNonRealtime();
    if (wrapperType == wrapperType_Standalone)
        return t;                           // no host: the engine uses its own transport
    auto* head = getPlayHead();
    if (head == nullptr)
        return t;
    const auto position = head->getPosition();
    if (! position.hasValue())
        return t;

    t.isValid = true;
    t.isPlaying = position->getIsPlaying();
    if (const auto bpm = position->getBpm())                    { t.hasTempo = true; t.tempoBpm = *bpm; }
    if (const auto ppq = position->getPpqPosition())            { t.hasPosition = true; t.ppqPosition = *ppq; }
    if (const auto bar = position->getPpqPositionOfLastBarStart()) { t.hasBarStart = true; t.ppqBarStart = *bar; }
    if (const auto signature = position->getTimeSignature())
    {
        t.timeSigNumerator = signature->numerator;
        t.timeSigDenominator = signature->denominator;
    }
    if (const auto loop = position->getLoopPoints())
    {
        t.isLooping = position->getIsLooping();
        t.loopStartPpq = loop->ppqStart;
        t.loopEndPpq = loop->ppqEnd;
    }
    return t;
}

template <typename Sample>
void TitanAudioProcessor::render (juce::AudioBuffer<Sample>& buffer, juce::MidiBuffer& midi)
{
    midiEvents.clear();
    for (const auto metadata : midi)
        if (metadata.numBytes >= 1 && metadata.numBytes <= 3 && midiEvents.size() < midiEvents.capacity())
            midiEvents.push_back ({ metadata.samplePosition, metadata.data[0],
                                    metadata.numBytes > 1 ? metadata.data[1] : std::uint8_t (0),
                                    metadata.numBytes > 2 ? metadata.data[2] : std::uint8_t (0) });
    midi.clear();
    engine.process (titan::TitanAudioBufferView<Sample> { buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples() },
                    midiEvents, readTransport());
}

void TitanAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)  { render (buffer, midi); }
void TitanAudioProcessor::processBlock (juce::AudioBuffer<double>& buffer, juce::MidiBuffer& midi) { render (buffer, midi); }

juce::AudioProcessorEditor* TitanAudioProcessor::createEditor() { return new TitanAudioProcessorEditor (*this); }

void TitanAudioProcessor::refreshHostParameters()
{
    updateHostDisplay (ChangeDetails().withParameterInfoChanged (true).withProgramChanged (true));
    for (auto* p : hostParameters)
        p->sendValueChangedMessageToListeners (p->getValue());
}

juce::AudioProcessorParameter* TitanAudioProcessor::hostParameterFor (int index) const
{
    return index >= 0 && index < titan::kNumParameters ? hostByCoreIndex[static_cast<std::size_t> (index)] : nullptr;
}

void TitanAudioProcessor::loadPreset (const titan::TitanPreset& preset)
{
    engine.loadPreset (preset);
    {
        const juce::ScopedLock lock (identityLock);
        identity = { preset.name, preset.category, preset.author, preset.description };
    }
    if (const int program = programNames.indexOf (juce::String::fromUTF8 (preset.name.c_str())); program >= 0)
        currentProgram = program;
    refreshHostParameters();
}

titan::TitanPreset TitanAudioProcessor::currentPreset() const
{
    auto preset = engine.capturePreset();
    const juce::ScopedLock lock (identityLock);
    preset.name = identity.name;
    preset.category = identity.category;
    preset.author = identity.author;
    preset.description = identity.description;
    return preset;
}

std::string TitanAudioProcessor::currentPresetName() const
{
    const juce::ScopedLock lock (identityLock);
    return identity.name;
}

void TitanAudioProcessor::setCurrentProgram (int index)
{
    // Some hosts call this with the current number right after restoring a session. Loading again
    // would overwrite the restored state.
    if (index < 0 || index >= getNumPrograms() || index == currentProgram.exchange (index))
        return;
    loadPreset (titan::makeFactoryPreset (index));
}

const juce::String TitanAudioProcessor::getProgramName (int index) { return programNames[index]; }

void TitanAudioProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    const auto text = currentPreset().toJson();
    destination.replaceAll (text.data(), text.size());
}

void TitanAudioProcessor::setStateInformation (const void* data, int size)
{
    titan::TitanPreset preset;
    if (size > 0 && titan::TitanPreset::fromJson ({ static_cast<const char*> (data), static_cast<std::size_t> (size) }, preset))
        loadPreset (preset);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TitanAudioProcessor(); }
