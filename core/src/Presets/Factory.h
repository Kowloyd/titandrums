// Sound recipes behind the default drum map and the factory presets.
#pragma once

#include "titan/Preset.h"

namespace titan
{
/** Writes the synthesis recipe of one of the 16 default drums (0 = Deep Taiko ... 15 = Custom Synth Drum). */
void applyDrumRecipe (TitanPreset& preset, int padIndex, int recipe);
} // namespace titan
