#include "StepGrid.h"

#include "Themes/TitanLook.h"

using namespace titan;

juce::Rectangle<int> StepGrid::rowBounds (int lane) const
{
    const int height = getHeight() - RulerHeight;
    const int top = RulerHeight + lane * height / kNumLanes, bottom = RulerHeight + (lane + 1) * height / kNumLanes;
    return { 0, top, getWidth(), bottom - top };
}

juce::Rectangle<int> StepGrid::cellBounds (int lane, int step) const
{
    const auto row = rowBounds (lane);
    const int width = getWidth() - NameWidth;
    const int left = NameWidth + step * width / kMaxSteps, right = NameWidth + (step + 1) * width / kMaxSteps;
    return { left, row.getY(), right - left, row.getHeight() };
}

bool StepGrid::hitTestCell (juce::Point<int> p, int& lane, int& step) const
{
    if (p.x < NameWidth || p.x >= getWidth() || p.y < RulerHeight || p.y >= getHeight())
        return false;
    lane = juce::jlimit (0, kNumLanes - 1, (p.y - RulerHeight) * kNumLanes / (getHeight() - RulerHeight));
    step = juce::jlimit (0, kMaxSteps - 1, (p.x - NameWidth) * kMaxSteps / (getWidth() - NameWidth));
    return true;
}

void StepGrid::setPlayhead (const std::array<int, kNumLanes>& steps)
{
    for (int lane = 0; lane < kNumLanes; ++lane)          // only the cells that changed are drawn again
    {
        auto& old = playhead[static_cast<std::size_t> (lane)];
        const int now = steps[static_cast<std::size_t> (lane)];
        if (old == now)
            continue;
        if (old >= 0) repaint (cellBounds (lane, old));
        if (now >= 0) repaint (cellBounds (lane, now));
        old = now;
    }
}

void StepGrid::paint (juce::Graphics& g)
{
    const auto clip = g.getClipBounds();
    if (clip.getY() < RulerHeight)
    {
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        for (int step = 0; step < kMaxSteps; step += 4)
        {
            g.setColour (step % 16 == 0 ? TitanLook::accent : TitanLook::metal);
            g.drawText (step % 16 == 0 ? "BAR " + juce::String (step / 16 + 1) : juce::String (step + 1),
                        cellBounds (0, step).withY (0).withHeight (RulerHeight).withWidth (60), juce::Justification::centredLeft, false);
        }
    }
    for (int lane = 0; lane < kNumLanes; ++lane)
    {
        if (! clip.intersects (rowBounds (lane)))
            continue;
        if (clip.getX() < NameWidth)
            paintRowHeader (g, lane);
        for (int step = 0; step < kMaxSteps; ++step)
            if (clip.intersects (cellBounds (lane, step)))
                paintCell (g, lane, step);
    }
}

void StepGrid::paintRowHeader (juce::Graphics& g, int lane) const
{
    const auto& s = model.pattern().lanes[static_cast<std::size_t> (lane)].settings;
    auto area = rowBounds (lane).withWidth (NameWidth - 6).reduced (0, 1);
    const bool selected = lane == model.lane();
    g.setColour (selected ? TitanLook::backlight.withAlpha (0.22f) : TitanLook::panel.withAlpha (0.7f));
    g.fillRoundedRectangle (area.toFloat(), 3.0f);
    if (selected)
    {
        g.setColour (TitanLook::accent);
        g.fillRect (area.withWidth (2));
    }
    const auto box = [&] (const char* letter, bool on)
    {
        const auto b = area.removeFromRight (20).reduced (2, 2).toFloat();
        g.setColour (on ? TitanLook::accent : juce::Colour (0xff141516));
        g.fillRoundedRectangle (b, 2.5f);
        g.setColour (on ? TitanLook::background : TitanLook::metal);
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.drawText (letter, b, juce::Justification::centred, false);
    };
    box ("S", s.solo);
    box ("M", s.mute);
    g.setFont (juce::Font (juce::FontOptions (12.5f)));
    g.setColour (s.mute ? TitanLook::metal.darker (0.6f) : selected ? TitanLook::accent : juce::Colours::white.withAlpha (0.88f));
    g.drawFittedText (juce::String (lane + 1).paddedLeft (' ', 2) + "  " + juce::String (model.engine.padName (s.pad)),
                      area.withTrimmedLeft (8), juce::Justification::centredLeft, 1, 0.8f);
}

