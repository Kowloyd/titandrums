#include "SequencerPage.h"

#include "Themes/TitanLook.h"

using namespace titan;

namespace
{
juce::String percent (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; }

juce::String patternName (int index)
{
    return juce::String (index / kSlotsPerBank + 1) + juce::String::charToString (static_cast<juce::juce_wchar> ('A' + index % kSlotsPerBank));
}

const TitanParameter& lockDefinition (StepLock lock)
{
    const int parameter = padParameterForLock (lock);
    return ParameterRegistry::get()[parameter >= 0 ? padParameter (0, parameter) : int (glob::MorphAmount)];
}
} // namespace

SequencerPage::SequencerPage (TitanEngine& e, ParameterGateway& p) : engine (e), gateway (p), model (e), grid (model)
{
    buildToolbar();
    addAndMakeVisible (grid);
    buildStepPanel();
    buildLockPanel();
    buildLanePanel();
    buildGeneratorPanel();
    model.onChange = [this] { updateFromModel(); };
    updateFromModel();
}

/** All bars that edit the pattern behave the same: one gesture is one undo step. */
void SequencerPage::bind (ValueBar& bar, std::function<void (double)> edit)
{
    bar.onBegin = [this] { model.beginGesture(); };
    bar.onEdit = std::move (edit);
    addAndMakeVisible (bar);
}

void SequencerPage::buildToolbar()
{
    juce::StringArray names;
    for (int i = 0; i < kNumPatterns; ++i)
        names.add (patternName (i));
    patternChoice.configureChoices ("Pattern", names);
    patternChoice.onEdit = [this] (double v) { model.choosePattern (juce::roundToInt (v)); };
    addAndMakeVisible (patternChoice);

    lengthBar.configure ("Length", 1, kMaxSteps, 1, kMaxSteps);
    bind (lengthBar, [this] (double v) { model.editSettings ([v] (PatternSettings& s) { s.length = juce::roundToInt (v); }); });
    swingBar.configure ("Swing", 0, 1, 0.01, 0);
    swingBar.format = percent;
    bind (swingBar, [this] (double v) { model.editSettings ([v] (PatternSettings& s) { s.swing = static_cast<float> (v); }); });

    const auto& tempo = ParameterRegistry::get()[glob::Tempo];
    tempoBar.configure ("Tempo", tempo.minimum, tempo.maximum, 0.1, tempo.defaultValue);
    tempoBar.format = [] (double v) { return juce::String (v, 1) + " BPM"; };
    tempoBar.onEdit = [this, &tempo] (double v)
    {
        gateway.beginChange (glob::Tempo);
        gateway.setNormalised (glob::Tempo, tempo.toNormalised (v));
        gateway.endChange (glob::Tempo);
    };
    addAndMakeVisible (tempoBar);

    quantizeChoice.configureChoices ("Switch at", { "Now", "Beat", "Bar", "Pattern end" });
    quantizeChoice.onEdit = [this] (double v) { engine.parameters().set (glob::SeqSwitchQuant, v); };
    addAndMakeVisible (quantizeChoice);

    undoButton.onClick = [this] { model.undo(); };
    copyButton.onClick = [this] { model.copy(); };
    pasteButton.onClick = [this] { model.paste(); };
    clearButton.onClick = [this] { model.clear(); };
    recordButton.onClick = [this] { engine.parameters().set (glob::SeqRecord, engine.parameters().get (glob::SeqRecord) > 0.5 ? 0.0 : 1.0); };
    for (auto* b : { &recordButton, &undoButton, &copyButton, &pasteButton, &clearButton })
        addAndMakeVisible (b);
}

