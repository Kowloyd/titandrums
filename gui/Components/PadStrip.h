// The 16 pads in one row: selects the pad that a page edits and plays it.
#pragma once

#include "titan/Engine.h"

#include <juce_gui_basics/juce_gui_basics.h>

class PadStrip final : public juce::Component
{
public:
    PadStrip (titan::TitanEngine& e, int& selected) : engine (e), selectedPad (selected)
    {
        for (int i = 0; i < titan::kNumPads; ++i)
        {
            pads[i].setTriggeredOnMouseDown (true);
            pads[i].onClick = [this, i] { selectedPad = i; engine.triggerPad (i, 0.9f); refresh(); };
            addAndMakeVisible (pads[i]);
        }
    }
    void refresh()
    {
        for (int i = 0; i < titan::kNumPads; ++i)
        {
            pads[i].setButtonText (juce::String (i + 1) + "  " + juce::String (engine.padName (i)));
            pads[i].setToggleState (i == selectedPad, juce::dontSendNotification);
        }
    }
    void setRows (int n) { rows = n; resized(); }
    void resized() override
    {
        const int columns = titan::kNumPads / rows, width = getWidth() / columns, height = getHeight() / rows;
        for (int i = 0; i < titan::kNumPads; ++i)
            pads[i].setBounds ((i % columns) * width, (i / columns) * height, width, height);
    }

private:
    titan::TitanEngine& engine;
    int& selectedPad;
    int rows = 1;
    juce::TextButton pads[titan::kNumPads];
};
