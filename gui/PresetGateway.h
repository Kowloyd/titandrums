// What the PRESETS page needs from the program around it.
#pragma once

#include "titan/Preset.h"

class PresetGateway
{
public:
    virtual ~PresetGateway() = default;
    virtual void loadPreset (const titan::TitanPreset&) = 0;
    virtual titan::TitanPreset currentPreset() const = 0;           // complete sound with its name
    virtual std::string currentPresetName() const = 0;
};