void SequencerPage::buildStepPanel()
{
    const auto edit = [this] (std::function<void (Step&)> change) { model.editStep (model.lane(), model.step(), change); };
    stepOn.onClick     = [this, edit] { model.beginGesture(); edit ([] (Step& s) { s.enabled = ! s.enabled; }); };
    stepAccent.onClick = [this, edit] { model.beginGesture(); edit ([] (Step& s) { s.accent = ! s.accent; }); };
    clearStep.onClick  = [this, edit] { model.beginGesture(); edit ([] (Step& s) { s = Step {}; }); };
    for (auto* b : { &stepOn, &stepAccent, &clearStep })
        addAndMakeVisible (b);

    velocity.configure ("Velocity", 0, 1, 0.01, 0.8);
    velocity.format = percent;
    bind (velocity, [edit] (double v) { edit ([v] (Step& s) { s.velocity = static_cast<float> (v); }); });
    probability.configure ("Probability", 0, 1, 0.01, 1);
    probability.format = percent;
    bind (probability, [edit] (double v) { edit ([v] (Step& s) { s.probability = static_cast<float> (v); }); });
    ratchets.configure ("Ratchets", 1, 8, 1, 1);
    bind (ratchets, [edit] (double v) { edit ([v] (Step& s) { s.ratchets = static_cast<std::uint8_t> (juce::roundToInt (v)); }); });
    gate.configure ("Gate", 0.05, 1, 0.01, 1);
    gate.format = [] (double v) { return v > 0.995 ? juce::String ("Ring out") : percent (v); };
    bind (gate, [edit] (double v) { edit ([v] (Step& s) { s.gate = static_cast<float> (v); }); });
    micro.configure ("Micro timing", -0.5, 0.5, 0.01, 0);
    micro.format = [] (double v) { return (v > 0 ? "+" : "") + percent (v) + " step"; };
    bind (micro, [edit] (double v) { edit ([v] (Step& s) { s.microTiming = static_cast<float> (v); }); });
}

void SequencerPage::buildLockPanel()
{
    const char* names[kNumStepLocks] = { "Pitch", "Decay", "Pan", "Morph", "Impact force", "Sub amount", "Noise amount", "Resonance", "Filter cutoff" };
    for (int i = 0; i < kNumStepLocks; ++i)
    {
        auto& row = locks[static_cast<std::size_t> (i)];
        const auto lock = static_cast<StepLock> (i);
        const auto& definition = lockDefinition (lock);
        // The bar works in the normalised range, so frequencies and times get their logarithmic feel.
        row.value.configure (names[i], 0, 1, 0, definition.toNormalised (definition.defaultValue));
        row.value.format = [&definition] (double n) { return juce::String (definition.toText (definition.fromNormalised (n))); };
        bind (row.value, [this, lock, &definition] (double n)      // moving the bar switches the lock on
        {
            model.editStep (model.lane(), model.step(), [&] (Step& s) { s.setLock (lock, definition.fromNormalised (n)); });
        });
        row.active.setTitle (juce::String (names[i]) + " lock");
        row.active.setButtonText (juce::String());
        row.active.onClick = [this, lock]
        {
            model.beginGesture();
            const int parameter = padParameterForLock (lock);
            const int index = parameter >= 0 ? padParameter (model.selectedLaneData().settings.pad, parameter) : int (glob::MorphAmount);
            const double current = engine.parameters().get (index);  // a new lock starts at the sound of the pad
            model.editStep (model.lane(), model.step(), [&] (Step& s) { if (s.hasLock (lock)) s.clearLock (lock); else s.setLock (lock, current); });
        };
        addAndMakeVisible (row.active);
    }
}

