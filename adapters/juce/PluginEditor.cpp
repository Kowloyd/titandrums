#include "PluginEditor.h"

namespace
{
constexpr int designWidth = 1200, designHeight = 800;
constexpr const char* tabNames[] = { "MAIN", "BODY", "IMPACT", "SUB", "NOISE", "SEQUENCER", "PRESETS" };

std::filesystem::path toPath (const juce::File& file)
{
   #if JUCE_WINDOWS
    return std::filesystem::path (file.getFullPathName().toWideCharPointer());
   #else
    return std::filesystem::path (file.getFullPathName().toStdString());
   #endif
}
} // namespace

TitanAudioProcessorEditor::TitanAudioProcessorEditor (TitanAudioProcessor& p)
    : AudioProcessorEditor (p), processor (p),
      mainPage (p.getEngine(), *this, selectedPad),
      bodyPage (p.getEngine(), *this, selectedPad, EnginePage::Kind::Body),
      impactPage (p.getEngine(), *this, selectedPad, EnginePage::Kind::Impact),
      subPage (p.getEngine(), *this, selectedPad, EnginePage::Kind::Sub),
      noisePage (p.getEngine(), *this, selectedPad, EnginePage::Kind::Noise),
      sequencerPage (p.getEngine(), *this),
      presetsPage (*this, toPath (p.presetFolder))
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    content.onPaint = [this] (juce::Graphics& g)
    {
        TitanLook::drawBackground (g, content.getLocalBounds(), 58);
        TitanLook::drawGlowText (g, "TITAN DRUMS", { 20, 12, 220, 36 }, 24.0f);
    };

    static_assert (std::size (tabNames) == NumPages);
    presetName.onClick = [this] { showPage (Presets); };
    previousPreset.onClick = [this] { presetsPage.loadNeighbour (-1); };
    nextPreset.onClick = [this] { presetsPage.loadNeighbour (1); };

    play.onClick = [this] { processor.getEngine().play(); };
    stop.onClick = [this] { processor.getEngine().stop(); };
    fill.onClick = [this] { processor.getEngine().triggerFill(); };
    for (auto* b : { &play, &stop, &fill, &presetName, &previousPreset, &nextPreset })
        content.addAndMakeVisible (b);
    for (int i = 0; i < 4; ++i)
    {
        patterns[i].setButtonText (juce::String::charToString (static_cast<juce::juce_wchar> ('A' + i)));
        patterns[i].onClick = [this, i]                   // A-D of the bank that is playing
        {
            const int bank = processor.getEngine().telemetry().currentPattern / titan::kSlotsPerBank;
            sequencerPage.getModel().choosePattern (bank * titan::kSlotsPerBank + i);
        };
        content.addAndMakeVisible (patterns[i]);
    }
    for (int i = 0; i < NumPages; ++i)
    {
        tabs[i].setButtonText (tabNames[i]);
        tabs[i].onClick = [this, i] { showPage (i); };
        content.addAndMakeVisible (tabs[i]);
        content.addChildComponent (getPage (i));
    }
    content.addAndMakeVisible (status);

    showPage (Main);
    setResizable (true, true);
    setResizeLimits (designWidth * 3 / 4, designHeight * 3 / 4, designWidth * 3 / 2, designHeight * 3 / 2);
    if (auto* limits = getConstrainer())
        limits->setFixedAspectRatio (static_cast<double> (designWidth) / designHeight);
    setSize (designWidth, designHeight);
    startTimerHz (30);
}

TitanAudioProcessorEditor::~TitanAudioProcessorEditor() { setLookAndFeel (nullptr); }

juce::Component& TitanAudioProcessorEditor::getPage (int index)
{
    juce::Component* const pages[] = { &mainPage, &bodyPage, &impactPage, &subPage, &noisePage, &sequencerPage, &presetsPage };
    static_assert (std::size (pages) == NumPages);
    return *pages[index];
}

