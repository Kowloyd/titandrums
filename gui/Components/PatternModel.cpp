#include "PatternModel.h"

#include <algorithm>

using namespace titan;

PatternModel::PatternModel (TitanEngine& e) : engine (e)
{
    index = engine.telemetry().currentPattern;
    engine.copyPattern (index, *current);
    seenRevision = engine.sequencerRevision();
    seenPreset = engine.presetRevision();
}

int PatternModel::laneLength (int laneIndex) const
{
    const int own = current->lanes[static_cast<std::size_t> (laneIndex)].settings.length;
    return std::clamp (own > 0 ? own : current->settings.length, 1, kMaxSteps);
}

void PatternModel::changed()
{
    seenRevision = engine.sequencerRevision();            // own edits need no reload
    if (onChange) onChange();
}

void PatternModel::followPattern (int patternIndex)
{
    patternIndex = std::clamp (patternIndex, 0, kNumPatterns - 1);
    if (patternIndex == index)
        return;
    index = patternIndex;
    engine.copyPattern (index, *current);
    changed();
}

void PatternModel::choosePattern (int patternIndex)
{
    engine.selectPattern (patternIndex);
    followPattern (patternIndex);
}

void PatternModel::select (int laneIndex, int stepIndex)
{
    selectedLane = std::clamp (laneIndex, 0, kNumLanes - 1);
    selectedStep = std::clamp (stepIndex, 0, kMaxSteps - 1);
    if (onChange) onChange();
}

void PatternModel::beginGesture()
{
    constexpr std::size_t maximum = 64;
    if (history.size() == maximum)
        history.erase (history.begin());
    history.push_back ({ index, std::make_unique<Pattern> (*current) });
}

void PatternModel::editStep (int laneIndex, int stepIndex, const std::function<void (Step&)>& change)
{
    auto& step = current->lanes[static_cast<std::size_t> (laneIndex)].steps[static_cast<std::size_t> (stepIndex)];
    change (step);
    engine.setStep (index, laneIndex, stepIndex, step);
    changed();
}

void PatternModel::editLane (int laneIndex, const std::function<void (LaneSettings&)>& change)
{
    auto& settings = current->lanes[static_cast<std::size_t> (laneIndex)].settings;
    change (settings);
    engine.setLaneSettings (index, laneIndex, settings);
    changed();
}

void PatternModel::editSettings (const std::function<void (PatternSettings&)>& change)
{
    change (current->settings);
    engine.setPatternSettings (index, current->settings);
    changed();
}

void PatternModel::editPattern (const std::function<void (Pattern&)>& change)
{
    change (*current);
    engine.setPattern (index, *current);
    changed();
}

void PatternModel::undo()
{
    if (history.empty())
        return;
    auto snapshot = std::move (history.back());
    history.pop_back();
    if (snapshot.pattern != index)
        choosePattern (snapshot.pattern);
    editPattern ([&] (Pattern& p) { p = *snapshot.data; });
}

void PatternModel::copy() { clipboard = std::make_unique<Pattern> (*current); }

void PatternModel::paste()
{
    if (clipboard == nullptr)
        return;
    beginGesture();
    editPattern ([this] (Pattern& p) { p = *clipboard; });
}

void PatternModel::clear()
{
    beginGesture();
    editPattern ([] (Pattern& p) { clearPattern (p); });
}

void PatternModel::poll()
{
    if (const auto preset = engine.presetRevision(); preset != seenPreset)
    {
        seenPreset = preset;
        history.clear();                                  // undo must not bring steps of the old preset back
        index = engine.selectedPattern();
        seenRevision = engine.sequencerRevision() - 1;    // forces the reload below
    }
    if (const auto revision = engine.sequencerRevision(); revision != seenRevision)
    {
        seenRevision = revision;
        engine.copyPattern (index, *current);
        if (onChange) onChange();
    }
}
