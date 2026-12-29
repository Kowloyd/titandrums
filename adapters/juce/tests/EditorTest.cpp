// Operates the real editor with synthetic mouse events and checks what arrives in the engine.
// Writes pictures of the pages to the directory given as argument. No window is opened.
#include "PluginEditor.h"

#include <iostream>

namespace
{
int failures = 0;
void check (bool ok, const char* what) { std::cout << (ok ? "ok      " : "FAILED  ") << what << std::endl; failures += ! ok; }

juce::MouseEvent mouse (juce::Component& c, juce::Point<float> p, juce::Point<float> down, bool right = false)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), p,
             juce::ModifierKeys (right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier),
             0.5f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, 1, p != down };
}

void drag (juce::Component& c, juce::Point<int> from, juce::Point<int> to, bool right = false)
{
    c.mouseDown (mouse (c, from.toFloat(), from.toFloat(), right));
    if (from != to) c.mouseDrag (mouse (c, to.toFloat(), from.toFloat(), right));
    c.mouseUp (mouse (c, to.toFloat(), from.toFloat(), right));
}

template <typename Type>
Type* find (juce::Component& root, const juce::String& name)
{
    for (auto* child : root.getChildren())
    {
        if (auto* match = dynamic_cast<Type*> (child); match != nullptr && match->isVisible() && (match->getName() == name || match->getTitle() == name)) return match;
        if (auto* deeper = find<Type> (*child, name)) return deeper;
    }
    return nullptr;
}

