// The visual identity of TITAN DRUMS: anthracite, matte metal, black knobs, turquoise indicators
// with a green-turquoise backlight. Every page takes its colours and controls from here.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class TitanLook final : public juce::LookAndFeel_V4
{
public:
    static inline const juce::Colour background { 0xff191a1c }, panel { 0xff26282a }, edge { 0xff43464a }, metal { 0xff9fa8a8 },
                                     accent { 0xff5ff0d4 }, backlight { 0xff12c9a6 };
    // Cream variant: accent 0xfff6eedc, backlight 0xffffd675, metal 0xffa9a69e

    TitanLook();

    static void drawBackground (juce::Graphics&, juce::Rectangle<int> bounds, int headerHeight);
    /** Text with light behind it. */
    static void drawGlowText (juce::Graphics&, const juce::String&, juce::Rectangle<int>, float height);

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float position, float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

private:
    static void drawGlow (juce::Graphics&, juce::Point<float> centre, float radius, float strength);
};
