#include "EnginePage.h"

#include "Themes/TitanLook.h"

using namespace titan;

namespace
{
struct Layout
{
    int level;                              // the engine's own level control
    double seconds;                         // length of the picture
    int perRow;
    std::vector<std::pair<const char*, std::vector<int>>> groups;
};

Layout layoutFor (EnginePage::Kind kind)
{
    using namespace pad;
    switch (kind)
    {
        case EnginePage::Kind::Body:
            return { BodyLevel, 2.0, 10, {
                { "DRUM", { BodyLevel, BodyModel, BodyDiameter, BodyTension, BodyDamping, BodyResonance, BodyMaterial, BodySize, BodyDepth, BodyStrikePos } },
                { "MODES", { BodyModeCount, BodyModalFreq, BodyModalAmp, BodyModalDecay, BodyInharm, BodyCoupling, BodyExcitation, VoiceWidth, SendBody } },
                { "PAD", { VoicePitch, VoiceDecay, VoiceInfinite, VoiceFreeze, VoiceDrive, VoiceCutoff, VoiceReso, VoicePan, VoiceLevel, SendMaster } } } };
        case EnginePage::Kind::Impact:
            return { ImpactLevel, 0.12, 10, {
                { "STRIKE", { ImpactLevel, ImpactType, ImpactForce, ImpactHardness, ImpactAttack, ImpactTransient, ImpactBright, ImpactShape, ImpactDuration, SendImpact } },
                { "VELOCITY AND VARIATION", { ImpactDouble, ImpactDoubleTime, ImpactRandom, VoiceVelSens, VoiceVelMorph, VoiceHumanize, VoiceRandomHit, VoiceHitPosMod } },
                { "MULTI-STRIKE AND REVERSE", { VoiceStrikes, VoiceStrikeTime, VoiceStrikeRamp, VoiceReverse, VoiceReverseTime, VoiceReverseBeats, VoiceReverseHit } } } };
        case EnginePage::Kind::Sub:
            return { SubLevel, 2.0, 9, {
                { "OSCILLATOR", { SubLevel, SubWave, SubFrequency, SubShape, SubHarmonics, SubDistortion, SubWidth, SubPhaseReset, SendSub } },
                { "PITCH AND DECAY", { SubPunch, SubDive, SubDiveTime, SubDrop, SubDropTime, SubPitchEnv, SubSustain, SubDecay } } } };
        case EnginePage::Kind::Noise:
        default:
            return { NoiseLevel, 1.0, 8, {
                { "SOURCE", { NoiseLevel, NoiseType, NoiseDensity, NoiseColor, NoiseTexture, NoiseMod, NoiseRandom, SendNoise } },
                { "FILTER AND ENVELOPE", { NoiseFilter, NoiseCutoff, NoiseResonance, NoiseSweep, NoiseAttack, NoiseDecay } } } };
    }
}
} // namespace

EnginePage::EnginePage (TitanEngine& e, ParameterGateway& gateway, int& selected, Kind kind)
    : selectedPad (selected), pads (e, selected), view (e, layoutFor (kind).level, layoutFor (kind).seconds)
{
    const auto layout = layoutFor (kind);
    perRow = layout.perRow;
    addAndMakeVisible (pads);
    pads.setRows (2);
    addAndMakeVisible (view);
    for (const auto& [title, parameters] : layout.groups)
    {
        Group group;
        group.title = title;
        for (const int p : parameters)
        {
            group.controls.push_back (std::make_unique<ParameterControl> (e, gateway, p, &selectedPad));
            addAndMakeVisible (*group.controls.back());
        }
        groups.push_back (std::move (group));
    }
}

void EnginePage::refresh()
{
    pads.refresh();
    for (auto& g : groups)
        for (auto& c : g.controls)
            c->refresh();
    view.refresh (selectedPad);
}

void EnginePage::paint (juce::Graphics& g)
{
    for (const auto& group : groups)
    {
        const auto area = group.bounds.toFloat();
        g.setColour (TitanLook::panel.withAlpha (0.55f));
        g.fillRoundedRectangle (area, 5.0f);
        g.setColour (TitanLook::edge.withAlpha (0.7f));
        g.drawRoundedRectangle (area.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (TitanLook::accent);
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        g.drawText (group.title, group.bounds.reduced (10, 0).withHeight (20), juce::Justification::centredLeft, false);
    }
}

void EnginePage::resized()
{
    auto area = getLocalBounds();
    pads.setBounds (area.removeFromTop (76));
    area.removeFromTop (6);
    const int count = static_cast<int> (groups.size());
    const int groupHeight = juce::jmin (150, (area.getHeight() - 150 - count * 6) / count);
    view.setBounds (area.removeFromTop (area.getHeight() - count * (groupHeight + 6)).withTrimmedBottom (2));
    for (auto& group : groups)
    {
        area.removeFromTop (6);
        group.bounds = area.removeFromTop (groupHeight);
        const auto content = group.bounds.reduced (6, 0).withTrimmedTop (19).withTrimmedBottom (4);
        const int width = content.getWidth() / perRow;
        for (int i = 0; i < static_cast<int> (group.controls.size()); ++i)
            group.controls[static_cast<std::size_t> (i)]->setBounds (content.getX() + i * width, content.getY(), width, content.getHeight());
    }
}
