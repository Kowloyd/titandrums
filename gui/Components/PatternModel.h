// The pattern being edited: a copy for display, edits that go to the engine, undo and clipboard.
// Message thread only.
#pragma once

#include "titan/Engine.h"

#include <functional>
#include <memory>
#include <vector>

class PatternModel
{
public:
    explicit PatternModel (titan::TitanEngine&);

    titan::TitanEngine& engine;
    std::function<void()> onChange;                       // data or selection changed

    const titan::Pattern& pattern() const   { return *current; }
    int patternIndex() const                { return index; }
    int lane() const                        { return selectedLane; }
    int step() const                        { return selectedStep; }
    const titan::Lane& selectedLaneData() const { return current->lanes[static_cast<std::size_t> (selectedLane)]; }
    const titan::Step& selectedStepData() const { return selectedLaneData().steps[static_cast<std::size_t> (selectedStep)]; }
    int laneLength (int laneIndex) const;                 // playable steps

    void choosePattern (int patternIndex);                // edits it and asks the engine to play it
    void followPattern (int patternIndex);                // edits it only
    void select (int laneIndex, int stepIndex);

    /** Call once before a group of edits that belong together; undo returns to this point. */
    void beginGesture();
    void editStep (int laneIndex, int stepIndex, const std::function<void (titan::Step&)>&);
    void editLane (int laneIndex, const std::function<void (titan::LaneSettings&)>&);
    void editSettings (const std::function<void (titan::PatternSettings&)>&);
    void editPattern (const std::function<void (titan::Pattern&)>&);

    bool canUndo() const { return ! history.empty(); }
    void undo();
    void copy();
    void paste();
    void clear();

    /** Picks up changes made elsewhere (recording, preset change). Call from a timer. */
    void poll();

private:
    struct Snapshot { int pattern; std::unique_ptr<titan::Pattern> data; };
    void changed();

    std::unique_ptr<titan::Pattern> current = std::make_unique<titan::Pattern>(), clipboard;
    std::vector<Snapshot> history;
    std::uint32_t seenRevision = 0, seenPreset = 0;
    int index = 0, selectedLane = 0, selectedStep = 0;
};
