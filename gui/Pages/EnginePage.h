// BODY, IMPACT, SUB and NOISE pages: pads, live picture of the sound and every control of the engine.
#pragma once

#include "Components/PadStrip.h"
#include "Components/ParameterControl.h"
#include "Components/SoundView.h"

class EnginePage final : public juce::Component
{
public:
    enum class Kind { Body, Impact, Sub, Noise };

    EnginePage (titan::TitanEngine&, ParameterGateway&, int& selectedPad, Kind);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    SoundView& getSoundView() { return view; }

private:
    struct Group { juce::String title; std::vector<std::unique_ptr<ParameterControl>> controls; juce::Rectangle<int> bounds; };

    int& selectedPad;
    PadStrip pads;
    SoundView view;
    std::vector<Group> groups;
    int perRow = 9;
};
