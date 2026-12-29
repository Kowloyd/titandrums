// Shows what the selected engine of a pad really sounds like: waveform and spectrum of a hit that a
// second, private TitanEngine renders whenever a parameter changes. Nothing is approximated.
#pragma once

#include "titan/Engine.h"

#include <juce_gui_basics/juce_gui_basics.h>

class SoundView final : public juce::Component
{
public:
    /** levelParameter: pad::BodyLevel, ImpactLevel, SubLevel or NoiseLevel, the engine to isolate. */
    SoundView (const titan::TitanEngine& source, int levelParameter, double seconds);

    void refresh (int padIndex);            // call from a timer; renders at most eight times per second
    void paint (juce::Graphics&) override;

    const std::vector<float>& waveform() const { return samples; }

private:
    void render (int padIndex);

    static constexpr double sampleRate = 48000.0;
    static constexpr int numBands = 110;
    const titan::TitanEngine& source;
    const int level;
    const double baseSeconds;
    titan::TitanEngine preview;
    std::vector<double> values, renderedValues;
    std::vector<float> samples;
    std::array<float, numBands> bands {};
    int renderedPad = -1;
    double shownSeconds = 1.0;
    juce::uint32 lastRender = 0;
};