void StepGrid::paintCell (juce::Graphics& g, int lane, int step) const
{
    const auto& data = model.pattern().lanes[static_cast<std::size_t> (lane)];
    const auto& s = data.steps[static_cast<std::size_t> (step)];
    const bool playable = step < model.laneLength (lane);
    const float dim = ! playable ? 0.25f : data.settings.mute ? 0.4f : 1.0f;
    const auto cell = cellBounds (lane, step).toFloat().reduced (1.0f);

    // Beats alternate in brightness, so the eye finds a step without counting.
    g.setColour (((step / 4) % 2 == 0 ? juce::Colour (0xff323538) : juce::Colour (0xff27292c)).withMultipliedAlpha (playable ? 1.0f : 0.4f));
    g.fillRoundedRectangle (cell, 2.0f);

    if (s.enabled)
    {
        // height: velocity, light: probability
        const float light = (0.3f + 0.7f * s.probability) * dim;
        const auto fill = cell.withTop (cell.getBottom() - juce::jmax (3.0f, cell.getHeight() * s.velocity));
        g.setColour (TitanLook::backlight.withAlpha (0.35f * light));
        g.fillRoundedRectangle (cell, 2.0f);
        g.setColour (TitanLook::accent.withMultipliedAlpha (light));
        g.fillRoundedRectangle (fill, 2.0f);
        if (s.ratchets > 1)                               // cuts: number of hits
        {
            g.setColour (TitanLook::background);
            for (int r = 1; r < s.ratchets; ++r)
                g.fillRect (cell.getX() + cell.getWidth() * static_cast<float> (r) / s.ratchets - 0.5f, fill.getY(), 1.0f, fill.getHeight());
        }
        if (s.probability < 0.995f)                       // bar: chance
        {
            const auto bar = cell.withTop (cell.getBottom() - 3.0f);
            g.setColour (TitanLook::background.withAlpha (0.85f));
            g.fillRect (bar);
            g.setColour (juce::Colours::white.withAlpha (dim));
            g.fillRect (bar.reduced (0.0f, 0.75f).withWidth (bar.getWidth() * s.probability));
        }
        if (s.accent)
        {
            g.setColour (juce::Colours::white.withAlpha (dim));
            g.fillRect (cell.withHeight (2.0f));
        }
    }
    const bool locked = s.lockMask != 0 || std::any_of (s.genericLocks.begin(), s.genericLocks.end(), [] (const auto& l) { return l.padParameter >= 0; });
    if (locked)                                           // dot: parameter locks
    {
        const auto dot = juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ cell.getCentreX(), cell.getY() + 5.5f });
        g.setColour (TitanLook::background.withAlpha (dim));
        g.fillEllipse (dot.expanded (1.0f));
        g.setColour (juce::Colours::white.withAlpha (dim));
        g.fillEllipse (dot);
    }
    if (playhead[static_cast<std::size_t> (lane)] == step)
    {
        g.setColour (juce::Colours::white.withAlpha (s.enabled ? 0.55f : 0.22f));
        g.fillRoundedRectangle (cell, 2.0f);
    }
    if (lane == model.lane() && step == model.step())
    {
        g.setColour (juce::Colours::white);
        g.drawRoundedRectangle (cell, 2.0f, 1.5f);
    }
}

void StepGrid::clickHeader (int lane, juce::Point<int> p)
{
    model.select (lane, model.step());
    const int fromRight = NameWidth - 6 - p.x;
    if (fromRight >= 0 && fromRight < 40)
    {
        const bool solo = fromRight < 20;
        model.beginGesture();
        model.editLane (lane, [solo] (LaneSettings& s) { (solo ? s.solo : s.mute) = ! (solo ? s.solo : s.mute); });
    }
    else
        model.engine.triggerPad (model.selectedLaneData().settings.pad, 0.9f);
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    gesture = Gesture::None;
    removeOnRelease = velocityChanged = false;
    int lane = 0, step = 0;
    if (! hitTestCell (e.getPosition(), lane, step))
    {
        if (e.x < NameWidth && e.y >= RulerHeight)
            clickHeader (juce::jlimit (0, kNumLanes - 1, (e.y - RulerHeight) * kNumLanes / (getHeight() - RulerHeight)), e.getPosition());
        return;
    }
    const bool wasSelected = lane == model.lane() && step == model.step();
    const auto before = model.pattern().lanes[static_cast<std::size_t> (lane)].steps[static_cast<std::size_t> (step)];
    gestureLane = lane;
    gestureStep = step;
    if (before.enabled && ! e.mods.isPopupMenu())
    {
        gesture = Gesture::Velocity;                      // nothing has changed yet, so there is nothing to undo
        startVelocity = before.velocity;
        removeOnRelease = wasSelected;
        model.select (lane, step);
        return;
    }
    model.beginGesture();
    if (e.mods.isPopupMenu())
    {
        gesture = Gesture::Erase;
        model.editStep (lane, step, [] (Step& s) { s = Step {}; });
    }
    else
    {
        gesture = Gesture::Paint;
        model.editStep (lane, step, [] (Step& s) { s.enabled = true; });
    }
    model.select (lane, step);
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (gesture == Gesture::Velocity)
    {
        if (! velocityChanged)
        {
            if (std::abs (e.getDistanceFromDragStartY()) < 3)
                return;
            model.beginGesture();
            velocityChanged = true;
        }
        removeOnRelease = false;
        const float velocity = juce::jlimit (0.02f, 1.0f, startVelocity - static_cast<float> (e.getDistanceFromDragStartY()) / 90.0f);
        model.editStep (gestureLane, gestureStep, [velocity] (Step& s) { s.velocity = velocity; });
        return;
    }
    int lane = 0, step = 0;
    if (gesture == Gesture::None || ! hitTestCell (e.getPosition(), lane, step) || lane != gestureLane || step == gestureStep)
        return;
    // A fast drag skips cells: fill everything in between.
    const int direction = step > gestureStep ? 1 : -1;
    while (gestureStep != step)
    {
        gestureStep += direction;
        const bool enable = gesture == Gesture::Paint;
        model.editStep (lane, gestureStep, [enable] (Step& s) { if (enable) s.enabled = true; else s = Step {}; });
    }
}

void StepGrid::mouseUp (const juce::MouseEvent&)
{
    if (removeOnRelease)
    {
        model.beginGesture();
        model.editStep (gestureLane, gestureStep, [] (Step& s) { s = Step {}; });
    }
    removeOnRelease = false;
    gesture = Gesture::None;
}
