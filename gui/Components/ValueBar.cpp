#include "ValueBar.h"

#include "Themes/TitanLook.h"

ValueBar::ValueBar() : Slider (juce::Slider::LinearBar, juce::Slider::NoTextBox)
{
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    setScrollWheelEnabled (false);                        // the wheel must not change values by accident
    onDragStart = [this] { dragging = true; if (onBegin) onBegin(); };
    onDragEnd = [this] { dragging = false; };
    onValueChange = [this]
    {
        if (! dragging && onBegin) onBegin();
        if (onEdit) onEdit (getValue());
    };
}

void ValueBar::configure (const juce::String& name, double minimum, double maximum, double step, double defaultValue)
{
    items.clear();
    format = nullptr;
    setName (name);
    setTitle (name);
    setRange (minimum, maximum, step);
    setDoubleClickReturnValue (true, defaultValue);
    setValue (defaultValue, juce::dontSendNotification);
    repaint();
}

void ValueBar::configureChoices (const juce::String& name, const juce::StringArray& choices, int defaultIndex)
{
    configure (name, 0.0, juce::jmax (1, choices.size() - 1), 1.0, defaultIndex);
    setDoubleClickReturnValue (false, 0.0);
    items = choices;
}

void ValueBar::show (double value)
{
    if (! dragging)
        setValue (value, juce::dontSendNotification);
}

void ValueBar::mouseDown (const juce::MouseEvent& e)
{
    if (items.isEmpty())
    {
        Slider::mouseDown (e);
        return;
    }
    if (! isEnabled())
        return;
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    for (int i = 0; i < items.size(); ++i)
        menu.addItem (i + 1, items[i], true, juce::roundToInt (getValue()) == i);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                        [safe = juce::Component::SafePointer<ValueBar> (this)] (int result)
                        {
                            if (safe != nullptr && result > 0)
                                safe->setValue (result - 1, juce::sendNotificationSync);
                        });
}

void ValueBar::mouseDrag (const juce::MouseEvent& e) { if (items.isEmpty()) Slider::mouseDrag (e); }
void ValueBar::mouseUp (const juce::MouseEvent& e)   { if (items.isEmpty()) Slider::mouseUp (e); }

void ValueBar::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.5f, 1.5f);
    const float alpha = isEnabled() ? 1.0f : 0.35f;
    g.setColour (juce::Colour (0xff0f1011).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (area, 3.0f);

    if (items.isEmpty())
    {
        // Bipolar ranges fill from the centre.
        const double low = getMinimum(), high = getMaximum(), range = juce::jmax (1.0e-9, high - low);
        const bool bipolar = low < 0.0 && high > 0.0;
        const float from = bipolar ? static_cast<float> (-low / range) : 0.0f, to = static_cast<float> ((getValue() - low) / range);
        const auto fill = area.withX (area.getX() + area.getWidth() * juce::jmin (from, to)).withWidth (area.getWidth() * std::abs (to - from));
        g.setColour (TitanLook::backlight.withAlpha ((isMouseOverOrDragging() ? 0.42f : 0.28f) * alpha));
        g.fillRoundedRectangle (fill, 3.0f);
        g.setColour (TitanLook::accent.withAlpha (alpha));
        g.fillRect (area.getX() + (area.getWidth() - 2.0f) * to, area.getY(), 2.0f, area.getHeight());
    }
    g.setColour ((isMouseOverOrDragging() ? TitanLook::metal : TitanLook::edge).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (area, 3.0f, 1.0f);

    const auto text = items.isEmpty() ? (format ? format (getValue()) : juce::String (getValue(), getInterval() >= 1.0 ? 0 : 2))
                                      : items[juce::jlimit (0, items.size() - 1, juce::roundToInt (getValue()))];
    auto labels = getLocalBounds().reduced (7, 0);
    g.setFont (juce::Font (juce::FontOptions (12.5f)));
    g.setColour (juce::Colours::white.withAlpha (alpha));
    const int width = juce::jmin (labels.getWidth() * 2 / 3, juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text)) + 4);
    if (! items.isEmpty())
    {
        auto arrow = labels.removeFromRight (9).toFloat().withSizeKeepingCentre (7.0f, 4.0f);
        juce::Path p;
        p.addTriangle (arrow.getTopLeft(), arrow.getTopRight(), { arrow.getCentreX(), arrow.getBottom() });
        g.setColour (TitanLook::accent.withAlpha (alpha));
        g.fillPath (p);
        labels.removeFromRight (4);
        g.setColour (juce::Colours::white.withAlpha (alpha));
    }
    g.drawText (text, labels.removeFromRight (width), juce::Justification::centredRight, true);
    g.setColour (TitanLook::metal.brighter (0.2f).withMultipliedAlpha (alpha));
    g.drawText (getName(), labels, juce::Justification::centredLeft, true);
}