void SequencerPage::buildLanePanel()
{
    const auto edit = [this] (std::function<void (LaneSettings&)> change) { model.editLane (model.lane(), change); };
    laneLength.configure ("Length", 0, kMaxSteps, 1, 0);
    laneLength.format = [] (double v) { return v < 0.5 ? juce::String ("Pattern") : juce::String (juce::roundToInt (v)); };
    bind (laneSound, [edit] (double v) { edit ([v] (LaneSettings& s) { s.pad = juce::roundToInt (v); }); });
    bind (laneLength, [edit] (double v) { edit ([v] (LaneSettings& s) { s.length = juce::roundToInt (v); }); });
    laneDivision.configureChoices ("Step", { "1/4", "1/8", "1/16", "1/32", "1/64" }, 2);
    bind (laneDivision, [edit] (double v) { edit ([v] (LaneSettings& s) { s.division = static_cast<StepDivision> (juce::roundToInt (v)); }); });
    laneFeel.configureChoices ("Feel", { "Straight", "Dotted", "Triplet" });
    bind (laneFeel, [edit] (double v) { edit ([v] (LaneSettings& s) { s.feel = static_cast<StepFeel> (juce::roundToInt (v)); }); });
    laneDirection.configureChoices ("Direction", { "Forward", "Reverse", "Ping-Pong", "Random" });
    bind (laneDirection, [edit] (double v) { edit ([v] (LaneSettings& s) { s.direction = static_cast<PlayDirection> (juce::roundToInt (v)); }); });
    laneSpeed.configure ("Speed", 0.125, 8, 0.125, 1);
    laneSpeed.setSkewFactorFromMidPoint (1.0);
    laneSpeed.format = [] (double v) { return "x " + juce::String (v, 3).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."); };
    bind (laneSpeed, [edit] (double v) { edit ([v] (LaneSettings& s) { s.speed = v; }); });
    laneRotation.configure ("Rotation", -32, 32, 1, 0);
    bind (laneRotation, [edit] (double v) { edit ([v] (LaneSettings& s) { s.rotation = juce::roundToInt (v); }); });
    laneDensity.configure ("Density", 0, 1, 0.01, 1);
    laneDensity.format = percent;
    bind (laneDensity, [edit] (double v) { edit ([v] (LaneSettings& s) { s.density = static_cast<float> (v); }); });
    laneHumanize.configure ("Humanize", 0, 1, 0.01, 0);
    laneHumanize.format = percent;
    bind (laneHumanize, [edit] (double v) { edit ([v] (LaneSettings& s) { s.humanize = static_cast<float> (v); }); });
    laneRatchets.configure ("Random ratchets", 0, 1, 0.01, 0);
    laneRatchets.format = percent;
    bind (laneRatchets, [edit] (double v) { edit ([v] (LaneSettings& s) { s.ratchetRandom = static_cast<float> (v); }); });
}

void SequencerPage::buildGeneratorPanel()
{
    generatorChoice.configureChoices ("Generator", { "Euclidean", "Polyrhythm", "Roll", "Cinematic", "Random", "Variation", "Mutation", "Groove" });
    generatorChoice.onEdit = [this] (double v) { showGenerator (juce::roundToInt (v)); };
    addAndMakeVisible (generatorChoice);
    for (auto& o : options)
        addChildComponent (o);
    generate.onClick = [this] { applyGenerator(); };
    addAndMakeVisible (generate);
    showGenerator (Euclidean);
}

void SequencerPage::showGenerator (int index)
{
    numOptions = 0;
    for (auto& o : options)
        o.onEdit = nullptr;
    const auto number = [this] (const char* name, double low, double high, double value)
    {
        options[static_cast<std::size_t> (numOptions++)].configure (name, low, high, 1, value);
    };
    const auto amount = [this] (const char* name, double value)
    {
        auto& o = options[static_cast<std::size_t> (numOptions++)];
        o.configure (name, 0, 1, 0.01, value);
        o.format = percent;
    };
    const auto choice = [this] (const char* name, const juce::StringArray& items, int value = 0)
    {
        options[static_cast<std::size_t> (numOptions++)].configureChoices (name, items, value);
    };

    switch (index)
    {
        case Euclidean:
            number ("Hits", 1, 64, 5);
            number ("Steps", 1, 64, 16);
            number ("Rotation", 0, 63, 0);
            amount ("Velocity", 0.85);
            break;
        case Polyrhythm:
            number ("Hits, this lane", 1, 32, 3);
            number ("Other lane", 1, 16, model.lane() == 1 ? 1 : 2);
            number ("Hits, other lane", 1, 32, 4);
            number ("Length in beats", 1, 16, 4);
            break;
        case Roll:
            choice ("Style", { "Slow Orchestral", "Rapid Taiko", "Dramatic Build-Up", "Irregular", "Final Impact" });
            number ("First step", 1, 64, model.step() + 1);
            number ("Length", 1, 64, 32);
            number ("Hits per step", 1, 8, 1);
            amount ("Velocity from", 0.12);
            amount ("Velocity to", 0.8);
            amount ("Humanize", 0.35);
            number ("Final hit on lane", 0, 16, 5);
            options[7].format = [] (double v) { return v < 0.5 ? juce::String ("Off") : juce::String (juce::roundToInt (v)); };
            options[0].onEdit = [this] (double v) { applyRollStyle (juce::roundToInt (v)); };
            break;
        case Cinematic:
        {
            juce::StringArray names;
            for (int a = 0; a < static_cast<int> (CinematicAlgorithm::Count); ++a)
                names.add (cinematicAlgorithmName (static_cast<CinematicAlgorithm> (a)));
            choice ("Pattern", names);
            amount ("Intensity", 0.8);
            amount ("Density", 0.6);
            amount ("Complexity", 0.5);
            amount ("Randomness", 0.2);
            number ("Version", 1, 999, 1);
            break;
        }
        case RandomRhythm:
            choice ("Lanes", { "Selected lane", "All lanes" });
            amount ("Intensity", 0.8);
            amount ("Density", 0.5);
            amount ("Complexity", 0.4);
            amount ("Randomness", 0.3);
            number ("Version", 1, 999, 1);
            break;
        case Variation:
        case Mutation:
            amount ("Amount", 0.4);
            number ("Version", 1, 999, 1);
            break;
        case Groove:
            choice ("Template", { "None", "Laid Back", "Pushed", "Heavy Downbeat", "Taiko Shuffle" }, 4);
            amount ("Amount", 0.6);
            break;
        default: break;
    }
    for (int i = 0; i < static_cast<int> (options.size()); ++i)
        options[static_cast<std::size_t> (i)].setVisible (i < numOptions);
    generate.setButtonText (index == Groove ? "APPLY GROOVE" : index == Variation ? "VARY PATTERN" : index == Mutation ? "MUTATE PATTERN" : "GENERATE");
}

void SequencerPage::applyRollStyle (int style)
{
    const auto r = RollSettings::forStyle (static_cast<RollStyle> (style));
    options[2].show (r.lengthSteps);
    options[3].show (std::round (r.speed));
    options[4].show (r.velocityStart);
    options[5].show (r.velocityEnd);
    options[6].show (r.humanize);
}

void SequencerPage::applyGenerator()
{
    const int lane = model.lane();
    GeneratorSettings g;
    const auto readGeneral = [&]
    {
        g.intensity = option (1);
        g.density = option (2);
        g.complexity = option (3);
        g.randomness = option (4);
        g.seed = static_cast<std::uint64_t> (option (5));
    };
    const auto nextVersion = [this] (int i)               // the next click gives a new result
    {
        auto& o = options[static_cast<std::size_t> (i)];
        o.show (o.getValue() >= o.getMaximum() ? 1.0 : o.getValue() + 1.0);
    };

    model.beginGesture();
    model.editPattern ([&] (Pattern& p)
    {
        switch (juce::roundToInt (generatorChoice.getValue()))
        {
            case Euclidean:
                generateEuclidean (p, lane, juce::roundToInt (option (0)), juce::roundToInt (option (1)), juce::roundToInt (option (2)), static_cast<float> (option (3)));
                break;
            case Polyrhythm:
                generatePolyrhythm (p, lane, juce::roundToInt (option (0)), juce::roundToInt (option (1)) - 1, juce::roundToInt (option (2)), option (3));
                break;
            case Roll:
            {
                auto r = RollSettings::forStyle (static_cast<RollStyle> (juce::roundToInt (option (0))));
                r.startStep = juce::roundToInt (option (1)) - 1;
                r.lengthSteps = juce::roundToInt (option (2));
                r.speed = option (3);
                r.velocityStart = option (4);
                r.velocityEnd = option (5);
                r.humanize = option (6);
                r.finalImpact = option (7) > 0.5;
                r.finalLane = juce::jmax (0, juce::roundToInt (option (7)) - 1);
                auto& steps = p.lanes[static_cast<std::size_t> (lane)].steps;   // a new roll replaces the old one
                for (int i = r.startStep; i < juce::jmin (kMaxSteps, r.startStep + r.lengthSteps); ++i)
                    steps[static_cast<std::size_t> (i)] = Step {};
                generateRoll (p, lane, r);
                break;
            }
            case Cinematic:    readGeneral(); generateCinematic (p, static_cast<CinematicAlgorithm> (juce::roundToInt (option (0))), g); break;
            case RandomRhythm: readGeneral(); generateRandom (p, option (0) < 0.5 ? 1u << lane : 0xFFFFu, g); break;
            case Variation:    variatePattern (p, option (0), static_cast<std::uint64_t> (option (1))); break;
            case Mutation:     mutatePattern (p, option (0), static_cast<std::uint64_t> (option (1))); break;
            case Groove:       applyGroove (p, static_cast<GrooveTemplate> (juce::roundToInt (option (0))), static_cast<float> (option (1))); break;
            default: break;
        }
    });
    switch (juce::roundToInt (generatorChoice.getValue()))
    {
        case Cinematic: case RandomRhythm: nextVersion (5); break;
        case Variation: case Mutation:     nextVersion (1); break;
        default: break;
    }
}

void SequencerPage::updateFromModel()
{
    const auto& settings = model.pattern().settings;
    patternChoice.show (model.patternIndex());
    lengthBar.show (settings.length);
    swingBar.show (settings.swing);
    undoButton.setEnabled (model.canUndo());

    const auto& s = model.selectedStepData();
    stepOn.setToggleState (s.enabled, juce::dontSendNotification);
    stepAccent.setToggleState (s.accent, juce::dontSendNotification);
    velocity.show (s.velocity);
    probability.show (s.probability);
    ratchets.show (s.ratchets);
    gate.show (s.gate);
    micro.show (s.microTiming);
    const auto& lane = model.selectedLaneData().settings;
    for (int i = 0; i < kNumStepLocks; ++i)
    {
        auto& row = locks[static_cast<std::size_t> (i)];
        const auto lock = static_cast<StepLock> (i);
        const int parameter = padParameterForLock (lock);
        const bool on = s.hasLock (lock);
        row.active.setToggleState (on, juce::dontSendNotification);
        row.value.setAlpha (on ? 1.0f : 0.5f);            // without a lock the bar shows the value of the pad
        row.value.show (lockDefinition (lock).toNormalised (on ? static_cast<double> (s.lockValues[static_cast<std::size_t> (i)])
                                                               : engine.parameters().get (parameter >= 0 ? padParameter (lane.pad, parameter) : int (glob::MorphAmount))));
    }

    juce::StringArray sounds;
    bool namesChanged = false;
    for (int i = 0; i < kNumPads; ++i)
    {
        const juce::String name (engine.padName (i));
        namesChanged |= shownPadNames[static_cast<std::size_t> (i)] != name;
        shownPadNames[static_cast<std::size_t> (i)] = name;
        sounds.add (name);
    }
    if (namesChanged)
        laneSound.configureChoices ("Sound", sounds);
    laneSound.show (lane.pad);
    laneLength.show (lane.length);
    laneDivision.show (static_cast<int> (lane.division));
    laneFeel.show (static_cast<int> (lane.feel));
    laneDirection.show (static_cast<int> (lane.direction));
    laneSpeed.show (lane.speed);
    laneRotation.show (lane.rotation);
    laneDensity.show (lane.density);
    laneHumanize.show (lane.humanize);
    laneRatchets.show (lane.ratchetRandom);

    const juce::String titles[4] = { "STEP " + juce::String (model.step() + 1), "PARAMETER LOCKS",
                                     "LANE " + juce::String (model.lane() + 1), "GENERATORS" };
    for (int i = 0; i < 4; ++i)
        if (panelTitles[i] != titles[i])
        {
            panelTitles[i] = titles[i];
            repaint (panels[static_cast<std::size_t> (i)]);
        }
    grid.repaint();
}

void SequencerPage::refresh()
{
    model.poll();
    const auto t = engine.telemetry();
    if (t.currentPattern != lastPlayingPattern)           // follow MIDI pattern changes and the header buttons
    {
        lastPlayingPattern = t.currentPattern;
        model.followPattern (t.currentPattern);
    }
    auto steps = t.laneSteps;
    if (! t.isPlaying || t.currentPattern != model.patternIndex())
        steps.fill (-1);
    grid.setPlayhead (steps);
    tempoBar.show (engine.parameters().get (glob::Tempo));
    quantizeChoice.show (engine.parameters().get (glob::SeqSwitchQuant));
    recordButton.setToggleState (engine.parameters().get (glob::SeqRecord) > 0.5, juce::dontSendNotification);
}

void SequencerPage::paint (juce::Graphics& g)
{
    for (std::size_t i = 0; i < panels.size(); ++i)
    {
        const auto area = panels[i].toFloat();
        g.setColour (TitanLook::panel.withAlpha (0.55f));
        g.fillRoundedRectangle (area, 5.0f);
        g.setColour (TitanLook::edge.withAlpha (0.7f));
        g.drawRoundedRectangle (area.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (TitanLook::accent);
        g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)));
        g.drawText (panelTitles[i], panels[i].reduced (10, 0).withHeight (24), juce::Justification::centredLeft, false);
    }
}

