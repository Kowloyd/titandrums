#include "SoundView.h"

#include "Themes/TitanLook.h"

using namespace titan;

namespace
{
float toDecibels (double gain) { return static_cast<float> (20.0 * std::log10 (juce::jmax (gain, 1.0e-9))); }
float bandFrequency (float position) { return 20.0f * std::pow (900.0f, position); }   // 20 Hz .. 18 kHz
} // namespace

SoundView::SoundView (const TitanEngine& e, int levelParameter, double seconds)
    : source (e), level (levelParameter), baseSeconds (seconds)
{
    setInterceptsMouseClicks (false, false);
}

void SoundView::refresh (int padIndex)
{
    values.clear();
    for (int i = 0; i < glob::Count; ++i)
        values.push_back (source.parameters().get (i));
    for (int i = 0; i < pad::Count; ++i)
        values.push_back (source.parameters().get (padParameter (padIndex, i)));
    if (padIndex == renderedPad && values == renderedValues)
        return;
    const auto now = juce::Time::getMillisecondCounter();
    if (renderedPad >= 0 && now - lastRender < 120)       // a moving knob does not have to redraw every frame
        return;
    lastRender = now;
    renderedPad = padIndex;
    renderedValues = values;
    render (padIndex);
    repaint();
}

void SoundView::render (int padIndex)
{
    std::vector<double> all;
    for (int i = 0; i < kNumParameters; ++i)
        all.push_back (source.parameters().get (i));
    const auto set = [&all] (int index, double v) { all[static_cast<std::size_t> (index)] = v; };
    for (int e = 0; e < fx::Count; ++e)
        set (glob::fxOn (e), 0.0);
    set (glob::MasterGain, 0.0);
    set (glob::SeqEnable, 0.0);
    set (glob::Freeze, 0.0);
    set (padParameter (padIndex, pad::VoiceLevel), 1.0);
    set (padParameter (padIndex, pad::SendDirect), 0.0);
    set (padParameter (padIndex, pad::VoicePan), 0.0);
    // Silence the other engines, including what morph and matrix would add to their levels.
    for (const int other : { int (pad::BodyLevel), int (pad::ImpactLevel), int (pad::SubLevel), int (pad::NoiseLevel) })
        if (other != level)
            set (padParameter (padIndex, other), 0.0);
    for (int i = 0; i < morph::NumIdentities; ++i)
    {
        if (level != pad::SubLevel)   set (glob::morphParam (i, morph::SubLevelTarget), 0.0);
        if (level != pad::NoiseLevel) set (glob::morphParam (i, morph::NoiseLevelTarget), 0.0);
    }
    for (int s = 0; s < matrix::NumSlots; ++s)
    {
        const int destination = juce::roundToInt (all[static_cast<std::size_t> (glob::matrixParam (s, matrix::Destination))]);
        if ((destination == 11 && level != pad::SubLevel) || (destination == 12 && level != pad::NoiseLevel))
            set (glob::matrixParam (s, matrix::Depth), 0.0);
    }

    shownSeconds = baseSeconds;
    const auto padValue = [&] (int p) { return all[static_cast<std::size_t> (padParameter (padIndex, p))]; };
    if (padValue (pad::VoiceReverse) > 0.5)
        shownSeconds += padValue (pad::VoiceReverseBeats) > 0.0 ? padValue (pad::VoiceReverseBeats) * 60.0 / all[glob::Tempo] : padValue (pad::VoiceReverseTime);
    if (level == pad::ImpactLevel)
    {
        if (padValue (pad::ImpactDouble) > 0.0 || juce::roundToInt (padValue (pad::ImpactType)) == 5)
            shownSeconds += padValue (pad::ImpactDoubleTime) * 0.001;
        shownSeconds += (padValue (pad::VoiceStrikes) - 1.0) * padValue (pad::VoiceStrikeTime) * 0.001;
    }
    shownSeconds = juce::jmin (shownSeconds, 8.0);

    preview.parameters().setAll (all);
    preview.prepare ({ sampleRate, 16, 1, false });       // same random seed every time: the picture stands still
    preview.triggerPad (padIndex, 0.85f);
    constexpr int blockSize = 512;
    const int latency = preview.latencySamples(), wanted = static_cast<int> (shownSeconds * sampleRate);
    std::vector<float> left (blockSize), right (blockSize);
    float* channels[2] = { left.data(), right.data() };
    samples.clear();
    while (static_cast<int> (samples.size()) < wanted + latency)
    {
        preview.process (TitanAudioBuffer { channels, 2, blockSize }, {});
        for (std::size_t i = 0; i < blockSize; ++i)
            samples.push_back (0.5f * (left[i] + right[i]));
    }
    samples.erase (samples.begin(), samples.begin() + latency);
    samples.resize (static_cast<std::size_t> (wanted));

    // Energy per band (Goertzel) around the loudest moment.
    const auto loudest = static_cast<int> (std::distance (samples.begin(), std::max_element (samples.begin(), samples.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); })));
    const int length = juce::jmin (16384, wanted), begin = juce::jlimit (0, wanted - length, loudest - length / 4);
    for (int b = 0; b < numBands; ++b)
    {
        const double w = juce::MathConstants<double>::twoPi * bandFrequency (static_cast<float> (b) / (numBands - 1)) / sampleRate, c = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (int i = 0; i < length; ++i)
        {
            const double x = static_cast<double> (i) / length, window = 4.0 * x * (1.0 - x);
            const double s0 = window * samples[static_cast<std::size_t> (begin + i)] + c * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        const double power = juce::jmax (0.0, s1 * s1 + s2 * s2 - c * s1 * s2);
        bands[static_cast<std::size_t> (b)] = toDecibels (std::sqrt (power) * 3.0 / length);
    }
}

