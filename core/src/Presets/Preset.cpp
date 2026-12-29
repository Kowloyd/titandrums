#include "titan/Preset.h"

#include "Presets/Factory.h"
#include "Utilities/Json.h"

#include <algorithm>

namespace titan
{
namespace
{
constexpr const char* formatName = "titan-drums-preset";
constexpr const char* lockNames[kNumStepLocks] = { "pitch", "decay", "pan", "morph", "force", "sub", "noise", "resonance", "cutoff" };

// ------------------------------------------------------------------ sequence -> JSON (defaults are omitted)

const std::string& padSuffix (int parameter)
{
    static const auto table = []
    {
        std::vector<std::string> names;
        for (int i = 0; i < pad::Count; ++i)
            names.push_back (ParameterRegistry::get()[padParameter (0, i)].id.substr (6)); // drops "pad01."
        return names;
    }();
    return table[static_cast<std::size_t> (parameter)];
}

template <typename T>
void putIfChanged (Json& object, const char* key, T value, T defaultValue)
{
    if (value != defaultValue)
        object[key] = Json (static_cast<double> (value));
}

Json stepToJson (int index, const Step& s)
{
    const Step d;
    Json j = Json::object();
    j["i"] = index;
    putIfChanged<int> (j, "on", s.enabled, true);
    putIfChanged (j, "velocity", s.velocity, d.velocity);
    putIfChanged (j, "probability", s.probability, d.probability);
    putIfChanged<int> (j, "ratchets", s.ratchets, d.ratchets);
    putIfChanged (j, "gate", s.gate, d.gate);
    putIfChanged (j, "micro", s.microTiming, d.microTiming);
    putIfChanged<int> (j, "accent", s.accent, d.accent);
    Json locks = Json::object();
    for (int i = 0; i < kNumStepLocks; ++i)
        if (s.hasLock (static_cast<StepLock> (i)))
            locks[lockNames[i]] = static_cast<double> (s.lockValues[static_cast<std::size_t> (i)]);
    if (! locks.members().empty())
        j["locks"] = locks;
    Json generic = Json::object();
    for (const auto& lock : s.genericLocks)
        if (lock.padParameter >= 0 && lock.padParameter < pad::Count)
            generic[padSuffix (lock.padParameter)] = static_cast<double> (lock.value);
    if (! generic.members().empty())
        j["parameterLocks"] = generic;
    return j;
}

Json patternToJson (const Pattern& p)
{
    const PatternSettings d;
    Json j = Json::object();
    j["length"] = p.settings.length;
    putIfChanged (j, "swing", p.settings.swing, d.swing);
    putIfChanged<int> (j, "resetLanes", p.settings.resetLanesOnLoop, d.resetLanesOnLoop);
    j["seed"] = static_cast<double> (p.settings.seed);
    if (p.settings.grooveAmount > 0.0f)
    {
        j["grooveAmount"] = static_cast<double> (p.settings.grooveAmount);
        Json timing = Json::array(), velocity = Json::array();
        for (std::size_t i = 0; i < 16; ++i)
        {
            timing.push (static_cast<double> (p.settings.grooveTiming[i]));
            velocity.push (static_cast<double> (p.settings.grooveVelocity[i]));
        }
        j["grooveTiming"] = timing;
        j["grooveVelocity"] = velocity;
    }
    Json lanes = Json::array();
    for (int l = 0; l < kNumLanes; ++l)
    {
        const auto& lane = p.lanes[static_cast<std::size_t> (l)];
        const auto& s = lane.settings;
        LaneSettings e;
        e.pad = l;
        Json steps = Json::array();
        for (int i = 0; i < kMaxSteps; ++i)
            if (const auto& step = lane.steps[static_cast<std::size_t> (i)]; ! (step == Step {}))
                steps.push (stepToJson (i, step));
        if (steps.items().empty() && s == e)
            continue;
        Json k = Json::object();
        k["lane"] = l;
        putIfChanged (k, "pad", s.pad, e.pad);
        putIfChanged (k, "length", s.length, e.length);
        putIfChanged (k, "division", static_cast<int> (s.division), static_cast<int> (e.division));
        putIfChanged (k, "feel", static_cast<int> (s.feel), static_cast<int> (e.feel));
        putIfChanged (k, "direction", static_cast<int> (s.direction), static_cast<int> (e.direction));
        putIfChanged (k, "speed", s.speed, e.speed);
        putIfChanged (k, "rotation", s.rotation, e.rotation);
        putIfChanged (k, "swing", s.swing, e.swing);
        putIfChanged (k, "density", s.density, e.density);
        putIfChanged (k, "ratchetRandom", s.ratchetRandom, e.ratchetRandom);
        putIfChanged (k, "humanize", s.humanize, e.humanize);
        putIfChanged<int> (k, "mute", s.mute, e.mute);
        putIfChanged<int> (k, "solo", s.solo, e.solo);
        k["steps"] = steps;
        lanes.push (k);
    }
    j["lanes"] = lanes;
    return j;
}

Json arrangementToJson (const ArrangementEntry* entries, int count)
{
    Json list = Json::array();
    for (int i = 0; i < count; ++i)
    {
        Json e = Json::array();
        e.push (entries[i].pattern);
        e.push (entries[i].repeats);
        e.push (entries[i].scene);
        list.push (e);
    }
    return list;
}

Json sequenceToJson (const TitanSequencerState& s)
{
    Json j = Json::object();
    Json patterns = Json::array(), scenes = Json::array();
    for (const auto& p : s.patterns) patterns.push (patternToJson (p));
    for (const auto& scene : s.scenes)
    {
        Json k = Json::object();
        const Scene d;
        putIfChanged<int> (k, "mute", scene.muteMask, d.muteMask);
        putIfChanged (k, "velocity", scene.velocityScale, d.velocityScale);
        putIfChanged (k, "density", scene.densityScale, d.densityScale);
        putIfChanged (k, "pitch", scene.pitchOffset, d.pitchOffset);
        putIfChanged (k, "variation", scene.variation, d.variation);
        scenes.push (k);
    }
    j["patterns"] = patterns;
    j["scenes"] = scenes;
    j["chain"] = arrangementToJson (s.chain.data(), std::clamp (s.chainLength, 0, kMaxChain));
    j["song"] = arrangementToJson (s.song.data(), std::clamp (s.songLength, 0, kMaxSections));
    j["songLoop"] = s.songLoop;
    j["songLoopStart"] = s.songLoopStart;
    j["songLoopEnd"] = s.songLoopEnd;
    j["selectedPattern"] = s.selectedPattern;
    return j;
}

// ------------------------------------------------------------------ JSON -> sequence (all values are range checked)

float readFloat (const Json& j, const char* key, float fallback, double low, double high)
{
    return static_cast<float> (std::clamp (j.at (key).asNumber (fallback), low, high));
}
int readInt (const Json& j, const char* key, int fallback, int low, int high) { return std::clamp (j.at (key).asInt (fallback), low, high); }

void readStep (const Json& j, Step& s)
{
    s = Step {};
    s.enabled = j.at ("on").asBool (true);
    s.velocity = readFloat (j, "velocity", s.velocity, 0, 1);
    s.probability = readFloat (j, "probability", s.probability, 0, 1);
    s.ratchets = static_cast<std::uint8_t> (readInt (j, "ratchets", 1, 1, 8));
    s.gate = readFloat (j, "gate", s.gate, 0, 1);
    s.microTiming = readFloat (j, "micro", 0.0f, -0.5, 0.5);
    s.accent = j.at ("accent").asBool();
    for (int i = 0; i < kNumStepLocks; ++i)
        if (const auto& value = j.at ("locks").at (lockNames[i]); value.isNumber())
        {
            const int target = padParameterForLock (static_cast<StepLock> (i));
            const double v = value.asNumber();
            s.setLock (static_cast<StepLock> (i), target >= 0 ? ParameterRegistry::get()[padParameter (0, target)].constrain (v) : std::clamp (v, 0.0, 1.0));
        }
    std::size_t slot = 0;
    for (const auto& [name, value] : j.at ("parameterLocks").members())
        if (const int index = ParameterRegistry::get().find ("pad01." + name); index >= 0 && slot < s.genericLocks.size())
            s.genericLocks[slot++] = { index - padParameter (0, 0), static_cast<float> (ParameterRegistry::get()[index].constrain (value.asNumber())) };
}

void readPattern (const Json& j, Pattern& p)
{
    clearPattern (p);
    auto& s = p.settings;
    s = PatternSettings {};
    s.length = readInt (j, "length", kMaxSteps, 1, kMaxSteps);
    s.swing = readFloat (j, "swing", 0, 0, 1);
    s.resetLanesOnLoop = j.at ("resetLanes").asBool();
    s.seed = static_cast<std::uint32_t> (std::clamp (j.at ("seed").asNumber (1), 0.0, 4294967295.0));
    s.grooveAmount = readFloat (j, "grooveAmount", 0, 0, 1);
    for (std::size_t i = 0; i < 16; ++i)
    {
        if (i < j.at ("grooveTiming").items().size())   s.grooveTiming[i] = static_cast<float> (std::clamp (j.at ("grooveTiming").items()[i].asNumber(), -0.5, 0.5));
        if (i < j.at ("grooveVelocity").items().size()) s.grooveVelocity[i] = static_cast<float> (std::clamp (j.at ("grooveVelocity").items()[i].asNumber(), -1.0, 1.0));
    }
    for (const auto& k : j.at ("lanes").items())
    {
        const int l = k.at ("lane").asInt (-1);
        if (l < 0 || l >= kNumLanes) continue;
        auto& lane = p.lanes[static_cast<std::size_t> (l)];
        auto& e = lane.settings;
        e.pad = readInt (k, "pad", l, 0, kNumPads - 1);
        e.length = readInt (k, "length", 0, 0, kMaxSteps);
        e.division = static_cast<StepDivision> (readInt (k, "division", static_cast<int> (e.division), 0, 4));
        e.feel = static_cast<StepFeel> (readInt (k, "feel", 0, 0, 2));
        e.direction = static_cast<PlayDirection> (readInt (k, "direction", 0, 0, 3));
        e.speed = std::clamp (k.at ("speed").asNumber (1.0), 0.125, 8.0);
        e.rotation = readInt (k, "rotation", 0, -kMaxSteps, kMaxSteps);
        e.swing = readFloat (k, "swing", -1, -1, 1);
        e.density = readFloat (k, "density", 1, 0, 1);
        e.ratchetRandom = readFloat (k, "ratchetRandom", 0, 0, 1);
        e.humanize = readFloat (k, "humanize", 0, 0, 1);
        e.mute = k.at ("mute").asBool();
        e.solo = k.at ("solo").asBool();
        for (const auto& step : k.at ("steps").items())
            if (const int i = step.at ("i").asInt (-1); i >= 0 && i < kMaxSteps)
                readStep (step, lane.steps[static_cast<std::size_t> (i)]);
    }
}

int readArrangement (const Json& list, ArrangementEntry* entries, int capacity)
{
    int count = 0;
    for (const auto& e : list.items())
        if (count < capacity && e.items().size() >= 3)
            entries[count++] = { std::clamp (e.items()[0].asInt(), 0, kNumPatterns - 1), std::clamp (e.items()[1].asInt (1), 1, 999), std::clamp (e.items()[2].asInt(), 0, kNumScenes - 1) };
    return count;
}

void readSequence (const Json& j, TitanSequencerState& s)
{
    s = *std::make_unique<TitanSequencerState>();        // too large for the stack of a plugin host thread
    const auto& patterns = j.at ("patterns").items();
    for (std::size_t i = 0; i < std::min (patterns.size(), s.patterns.size()); ++i)
        readPattern (patterns[i], s.patterns[i]);
    const auto& scenes = j.at ("scenes").items();
    for (std::size_t i = 0; i < std::min (scenes.size(), s.scenes.size()); ++i)
        s.scenes[i] = { static_cast<std::uint16_t> (readInt (scenes[i], "mute", 0, 0, 0xFFFF)), readFloat (scenes[i], "velocity", 1, 0, 2),
                        readFloat (scenes[i], "density", 1, 0, 2), readFloat (scenes[i], "pitch", 0, -36, 36), readFloat (scenes[i], "variation", 0, 0, 1) };
    s.chainLength = readArrangement (j.at ("chain"), s.chain.data(), kMaxChain);
    s.songLength = readArrangement (j.at ("song"), s.song.data(), kMaxSections);
    s.songLoop = j.at ("songLoop").asBool();
    s.songLoopStart = readInt (j, "songLoopStart", 0, 0, kMaxSections);
    s.songLoopEnd = readInt (j, "songLoopEnd", 0, 0, kMaxSections);
    s.selectedPattern = readInt (j, "selectedPattern", 0, 0, kNumPatterns - 1);
}

// ------------------------------------------------------------------ migration
//
// Each function lifts a document by exactly one version. To change the format: raise
// kPresetFormatVersion, append a function here and add a test with a file of the old version.

void migrate0to1 (Json& document)
{
    // Version 0 (documents without a version number): "params" instead of "parameters", pads without
    // leading zero ("pad1.body.tension").
    Json renamed = Json::object();
    const Json source = document.has ("params") ? document.at ("params") : document.at ("parameters");
    for (const auto& [id, value] : source.members())
    {
        std::string name = id;
        if (name.size() > 4 && name.compare (0, 3, "pad") == 0 && name[4] == '.')
            name.insert (3, "0");
        renamed[name] = value;
    }
    document["parameters"] = renamed;
    document.members().erase ("params");
}

using Migration = void (*) (Json&);
constexpr Migration migrations[] = { migrate0to1 };
static_assert (std::size (migrations) == kPresetFormatVersion, "one migration per version step");
} // namespace

// ------------------------------------------------------------------ TitanPreset

TitanPreset::TitanPreset() : sequence (std::make_shared<TitanSequencerState>())
{
    for (const auto& p : ParameterRegistry::get().all())
        parameters.push_back (p.defaultValue);
    midiControllerMap.fill (-1);
    for (int i = 0; i < kNumPads; ++i)
    {
        applyDrumRecipe (*this, i, i);
        padNames[static_cast<std::size_t> (i)] = defaultPadName (i);
    }
}

std::string TitanPreset::toJson() const
{
    const auto& registry = ParameterRegistry::get();
    Json document = Json::object();
    document["format"] = formatName;
    document["version"] = kPresetFormatVersion;
    document["name"] = name;
    document["category"] = category;
    document["author"] = author;
    document["description"] = description;
    Json values = Json::object();
    for (int i = 0; i < kNumParameters; ++i)
        values[registry[i].id] = parameters[static_cast<std::size_t> (i)];
    document["parameters"] = values;
    Json names = Json::array();
    for (const auto& n : padNames) names.push (n);
    document["padNames"] = names;
    Json map = Json::object();
    for (std::size_t cc = 0; cc < midiControllerMap.size(); ++cc)
        if (const int target = midiControllerMap[cc]; target >= 0 && target < kNumParameters)
            map[std::to_string (cc)] = registry[target].id;
    document["midiControllers"] = map;
    document["sequencer"] = sequenceToJson (*sequence);
    return document.dump();
}

bool TitanPreset::fromJson (std::string_view text, TitanPreset& result, std::string* error)
{
    const auto fail = [error] (const std::string& message) { if (error != nullptr) *error = message; return false; };
    Json document;
    std::string parseError;
    if (! Json::parse (text, document, parseError))
        return fail ("Not valid JSON: " + parseError);
    if (! document.isObject() || (document.has ("format") && document.at ("format").asString() != formatName))
        return fail ("Not a TITAN DRUMS preset");
    int version = document.at ("version").asInt (0);
    if (version > kPresetFormatVersion)
        return fail ("The preset was made by a newer version (format " + std::to_string (version) + ")");
    if (version < 0)
        return fail ("Invalid preset version");
    for (; version < kPresetFormatVersion; ++version)
        migrations[version] (document);
    if (! document.at ("parameters").isObject())
        return fail ("The preset contains no parameters");

    TitanPreset p;                                        // parameters missing in the file keep their defaults
    p.name = document.at ("name").asString ("Unnamed");
    p.category = document.at ("category").asString ("Experimental");
    p.author = document.at ("author").asString();
    p.description = document.at ("description").asString();
    const auto& registry = ParameterRegistry::get();
    for (const auto& [id, value] : document.at ("parameters").members())
        if (const int index = registry.find (id); index >= 0 && value.isNumber())
            p[index] = registry[index].constrain (value.asNumber());
    for (std::size_t cc = 0; cc < p.midiControllerMap.size(); ++cc)
        p.midiControllerMap[cc] = registry.find (document.at ("midiControllers").at (std::to_string (cc)).asString());
    const auto& names = document.at ("padNames").items();
    for (std::size_t i = 0; i < std::min (names.size(), p.padNames.size()); ++i)
        p.padNames[i] = names[i].asString (p.padNames[i]).substr (0, 64);
    readSequence (document.at ("sequencer"), *p.sequence);
    result = std::move (p);
    return true;
}

const std::vector<std::string>& presetCategories()
{
    static const std::vector<std::string> names { "Taiko", "Orchestral Drums", "Massive Impacts", "Deep Cinematic", "Hybrid Percussion",
                                                  "Metallic", "Dark Trailer", "Experimental", "Rhythmic Patterns", "Designed Hits" };
    return names;
}
} // namespace titan