void picture (juce::Component& c, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream stream (file);
    check (stream.openedOk() && juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds()), stream), "picture written");
}
int index0() { return titan::glob::Tempo; }
} // namespace

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI init;
    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : ".");
    TitanAudioProcessor processor;
    const juce::TemporaryFile temporary;
    processor.presetFolder = temporary.getFile();         // never touches the user's presets
    processor.prepareToPlay (48000.0, 512);
    auto& engine = processor.getEngine();
    const std::unique_ptr<TitanAudioProcessorEditor> editor (dynamic_cast<TitanAudioProcessorEditor*> (processor.createEditor()));
    picture (*editor, folder.getChildFile ("main.png"));

    editor->showPage (TitanAudioProcessorEditor::Sequencer);
    auto& page = editor->getSequencerPage();
    auto& grid = page.getGrid();
    auto& model = page.getModel();
    const auto stepAt = [&] (int lane, int step) { return engine.sequencerState()->patterns[static_cast<std::size_t> (model.patternIndex())]
                                                       .lanes[static_cast<std::size_t> (lane)].steps[static_cast<std::size_t> (step)]; };
    const auto centre = [&] (int lane, int step) { return grid.cellBounds (lane, step).getCentre(); };
    const auto click = [&] (const char* name) { auto* b = find<juce::Button> (page, name); check (b != nullptr, name); if (b != nullptr) b->onClick(); };
    const auto setBar = [&] (const char* name, double v) { auto* b = find<ValueBar> (page, name); check (b != nullptr, name); if (b != nullptr) b->setValue (v, juce::sendNotificationSync); };

    click ("CLEAR");
    drag (grid, centre (2, 4), centre (2, 4));
    check (stepAt (2, 4).enabled, "a click adds a step");
    drag (grid, centre (3, 8), centre (3, 15));
    check (stepAt (3, 8).enabled && stepAt (3, 11).enabled && stepAt (3, 15).enabled && ! stepAt (3, 16).enabled, "dragging paints without gaps");
    drag (grid, centre (3, 10), centre (3, 12), true);
    check (stepAt (3, 9).enabled && ! stepAt (3, 10).enabled && ! stepAt (3, 12).enabled, "right drag erases");
    drag (grid, centre (2, 4), centre (2, 4).translated (0, 45));
    check (std::abs (stepAt (2, 4).velocity - 0.3f) < 0.02f, "vertical drag changes the velocity");
    model.undo();
    check (std::abs (stepAt (2, 4).velocity - 0.8f) < 1e-6f, "undo restores the velocity in one step");
    drag (grid, centre (3, 8), centre (3, 8));
    drag (grid, centre (3, 8), centre (3, 8));
    check (! stepAt (3, 8).enabled, "clicking the selected step removes it");

    model.select (2, 4);
    setBar ("Probability", 0.5);
    setBar ("Ratchets", 3);
    setBar ("Pitch", titan::ParameterRegistry::get()[titan::padParameter (0, titan::pad::VoicePitch)].toNormalised (-12.0));
    const auto edited = stepAt (2, 4);
    check (edited.probability == 0.5f && edited.ratchets == 3, "step values reach the engine");
    check (edited.hasLock (titan::StepLock::Pitch) && std::abs (edited.lockValues[0] + 12.0f) < 1e-3f, "moving a lock bar creates the lock");
    click ("Pitch lock");
    check (! stepAt (2, 4).hasLock (titan::StepLock::Pitch), "the lock button removes it");

    model.select (6, 0);
    setBar ("Generator", 0);
    setBar ("Hits", 3);
    setBar ("Steps", 8);
    click ("GENERATE");
    check (stepAt (6, 0).enabled && stepAt (6, 3).enabled && stepAt (6, 6).enabled && ! stepAt (6, 1).enabled, "Euclidean generator");
    setBar ("Direction", 1);
    check (engine.sequencerState()->patterns[0].lanes[6].settings.direction == titan::PlayDirection::Reverse, "lane settings reach the engine");

    for (int g = 1; g < 8; ++g)                           // every generator changes the pattern and can be undone
    {
        const auto before = std::make_unique<titan::Pattern> (model.pattern());
        setBar ("Generator", g);
        click ("GENERATE");                               // the component name stays the same when the caption changes
        const auto same = [&]
        {
            for (std::size_t l = 0; l < before->lanes.size(); ++l)
                if (! (before->lanes[l].steps == model.pattern().lanes[l].steps && before->lanes[l].settings == model.pattern().lanes[l].settings)) return false;
            return before->settings == model.pattern().settings;
        };
        const bool changed = ! same();
        model.undo();
        check (changed && same(), ("generator " + juce::String (g) + " works and can be undone").toRawUTF8());
    }

    setBar ("Pattern", 5);
    check (model.patternIndex() == 5 && engine.sequencerState()->selectedPattern == 5, "pattern selection");
    setBar ("Tempo", 97.0);
    check (std::abs (engine.parameters().get (titan::glob::Tempo) - 97.0) < 1e-3, "tempo goes through the host parameter");

    // a picture with a real preset, playing
    processor.setCurrentProgram (33);
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    engine.play();
    for (int i = 0; i < 190; ++i) processor.processBlock (buffer, midi);
    page.refresh();
    check (model.patternIndex() == 0 && ! model.canUndo(), "a new preset opens its own pattern and clears the undo list");
    model.select (1, 20);
    page.getModel().editStep (1, 20, [] (titan::Step& s) { s.enabled = true; s.ratchets = 3; s.probability = 0.6f; s.setLock (titan::StepLock::Pitch, -7.0); s.setLock (titan::StepLock::FilterCutoff, 1800.0); });
    editor->showPage (TitanAudioProcessorEditor::Sequencer);
    picture (*editor, folder.getChildFile ("sequencer.png"));
    editor->setSize (900, 600);
    picture (*editor, folder.getChildFile ("sequencer-75.png"));

    editor->setSize (1200, 800);

    // ---------------------------------------------------------------- engine pages
    using Editor = TitanAudioProcessorEditor;
    processor.setCurrentProgram (0);
    editor->getSelectedPad() = 0;
    const std::pair<int, const char*> enginePages[] = { { Editor::Body, "body" }, { Editor::Impact, "impact" }, { Editor::Sub, "sub" }, { Editor::Noise, "noise" } };
    for (const auto& [number, name] : enginePages)
    {
        editor->showPage (number);
        auto& enginePage = dynamic_cast<EnginePage&> (editor->getPage (number));
        const auto wave = enginePage.getSoundView().waveform();
        float peak = 0.0f;
        for (const float x : wave) peak = juce::jmax (peak, std::abs (x));
        check (peak > 0.005f && peak <= 1.0f, (juce::String (name) + ": the picture shows a real sound").toRawUTF8());
        int controls = 0;
        for (auto* c : enginePage.getChildren()) controls += dynamic_cast<ParameterControl*> (c) != nullptr;
        std::cout << "        " << controls << " controls\n";
        picture (*editor, folder.getChildFile (juce::String (name) + ".png"));
    }
    {
        editor->getSelectedPad() = 4;
        editor->showPage (Editor::Sub);
        auto& subPage = dynamic_cast<EnginePage&> (editor->getPage (Editor::Sub));
        auto* frequency = find<juce::Slider> (subPage, "Sub Frequency");
        frequency->setValue (0.5, juce::sendNotificationSync);
        const int index = titan::padParameter (4, titan::pad::SubFrequency);
        check (std::abs (engine.parameters().getNormalised (index) - 0.5) < 1e-6, "a knob changes the selected pad only");
        auto* reset = find<juce::TextButton> (subPage, "Phase Reset");
        const double before = engine.parameters().get (titan::padParameter (4, titan::pad::SubPhaseReset));
        reset->onClick();
        check (engine.parameters().get (titan::padParameter (4, titan::pad::SubPhaseReset)) != before, "switches work");
        find<ValueBar> (subPage, "Sub Waveform")->setValue (3.0, juce::sendNotificationSync);
        check (engine.parameters().get (titan::padParameter (4, titan::pad::SubWave)) > 2.5, "menus work");
        const auto old = subPage.getSoundView().waveform();
        juce::Thread::sleep (150);
        subPage.refresh();
        check (old != subPage.getSoundView().waveform(), "the picture follows the controls");
    }

    // ---------------------------------------------------------------- presets
    {
        editor->showPage (Editor::Presets);
        auto& presets = editor->getPresetsPage();
        const auto press = [&] (const char* name) { find<juce::TextButton> (presets, name)->onClick(); };
        auto* name = find<juce::TextEditor> (presets, "Name");
        const auto mine = juce::String::fromUTF8 ("\xC5\xA0umski grom");
        name->setText (mine);
        press ("SAVE");
        check (presets.getLibrary().findUserPreset (mine.toStdString()) != nullptr, "a sound is saved as a user preset");
        check (processor.currentPresetName() == mine.toStdString(), "the plugin shows the new name");
        engine.parameters().set (index0(), 111.0);
        press ("SAVE");
        titan::TitanPreset p;
        presets.getLibrary().load (*presets.getLibrary().findUserPreset (mine.toStdString()), p);
        check (std::abs (p[index0()] - 111.0) > 1.0, "saving over a preset asks first");
        press ("SAVE");
        presets.getLibrary().load (*presets.getLibrary().findUserPreset (mine.toStdString()), p);
        check (std::abs (p[index0()] - 111.0) < 1e-9, "the second press replaces it");

        juce::MemoryBlock session;
        processor.getStateInformation (session);
        TitanAudioProcessor restored;
        restored.setStateInformation (session.getData(), static_cast<int> (session.getSize()));
        check (restored.currentPresetName() == mine.toStdString(), "the session remembers the preset name");

        name->setText ("Drugo ime");
        press ("RENAME");
        check (presets.getLibrary().findUserPreset ("Drugo ime") != nullptr && presets.getLibrary().findUserPreset (mine.toStdString()) == nullptr, "rename");
        picture (*editor, folder.getChildFile ("presets.png"));
        auto* search = find<juce::TextEditor> (presets, "Search");
        const auto type = [search] (const char* s) { search->setText (s); search->onTextChange(); };   // JUCE reports text changes later
        type ("anvil");
        presets.loadNeighbour (1);
        check (processor.currentPresetName() == "Anvil Choir", "search and next button");
        type ("");
        presets.loadNeighbour (1);
        check (processor.currentPresetName() == "Rusted Hull", "the next button follows the list");
        type ("drugo");
        presets.loadNeighbour (1);
        type ("");
        presets.refresh();
        press ("DELETE");
        check (presets.getLibrary().findUserPreset ("Drugo ime") != nullptr, "deleting asks first");
        press ("DELETE");
        check (presets.getLibrary().findUserPreset ("Drugo ime") == nullptr, "delete");
    }
    processor.presetFolder.deleteRecursively();

    std::cout << (failures == 0 ? "all checks passed\n" : "there were failures\n");
    return failures != 0;
}
