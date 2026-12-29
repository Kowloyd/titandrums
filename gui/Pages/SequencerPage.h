// SEQUENCER page: pattern tools, step grid, step and lock editor, lane settings, generators.
#pragma once

#include "Components/PatternModel.h"
#include "Components/StepGrid.h"
#include "Components/ValueBar.h"
#include "ParameterGateway.h"

#include <array>

class SequencerPage final : public juce::Component
{
public:
    SequencerPage (titan::TitanEngine&, ParameterGateway&);

    /** Called by the editor's timer while the page is visible. */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;

    PatternModel& getModel() { return model; }
    StepGrid& getGrid()      { return grid; }

private:
    enum Generator { Euclidean, Polyrhythm, Roll, Cinematic, RandomRhythm, Variation, Mutation, Groove, NumGenerators };

    struct LockRow { juce::TextButton active; ValueBar value; };

    void buildToolbar();
    void buildStepPanel();
    void buildLockPanel();
    void buildLanePanel();
    void buildGeneratorPanel();
    void showGenerator (int);
    void applyGenerator();
    void applyRollStyle (int);
    void updateFromModel();
    void bind (ValueBar&, std::function<void (double)> edit);
    double option (int i) const { return options[static_cast<std::size_t> (i)].getValue(); }

    titan::TitanEngine& engine;
    ParameterGateway& gateway;
    PatternModel model;
    StepGrid grid;

    // toolbar
    ValueBar patternChoice, lengthBar, swingBar, tempoBar, quantizeChoice;
    juce::TextButton undoButton { "UNDO" }, copyButton { "COPY" }, pasteButton { "PASTE" }, clearButton { "CLEAR" }, recordButton { "REC" };

    // step
    juce::TextButton stepOn { "STEP ON" }, stepAccent { "ACCENT" }, clearStep { "RESET STEP" };
    ValueBar velocity, probability, ratchets, gate, micro;
    std::array<LockRow, titan::kNumStepLocks> locks;

    // lane
    ValueBar laneSound, laneLength, laneDivision, laneFeel, laneDirection, laneSpeed, laneRotation, laneDensity, laneHumanize, laneRatchets;

    // generators
    ValueBar generatorChoice;
    std::array<ValueBar, 8> options;
    int numOptions = 0;
    juce::TextButton generate { "GENERATE" };

    std::array<juce::Rectangle<int>, 4> panels;
    juce::String panelTitles[4];
    int lastPlayingPattern = -1;
    std::array<juce::String, titan::kNumPads> shownPadNames;
};
