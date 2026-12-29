// 16 lanes x 64 steps with playhead, velocity, probability, ratchet, accent and lock display.
//
//   click an empty step          add it (keep dragging sideways to paint)
//   click a step                 select it; drag up or down to change its velocity
//   click the selected step      remove it
//   right click                  remove (drag to erase)
#pragma once

#include "PatternModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

class StepGrid final : public juce::Component
{
public:
    static constexpr int NameWidth = 196, RulerHeight = 16;

    explicit StepGrid (PatternModel& m) : model (m) {}

    void setPlayhead (const std::array<int, titan::kNumLanes>& steps);   // -1 hides it
    juce::Rectangle<int> cellBounds (int lane, int step) const;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    enum class Gesture { None, Paint, Erase, Velocity };

    juce::Rectangle<int> rowBounds (int lane) const;
    bool hitTestCell (juce::Point<int>, int& lane, int& step) const;
    void paintRowHeader (juce::Graphics&, int lane) const;
    void paintCell (juce::Graphics&, int lane, int step) const;
    void clickHeader (int lane, juce::Point<int>);

    PatternModel& model;
    std::array<int, titan::kNumLanes> playhead = [] { std::array<int, titan::kNumLanes> a; a.fill (-1); return a; }();
    Gesture gesture = Gesture::None;
    bool  removeOnRelease = false, velocityChanged = false;
    float startVelocity = 0.8f;
    int   gestureLane = 0, gestureStep = 0;
};
