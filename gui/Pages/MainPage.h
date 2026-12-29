// MAIN page: 16 pads and the essential controls of the selected pad and the master section.
#pragma once

#include "Components/PadStrip.h"
#include "Components/ParameterControl.h"

class MainPage final : public juce::Component
{
public:
    MainPage (titan::TitanEngine&, ParameterGateway&, int& selectedPad);
    void refresh();
    void resized() override;

private:
    PadStrip pads;
    std::vector<std::unique_ptr<ParameterControl>> controls;
};
