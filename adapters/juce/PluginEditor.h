// Window frame of the plugin: header, page tabs, status line. The pages live in gui/ and know neither
// the plugin wrapper nor the host; this class is their gateway to host automation.
#pragma once

#include "Pages/EnginePage.h"
#include "Pages/MainPage.h"
#include "Pages/PresetsPage.h"
#include "Pages/SequencerPage.h"
#include "PluginProcessor.h"
#include "Themes/TitanLook.h"

class TitanAudioProcessorEditor final : public juce::AudioProcessorEditor, private ParameterGateway, private PresetGateway, private juce::Timer
{
public:
    explicit TitanAudioProcessorEditor (TitanAudioProcessor&);
    ~TitanAudioProcessorEditor() override;
    void resized() override;

    enum Page { Main, Body, Impact, Sub, Noise, Sequencer, Presets, NumPages };
    void showPage (int);
    juce::Component& getPage (int);
    SequencerPage& getSequencerPage() { return sequencerPage; }
    PresetsPage& getPresetsPage() { return presetsPage; }
    int& getSelectedPad() { return selectedPad; }

private:
    struct Content final : public juce::Component
    {
        std::function<void (juce::Graphics&)> onPaint;
        void paint (juce::Graphics& g) override { onPaint (g); }
    };

    void timerCallback() override;
    void beginChange (int parameterIndex) override;
    void setNormalised (int parameterIndex, double value) override;
    void endChange (int parameterIndex) override;
    void loadPreset (const titan::TitanPreset& p) override { processor.loadPreset (p); }
    titan::TitanPreset currentPreset() const override { return processor.currentPreset(); }
    std::string currentPresetName() const override { return processor.currentPresetName(); }

    TitanAudioProcessor& processor;
    TitanLook look;                         // must outlive all components below
    Content content;
    int selectedPad = 0;                    // shared by all pages
    juce::TextButton presetName, previousPreset { "<" }, nextPreset { ">" };
    juce::TextButton play { "PLAY" }, stop { "STOP" }, fill { "FILL" };
    juce::TextButton tabs[NumPages];
    juce::TextButton patterns[4];
    juce::Label status;
    MainPage mainPage;
    EnginePage bodyPage, impactPage, subPage, noisePage;
    SequencerPage sequencerPage;
    PresetsPage presetsPage;
    int page = Main;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TitanAudioProcessorEditor)
};