void SequencerPage::resized()
{
    auto area = getLocalBounds();
    auto top = area.removeFromTop (30);
    for (auto* b : { &clearButton, &pasteButton, &copyButton, &undoButton })
        b->setBounds (top.removeFromRight (74));
    recordButton.setBounds (top.removeFromRight (62));
    top.removeFromRight (8);
    ValueBar* bars[] = { &patternChoice, &lengthBar, &swingBar, &tempoBar, &quantizeChoice };
    const int barWidth = top.getWidth() / 5;
    for (auto* b : bars)
        b->setBounds (top.removeFromLeft (barWidth).reduced (0, 3).withTrimmedRight (8));

    area.removeFromTop (6);
    auto bottom = area.removeFromBottom (272);
    area.removeFromBottom (10);
    grid.setBounds (area);

    const int widths[4] = { 262, 292, 282, 0 };
    for (std::size_t i = 0; i < 4; ++i)
    {
        panels[i] = i == 3 ? bottom : bottom.removeFromLeft (widths[i]);
        bottom.removeFromLeft (10);
    }
    const auto content = [this] (std::size_t i) { return panels[i].reduced (9, 0).withTrimmedTop (24).withTrimmedBottom (6); };
    constexpr int row = 24;

    auto step = content (0);
    auto buttons = step.removeFromTop (34);
    stepOn.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).expanded (3, 0));
    stepAccent.setBounds (buttons.expanded (3, 0));
    step.removeFromTop (4);
    for (auto* b : { &velocity, &probability, &ratchets, &gate, &micro })
        b->setBounds (step.removeFromTop (28).reduced (0, 1));
    step.removeFromTop (8);
    clearStep.setBounds (step.removeFromTop (34).expanded (3, 0));

    auto lockArea = content (1);
    for (auto& r : locks)
    {
        auto line = lockArea.removeFromTop (26);
        r.active.setBounds (line.removeFromLeft (30).expanded (2, 1));
        r.value.setBounds (line.reduced (2, 1));
    }

    auto laneArea = content (2);
    for (auto* b : { &laneSound, &laneLength, &laneDivision, &laneFeel, &laneDirection, &laneSpeed, &laneRotation, &laneDensity, &laneHumanize, &laneRatchets })
        b->setBounds (laneArea.removeFromTop (row));

    auto generatorArea = content (3);
    generatorChoice.setBounds (generatorArea.removeFromTop (row));
    generate.setBounds (generatorArea.removeFromBottom (34).expanded (3, 0));
    generatorArea.removeFromTop (2);
    for (auto& o : options)
        o.setBounds (generatorArea.removeFromTop (22));
}
