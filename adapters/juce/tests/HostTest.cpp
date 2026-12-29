// Loads the finished VST3 like a DAW does and checks sound, sequencer sync, latency and session recall.
#include <juce_audio_processors/juce_audio_processors.h>

#include <iostream>

namespace
{
int failures = 0;
void check (bool ok, const char* what) { std::cout << (ok ? "ok      " : "FAILED  ") << what << std::endl; failures += ! ok; }

struct PlayHead final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (playing);
        p.setBpm (120.0);
        p.setPpqPosition (ppq);
        p.setTimeSignature (TimeSignature { 4, 4 });
        p.setTimeInSamples (static_cast<juce::int64> (ppq * 24000.0));
        return p;
    }
    bool playing = false;
    double ppq = 0.0;
};

float render (juce::AudioPluginInstance& plugin, PlayHead& head, int blocks, int note = -1)
{
    juce::AudioBuffer<float> buffer (2, 512);
    float peak = 0.0f;
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0 && note >= 0) midi.addEvent (juce::MidiMessage::noteOn (1, note, static_cast<juce::uint8> (110)), 100);
        buffer.clear();
        plugin.processBlock (buffer, midi);
        peak = juce::jmax (peak, buffer.getMagnitude (0, 512));
        if (head.playing) head.ppq += 512.0 / 24000.0;
    }
    return peak;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc != 2) { std::cerr << "usage: titan_plugin_host_test <path to TITAN DRUMS.vst3>\n"; return 2; }
    const juce::ScopedJuceInitialiser_GUI init;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, juce::String::fromUTF8 (argv[1]));
    check (found.size() == 1, "the scanner finds one plugin");
    if (found.isEmpty()) return 1;
    check (found[0]->isInstrument, "it is an instrument");
    std::cout << "        " << found[0]->name << " " << found[0]->version << "\n";

    juce::String error;
    const auto create = [&] { return format.createInstanceFromDescription (*found[0], 48000.0, 512, error); };
    auto plugin = create();
    check (plugin != nullptr, "instantiation");
    if (plugin == nullptr) { std::cout << error << "\n"; return 1; }
    PlayHead head;
    plugin->setPlayHead (&head);
    plugin->prepareToPlay (48000.0, 512);
    check (plugin->getLatencySamples() == 240, "latency is reported");
    std::cout << "        " << plugin->getParameters().size() << " parameters, " << plugin->getNumPrograms() << " programs\n";
    check (render (*plugin, head, 40) == 0.0f, "silent while the host is stopped");
    check (render (*plugin, head, 40, 36) > 0.05f, "a MIDI note makes sound");
    render (*plugin, head, 1500);
    head.playing = true;
    check (render (*plugin, head, 400) > 0.05f, "the sequencer follows the host transport");
    head.playing = false;

    juce::AudioProcessorParameter* tension = nullptr;
    for (auto* p : plugin->getParameters())
        if (p->getName (100) == "Pad 1 Tension") tension = p;
    check (tension != nullptr, "parameters carry their names");
    if (tension != nullptr) tension->setValue (0.83f);
    render (*plugin, head, 4);
    juce::MemoryBlock state;
    plugin->getStateInformation (state);
    auto second = create();
    second->setPlayHead (&head);
    second->prepareToPlay (48000.0, 512);
    second->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    render (*second, head, 4);
    float restored = 0.0f;
    for (auto* p : second->getParameters())
        if (p->getName (100) == "Pad 1 Tension") restored = p->getValue();
    check (std::abs (restored - 0.83f) < 1e-4f, "session recall restores parameters");
    check (render (*second, head, 40, 36) > 0.05f, "the restored instance plays");
    second->releaseResources();
    plugin->releaseResources();
    std::cout << (failures == 0 ? "all checks passed\n" : "there were failures\n");
    return failures != 0;
}
