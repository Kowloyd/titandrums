// TITAN DRUMS - presets: complete state, versioned JSON, factory content, file library.
// Control thread only. Nothing here may be called from the audio callback.
#pragma once

#include "titan/Parameters.h"
#include "titan/Sequence.h"

#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace titan
{
inline constexpr int kPresetFormatVersion = 1;

struct TitanPreset
{
    TitanPreset();                                   // initialised kit: 16 pads of the default drum map

    std::string name = "Init Kit";
    std::string category = "Taiko";
    std::string author = "TITAN";
    std::string description;
    std::vector<double> parameters;                  // indexed like the registry, kNumParameters entries
    std::array<int, 128> midiControllerMap;          // CC -> parameter index, -1 = unmapped
    std::array<std::string, kNumPads> padNames;      // shown by a GUI, no influence on the sound
    std::shared_ptr<TitanSequencerState> sequence;   // never null

    double& operator[] (int parameterIndex) { return parameters[static_cast<std::size_t> (parameterIndex)]; }
    double& pad (int padIndex, int p)       { return (*this)[padParameter (padIndex, p)]; }

    std::string toJson() const;
    /** Accepts the current and all older format versions. On failure returns false and describes the error. */
    static bool fromJson (std::string_view json, TitanPreset& result, std::string* error = nullptr);
};

const std::vector<std::string>& presetCategories();
const char* defaultPadName (int pad);                // "Deep Taiko", "Grand Taiko", ...

int         numFactoryPresets();
TitanPreset makeFactoryPreset (int index);

/** Factory presets plus the *.titan.json files of one user directory. */
class PresetLibrary
{
public:
    struct Entry
    {
        std::string name, category;
        int factoryIndex = -1;                       // -1 for user presets
        std::filesystem::path file;
        bool isFactory() const { return factoryIndex >= 0; }
    };

    explicit PresetLibrary (std::filesystem::path userDirectory);

    void refresh();
    const std::vector<Entry>& entries() const { return list; }
    std::vector<Entry> search (std::string_view text, std::string_view category = {}) const;

    const Entry* findUserPreset (std::string_view name) const;           // nullptr when there is none

    bool load (const Entry&, TitanPreset& result, std::string* error = nullptr) const;
    bool save (const TitanPreset&, std::string* error = nullptr);        // creates or overwrites by name
    bool rename (const Entry&, const std::string& newName, std::string* error = nullptr);
    bool remove (const Entry&, std::string* error = nullptr);

private:
    std::filesystem::path freeFileFor (const std::string& name) const;   // never an existing file
    std::filesystem::path directory;
    std::vector<Entry> list;
};
} // namespace titan
