// Compact control: name on the left, value on the right, light behind the filled part.
// With choices it opens a menu, otherwise it is dragged. A double click restores the default.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class ValueBar final : public juce::Slider
{
public:
    ValueBar();

    void configure (const juce::String& name, double minimum, double maximum, double step, double defaultValue);
    void configureChoices (const juce::String& name, const juce::StringArray& choices, int defaultIndex = 0);
    /** Shows a value without reporting an edit. Ignored while the user drags. */
    void show (double value);

    std::function<void()> onBegin;                        // once before every edit gesture
    std::function<void (double)> onEdit;
    std::function<juce::String (double)> format;          // optional value text

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::StringArray items;
    bool dragging = false;
};
