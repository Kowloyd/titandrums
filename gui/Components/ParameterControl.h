// One engine parameter as a knob, menu or switch, chosen by the parameter's type.
#pragma once

#include "ParameterGateway.h"
#include "ValueBar.h"
#include "titan/Engine.h"

class ParameterControl final : public juce::Component
{
public:
    /** parameter: a pad:: number when selectedPad is given (read on every access), otherwise a glob:: number. */
    ParameterControl (titan::TitanEngine&, ParameterGateway&, int parameter, const int* selectedPad);

    int  coreIndex() const;
    void refresh();                         // from the engine, call from a timer
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    const titan::TitanParameter& definition() const { return titan::ParameterRegistry::get()[coreIndex()]; }
    void change (double normalised);        // a complete gesture

    titan::TitanEngine& engine;
    ParameterGateway& gateway;
    const int parameter;
    const int* const pad;
    int gestureIndex = -1;                  // the pad may change while a knob is held
    double shown = -1.0;
    juce::Slider knob { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    ValueBar menu;
    juce::TextButton button;
};
