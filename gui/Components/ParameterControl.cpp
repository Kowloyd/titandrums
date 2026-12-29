#include "ParameterControl.h"

#include "Themes/TitanLook.h"

using namespace titan;

ParameterControl::ParameterControl (TitanEngine& e, ParameterGateway& g, int p, const int* selectedPad)
    : engine (e), gateway (g), parameter (p), pad (selectedPad)
{
    const auto& d = definition();
    auto name = juce::String (d.name);
    if (pad != nullptr)
        name = name.fromFirstOccurrenceOf (" ", false, false).fromFirstOccurrenceOf (" ", false, false);   // drops "Pad 1 "
    setName (name);

    if (d.type == ParameterType::Choice)
    {
        juce::StringArray items;
        for (const auto& c : d.choices) items.add (c);
        menu.configureChoices (juce::String(), items);
        menu.setTitle (name);
        menu.onEdit = [this] (double v) { change (definition().toNormalised (v)); };
        addAndMakeVisible (menu);
    }
    else if (d.type == ParameterType::Boolean)
    {
        button.setTitle (name);
        button.onClick = [this] { change (engine.parameters().get (coreIndex()) > 0.5 ? 0.0 : 1.0); };
        addAndMakeVisible (button);
    }
    else
    {
        knob.setTitle (name);
        knob.setRange (0.0, 1.0);
        knob.setScrollWheelEnabled (false);
        knob.setDoubleClickReturnValue (true, d.toNormalised (d.defaultValue));
        // One gesture for the whole drag, so that the host records it as one piece of automation.
        knob.onDragStart = [this] { gestureIndex = coreIndex(); gateway.beginChange (gestureIndex); };
        knob.onDragEnd = [this] { gateway.endChange (gestureIndex); gestureIndex = -1; };
        knob.onValueChange = [this]
        {
            if (gestureIndex >= 0) gateway.setNormalised (gestureIndex, knob.getValue());
            else change (knob.getValue());
            repaint();
        };
        addAndMakeVisible (knob);
    }
    refresh();
}

int ParameterControl::coreIndex() const { return pad != nullptr ? padParameter (*pad, parameter) : globalParameter (parameter); }

void ParameterControl::change (double normalised)
{
    const int index = coreIndex();
    gateway.beginChange (index);
    gateway.setNormalised (index, normalised);
    gateway.endChange (index);
    refresh();
}

void ParameterControl::refresh()
{
    const double value = engine.parameters().get (coreIndex());
    if (std::abs (value - shown) < 1.0e-12)
        return;
    shown = value;
    if (gestureIndex < 0)
        knob.setValue (definition().toNormalised (value), juce::dontSendNotification);
    menu.show (value);
    button.setToggleState (value > 0.5, juce::dontSendNotification);
    button.setButtonText (value > 0.5 ? "ON" : "OFF");
    repaint();
}

void ParameterControl::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.setColour (TitanLook::metal);
    g.drawFittedText (getName(), area.removeFromTop (16), juce::Justification::centred, 1, 0.75f);
    if (knob.isVisible())
    {
        g.setColour (juce::Colours::white);
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        g.drawText (juce::String (definition().toText (engine.parameters().get (coreIndex()))), area.removeFromBottom (16), juce::Justification::centred, false);
    }
}

void ParameterControl::resized()
{
    auto area = getLocalBounds().withTrimmedTop (16);
    knob.setBounds (area.withTrimmedBottom (14));
    menu.setBounds (area.withSizeKeepingCentre (area.getWidth() - 4, 26));
    button.setBounds (area.withSizeKeepingCentre (juce::jmin (76, area.getWidth()), 38));
}