void SoundView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    const auto spectrum = area.removeFromRight (area.getWidth() * 2 / 5).toFloat();
    area.removeFromRight (10);
    const auto wave = area.toFloat();
    for (const auto& r : { wave, spectrum })
    {
        g.setColour (juce::Colour (0xff0d0f0f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (TitanLook::edge.withAlpha (0.7f));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    }
    if (samples.empty())
        return;
    g.setFont (juce::Font (juce::FontOptions (11.0f)));

    // --- waveform, scaled to its own peak; the peak is written in the corner
    float peak = 1.0e-5f;
    for (const float x : samples) peak = juce::jmax (peak, std::abs (x));
    const auto plot = wave.reduced (8.0f, 16.0f);
    const double stepSeconds = shownSeconds > 3.0 ? 1.0 : shownSeconds > 0.6 ? 0.25 : shownSeconds > 0.25 ? 0.1 : 0.02;
    for (int k = 0; k * stepSeconds < shownSeconds; ++k)
    {
        const float x = plot.getX() + static_cast<float> (k * stepSeconds / shownSeconds) * plot.getWidth();
        g.setColour (TitanLook::edge.withAlpha (0.45f));
        g.drawVerticalLine (juce::roundToInt (x), wave.getY() + 1.0f, wave.getBottom() - 1.0f);
        g.setColour (TitanLook::metal);
        g.drawText (stepSeconds < 0.1 ? juce::String (juce::roundToInt (k * stepSeconds * 1000.0)) + " ms" : juce::String (k * stepSeconds, 2) + " s",
                    juce::Rectangle<float> (x + 3.0f, wave.getBottom() - 15.0f, 60.0f, 14.0f), juce::Justification::centredLeft, false);
    }
    const int columns = juce::jmax (1, static_cast<int> (plot.getWidth()));
    juce::Path shape;
    std::vector<float> lows;
    const auto yOf = [&] (float v) { return plot.getCentreY() - v / peak * plot.getHeight() * 0.5f; };
    for (int x = 0; x < columns; ++x)
    {
        const auto a = static_cast<std::size_t> (static_cast<double> (x) / columns * static_cast<double> (samples.size()));
        const auto b = juce::jmax (a + 1, static_cast<std::size_t> (static_cast<double> (x + 1) / columns * static_cast<double> (samples.size())));
        const auto [low, high] = std::minmax_element (samples.begin() + static_cast<std::ptrdiff_t> (a), samples.begin() + static_cast<std::ptrdiff_t> (juce::jmin (b, samples.size())));
        const float px = plot.getX() + static_cast<float> (x);
        x == 0 ? shape.startNewSubPath (px, yOf (*high)) : shape.lineTo (px, yOf (*high));
        lows.push_back (*low);
    }
    for (int x = columns; --x >= 0;)
        shape.lineTo (plot.getX() + static_cast<float> (x), yOf (lows[static_cast<std::size_t> (x)]) + 0.8f);
    shape.closeSubPath();
    for (const float w : { 6.0f, 3.0f })
    {
        g.setColour (TitanLook::backlight.withAlpha (0.12f));
        g.strokePath (shape, juce::PathStrokeType (w, juce::PathStrokeType::curved));
    }
    g.setColour (TitanLook::accent);
    g.fillPath (shape);
    g.setColour (TitanLook::metal);
    g.drawText (peak < 2.0e-5f ? juce::String ("silent") : "peak " + juce::String (toDecibels (peak), 1) + " dB", wave.reduced (8.0f, 3.0f).withHeight (14.0f), juce::Justification::centredRight, false);

    // --- spectrum, 72 dB range below its maximum
    const auto view = spectrum.reduced (6.0f, 6.0f).withTrimmedBottom (12.0f);
    for (const int f : { 50, 100, 200, 500, 1000, 2000, 5000, 10000 })
    {
        const float x = view.getX() + std::log (static_cast<float> (f) / 20.0f) / std::log (900.0f) * view.getWidth();
        g.setColour (TitanLook::edge.withAlpha (0.45f));
        g.drawVerticalLine (juce::roundToInt (x), spectrum.getY() + 1.0f, spectrum.getBottom() - 1.0f);
        g.setColour (TitanLook::metal);
        g.drawText (f >= 1000 ? juce::String (f / 1000) + "k" : juce::String (f), juce::Rectangle<float> (x + 2.0f, spectrum.getBottom() - 15.0f, 30.0f, 14.0f), juce::Justification::centredLeft, false);
    }
    const float top = juce::jmax (-110.0f, *std::max_element (bands.begin(), bands.end()));
    juce::Path line;
    for (int b = 0; b < numBands; ++b)
    {
        const float x = view.getX() + view.getWidth() * static_cast<float> (b) / (numBands - 1);
        const float y = view.getBottom() - view.getHeight() * juce::jlimit (0.0f, 1.0f, (bands[static_cast<std::size_t> (b)] - top + 72.0f) / 72.0f);
        b == 0 ? line.startNewSubPath (x, y) : line.lineTo (x, y);
    }
    juce::Path fill (line);
    fill.lineTo (view.getBottomRight());
    fill.lineTo (view.getBottomLeft());
    fill.closeSubPath();
    g.setGradientFill ({ TitanLook::backlight.withAlpha (0.45f), 0.0f, view.getY(), TitanLook::backlight.withAlpha (0.05f), 0.0f, view.getBottom(), false });
    g.fillPath (fill);
    g.setColour (TitanLook::accent);
    g.strokePath (line, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
}
