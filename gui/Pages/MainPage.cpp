#include "MainPage.h"

using namespace titan;

MainPage::MainPage (TitanEngine& engine, ParameterGateway& gateway, int& selectedPad) : pads (engine, selectedPad)
{
    pads.setRows (2);
    addAndMakeVisible (pads);
    const auto add = [&] (int parameter, const int* padIndex)
    {
        controls.push_back (std::make_unique<ParameterControl> (engine, gateway, parameter, padIndex));
        addAndMakeVisible (*controls.back());
    };
    for (const int p : { int (pad::VoiceLevel), int (pad::VoicePitch), int (pad::VoiceDecay), int (pad::VoicePan), int (pad::VoiceDrive), int (pad::VoiceCutoff),
                         int (pad::BodyLevel), int (pad::BodyDiameter), int (pad::BodyTension), int (pad::BodyDamping), int (pad::BodyResonance), int (pad::BodyMaterial),
                         int (pad::ImpactLevel), int (pad::ImpactHardness), int (pad::SubLevel), int (pad::SubFrequency), int (pad::SubDecay), int (pad::NoiseLevel) })
        add (p, &selectedPad);
    for (const int p : { int (glob::MasterGain), int (glob::ImpactMacro), int (glob::MorphX), int (glob::MorphY), int (glob::MorphAmount), int (glob::MorphRandom),
                         int (glob::Freeze), int (glob::Tempo), int (glob::SeqSwing), glob::fxMix (fx::Reverb), int (glob::RevSize), int (glob::RevDecay) })
        add (p, nullptr);
}

void MainPage::refresh()
{
    pads.refresh();
    for (auto& c : controls)
        c->refresh();
}

void MainPage::resized()
{
    auto area = getLocalBounds();
    pads.setBounds (area.removeFromTop (150));
    area.removeFromTop (10);
    constexpr int perRow = 10;
    const int rows = (static_cast<int> (controls.size()) + perRow - 1) / perRow;
    const int width = area.getWidth() / perRow, height = area.getHeight() / rows;
    for (int i = 0; i < static_cast<int> (controls.size()); ++i)
        controls[static_cast<std::size_t> (i)]->setBounds (juce::Rectangle<int> (area.getX() + (i % perRow) * width, area.getY() + (i / perRow) * height, width, height).reduced (4, 6));
}