void TitanAudioProcessorEditor::showPage (int index)
{
    page = index;
    for (int i = 0; i < NumPages; ++i)
    {
        getPage (i).setVisible (i == index);
        tabs[i].setToggleState (i == index, juce::dontSendNotification);
    }
    timerCallback();
}

// Changes go through the host parameter when there is one, so that automation gets recorded.
void TitanAudioProcessorEditor::beginChange (int index) { if (auto* p = processor.hostParameterFor (index)) p->beginChangeGesture(); }
void TitanAudioProcessorEditor::endChange (int index)   { if (auto* p = processor.hostParameterFor (index)) p->endChangeGesture(); }
void TitanAudioProcessorEditor::setNormalised (int index, double value)
{
    if (auto* p = processor.hostParameterFor (index))
        p->setValueNotifyingHost (static_cast<float> (value));
    else
        processor.getEngine().parameters().setNormalised (index, value);
}

void TitanAudioProcessorEditor::timerCallback()
{
    // The editor only reads lock-free snapshots and its own copies, never objects of the audio thread.
    switch (page)                           // hidden pages cost nothing
    {
        case Main:      mainPage.refresh(); break;
        case Body:      bodyPage.refresh(); break;
        case Impact:    impactPage.refresh(); break;
        case Sub:       subPage.refresh(); break;
        case Noise:     noisePage.refresh(); break;
        case Sequencer: sequencerPage.refresh(); break;
        case Presets:   presetsPage.refresh(); break;
        default: break;
    }
    presetName.setButtonText (juce::String::fromUTF8 (processor.currentPresetName().c_str()));

    const auto t = processor.getEngine().telemetry();
    for (int i = 0; i < 4; ++i)
        patterns[i].setToggleState (t.currentPattern % titan::kSlotsPerBank == i, juce::dontSendNotification);
    play.setToggleState (t.isPlaying, juce::dontSendNotification);
    status.setText ("PATTERN " + juce::String (t.currentPattern / 4 + 1) + juce::String::charToString (static_cast<juce::juce_wchar> ('A' + t.currentPattern % 4))
                        + "    STEP " + juce::String (t.currentStep + 1).paddedLeft ('0', 2)
                        + "    " + juce::String (t.tempoBpm, 1) + " BPM    VOICES " + juce::String (t.activeVoices)
                        + "    CPU " + juce::String (100.0f * t.cpuLoad, 1) + " %    PEAK "
                        + juce::String (juce::Decibels::gainToDecibels (juce::jmax (t.peakLeft, t.peakRight)), 1) + " dB",
                    juce::dontSendNotification);
}

void TitanAudioProcessorEditor::resized()
{
    // Everything is laid out once at 1200 x 800 and scaled as a whole (75 - 150 %).
    const float scale = juce::jmin (getWidth() / static_cast<float> (designWidth), getHeight() / static_cast<float> (designHeight));
    content.setBounds (0, 0, designWidth, designHeight);
    content.setTransform (juce::AffineTransform::scale (scale));

    auto area = content.getLocalBounds().reduced (20, 12);
    auto top = area.removeFromTop (36);
    top.removeFromLeft (230);
    previousPreset.setBounds (top.removeFromLeft (40));
    presetName.setBounds (top.removeFromLeft (260));
    nextPreset.setBounds (top.removeFromLeft (40));
    top.removeFromLeft (24);
    for (auto* b : { &play, &stop, &fill })
        b->setBounds (top.removeFromLeft (76));
    for (int i = 3; i >= 0; --i)
        patterns[i].setBounds (top.removeFromRight (48));
    area.removeFromTop (14);
    auto tabRow = area.removeFromTop (34).expanded (5, 0);
    for (auto& tab : tabs)
        tab.setBounds (tabRow.removeFromLeft (110));
    area.removeFromTop (4);
    status.setBounds (area.removeFromBottom (18));
    area.removeFromBottom (4);
    for (int i = 0; i < NumPages; ++i)
        getPage (i).setBounds (area);
}
