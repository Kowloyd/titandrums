#include "TitanLook.h"

TitanLook::TitanLook()
{
    setColour (juce::Slider::textBoxTextColourId, accent);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::buttonColourId, panel);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::outlineColourId, edge);
    setColour (juce::ComboBox::textColourId, accent);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, accent);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
    setColour (juce::PopupMenu::highlightedTextColourId, background);
    setColour (juce::Label::textColourId, metal);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0f1011));
    setColour (juce::TextEditor::textColourId, juce::Colours::white);
    setColour (juce::TextEditor::outlineColourId, edge);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
    setColour (juce::TextEditor::highlightColourId, backlight.withAlpha (0.5f));
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::ScrollBar::thumbColourId, edge.brighter (0.2f));
}

void TitanLook::drawGlow (juce::Graphics& g, juce::Point<float> centre, float radius, float strength)
{
    juce::ColourGradient light (backlight.withAlpha (strength), centre, backlight.withAlpha (0.0f), centre.translated (radius, 0.0f), true);
    light.addColour (0.55, backlight.withAlpha (strength * 0.45f));
    g.setGradientFill (light);
    g.fillEllipse (juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (centre));
}

void TitanLook::drawBackground (juce::Graphics& g, juce::Rectangle<int> bounds, int headerHeight)
{
    const auto area = bounds.toFloat();
    g.setGradientFill ({ background.brighter (0.07f), area.getTopLeft(), background.darker (0.25f), area.getBottomLeft(), false });
    g.fillRect (area);
    g.setGradientFill ({ backlight.withAlpha (0.10f), area.getCentreX(), static_cast<float> (headerHeight), backlight.withAlpha (0.0f),
                         area.getCentreX(), headerHeight + 60.0f, false });
    g.fillRect (area.withTrimmedTop (static_cast<float> (headerHeight)).withHeight (60.0f));
    g.setColour (accent.withAlpha (0.55f));
    g.fillRect (area.withTrimmedTop (static_cast<float> (headerHeight)).withHeight (1.0f));
}

void TitanLook::drawGlowText (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area, float height)
{
    const juce::Font font (juce::FontOptions (height, juce::Font::bold));
    juce::GlyphArrangement glyphs;
    glyphs.addFittedText (font, text, static_cast<float> (area.getX()), static_cast<float> (area.getY()), static_cast<float> (area.getWidth()),
                          static_cast<float> (area.getHeight()), juce::Justification::centredLeft, 1);
    juce::Path path;
    glyphs.createPath (path);
    for (const float width : { 12.0f, 8.0f, 4.0f })
    {
        g.setColour (backlight.withAlpha (0.09f));
        g.strokePath (path, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (accent);
    g.fillPath (path);
}

void TitanLook::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position, float start, float end, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto centre = area.getCentre();
    const float outer = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 6.0f;
    if (outer < 8.0f)
        return;
    const float angle = start + position * (end - start), ring = outer - 2.0f, knob = outer * 0.74f;
    drawGlow (g, centre, outer + 6.0f, slider.isMouseOverOrDragging() ? 0.50f : 0.30f);

    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, ring, ring, 0.0f, start, end, true);
    g.setColour (juce::Colour (0xff0c0d0e));
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    value.addCentredArc (centre.x, centre.y, ring, ring, 0.0f, start, angle, true);
    for (const float w : { 11.0f, 7.0f })
    {
        g.setColour (backlight.withAlpha (0.20f));
        g.strokePath (value, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (accent);
    g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Black cap with a matte metal rim, lit from above.
    const auto cap = juce::Rectangle<float> (2.0f * knob, 2.0f * knob).withCentre (centre);
    g.setGradientFill ({ juce::Colour (0xff6d6f72), cap.getTopLeft(), juce::Colour (0xff1a1b1c), cap.getBottomRight(), false });
    g.fillEllipse (cap);
    g.setGradientFill ({ juce::Colour (0xff2b2c2e), cap.getTopLeft(), juce::Colour (0xff070808), cap.getBottomRight(), false });
    g.fillEllipse (cap.reduced (2.0f));
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.75f, -knob + 5.0f, 3.5f, knob * 0.42f, 1.5f);
    g.setColour (accent);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void TitanLook::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&, bool highlighted, bool down)
{
    const auto area = button.getLocalBounds().toFloat();
    const auto face = area.reduced (5.0f);
    const bool lit = button.getToggleState() || down;
    if (lit)
        for (float spread = 5.0f; spread > 0.0f; spread -= 1.0f)
        {
            g.setColour (backlight.withAlpha (0.13f));
            g.fillRoundedRectangle (face.expanded (spread), 5.0f + spread);
        }
    if (lit)
        g.setGradientFill ({ accent, face.getCentreX(), face.getY(), backlight.interpolatedWith (accent, 0.55f), face.getCentreX(), face.getBottom(), false });
    else
        g.setGradientFill ({ panel.brighter (highlighted ? 0.18f : 0.06f), face.getCentreX(), face.getY(), panel.darker (0.2f), face.getCentreX(), face.getBottom(), false });
    g.fillRoundedRectangle (face, 5.0f);
    g.setColour (lit ? accent : highlighted ? metal : edge);
    g.drawRoundedRectangle (face, 5.0f, 1.0f);
}

void TitanLook::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool down)
{
    g.setFont (juce::Font (juce::FontOptions (juce::jmin (15.0f, button.getHeight() * 0.42f), juce::Font::bold)));
    g.setColour ((button.getToggleState() || down ? background : accent).withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.35f));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (6, 2), juce::Justification::centred, 2);
}
