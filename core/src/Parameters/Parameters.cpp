#include "titan/Parameters.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <thread>

namespace titan
{
// ------------------------------------------------------------------ TitanParameter

double TitanParameter::constrain (double value) const
{
    if (! std::isfinite (value))
        return defaultValue;
    if (type != ParameterType::Float)
        value = std::round (value);
    return std::clamp (value, minimum, maximum);
}

double TitanParameter::toNormalised (double value) const
{
    value = constrain (value);
    if (scale == ParameterScale::Logarithmic)
        return std::log (value / minimum) / std::log (maximum / minimum);
    return (value - minimum) / (maximum - minimum);
}

double TitanParameter::fromNormalised (double n) const
{
    if (! std::isfinite (n))
        return defaultValue;
    n = std::clamp (n, 0.0, 1.0);
    if (scale == ParameterScale::Logarithmic)
        return constrain (minimum * std::pow (maximum / minimum, n));
    return constrain (minimum + n * (maximum - minimum));
}

std::string TitanParameter::toText (double value) const
{
    value = constrain (value);
    if (type == ParameterType::Boolean)
        return value > 0.5 ? "On" : "Off";
    if (type == ParameterType::Choice)
        return choices[static_cast<std::size_t> (value)];

    char text[64];
    const double magnitude = std::abs (value);
    const int decimals = type == ParameterType::Integer ? 0 : magnitude >= 100 ? 0 : magnitude >= 10 ? 1 : magnitude >= 0.01 || magnitude == 0 ? 2 : 4;
    std::snprintf (text, sizeof text, "%.*f%s%s", decimals, value, unit.empty() ? "" : " ", unit.c_str());
    return text;
}

double TitanParameter::fromText (std::string_view text) const
{
    const std::string copy (text);
    for (std::size_t i = 0; i < choices.size(); ++i)
        if (choices[i] == copy)
            return static_cast<double> (i);
    if (type == ParameterType::Boolean)
    {
        if (copy == "On")  return 1.0;
        if (copy == "Off") return 0.0;
    }
    char* end = nullptr;
    const double value = std::strtod (copy.c_str(), &end);
    return end == copy.c_str() ? defaultValue : constrain (value);
}

// ------------------------------------------------------------------ registry

namespace
{
constexpr auto Float = ParameterType::Float;
constexpr auto Integer = ParameterType::Integer;
constexpr auto Boolean = ParameterType::Boolean;
constexpr auto Choice = ParameterType::Choice;
constexpr auto Linear = ParameterScale::Linear;
constexpr auto Logarithmic = ParameterScale::Logarithmic;

struct Row
{
    const char* id; const char* name; ParameterType type; ParameterScale scale;
    double minimum, maximum, defaultValue; const char* unit; bool automatable; const char* choices;
};

#define TITAN_ROW(e, ...) Row { __VA_ARGS__ },
const Row padRows[]      = { TITAN_PAD_PARAMETERS (TITAN_ROW) };
const Row envelopeRows[] = { TITAN_ENVELOPE_PARAMETERS (TITAN_ROW) };
const Row globalRows[]   = { TITAN_GLOBAL_PARAMETERS (TITAN_ROW) };
const Row lfoRows[]      = { TITAN_LFO_PARAMETERS (TITAN_ROW) };
const Row matrixRows[]   = { TITAN_MATRIX_PARAMETERS (TITAN_ROW) };
#undef TITAN_ROW

struct MorphRow { const char* id; double offsets[4]; };
#define TITAN_ROW(p, id, a, b, c, d) MorphRow { id, { a, b, c, d } },
const MorphRow morphRows[] = { TITAN_MORPH_TARGETS (TITAN_ROW) };
#undef TITAN_ROW

std::vector<std::string> splitChoices (std::string_view text)
{
    std::vector<std::string> result;
    while (! text.empty())
    {
        const auto bar = text.find ('|');
        result.emplace_back (text.substr (0, bar));
        text = bar == std::string_view::npos ? std::string_view {} : text.substr (bar + 1);
    }
    return result;
}

std::string twoDigits (int number)
{
    return (number < 10 ? "0" : "") + std::to_string (number);
}
} // namespace

const ParameterRegistry& ParameterRegistry::get()
{
    static const ParameterRegistry instance;
    return instance;
}

ParameterRegistry::ParameterRegistry()
{
    parameters.reserve (static_cast<std::size_t> (kNumParameters));

    const auto add = [this] (const Row& row, const std::string& idPrefix, const std::string& namePrefix, int padIndex = -1)
    {
        TitanParameter p;
        p.index = static_cast<int> (parameters.size());
        p.pad = padIndex;
        p.id = idPrefix + row.id;
        p.name = namePrefix + row.name;
        p.unit = row.unit;
        p.type = row.type;
        p.scale = row.scale;
        p.minimum = row.minimum;
        p.maximum = row.maximum;
        p.defaultValue = row.defaultValue;
        p.automatable = row.automatable;
        p.choices = splitChoices (row.choices);
        parameters.push_back (std::move (p));
    };

    // --- globals, same order as the glob:: enum
    for (const auto& row : globalRows)
        add (row, "", "");
    for (int l = 1; l <= lfo::NumLfos; ++l)
        for (const auto& row : lfoRows)
            add (row, "lfo" + std::to_string (l) + ".", "LFO " + std::to_string (l) + " ");
    for (int l = 1; l <= lfo::NumLfos; ++l)
        for (int i = 0; i < lfo::CustomPoints; ++i)
        {
            const auto number = std::to_string (i + 1);
            // default custom shape: a decaying ramp, so it differs from the built-in waveforms
            const double value = 2.0 * std::pow (1.0 - i / 15.0, 2.0) - 1.0;
            add ({ "", "", Float, Linear, -1, 1, value, "", false, "" },
                 "lfo" + std::to_string (l) + ".shape" + twoDigits (i + 1), "LFO " + std::to_string (l) + " Shape " + number);
        }
    for (int s = 1; s <= matrix::NumSlots; ++s)
        for (const auto& row : matrixRows)
            add (row, "matrix" + twoDigits (s) + ".", "Matrix " + std::to_string (s) + " ");

    const char* identityIds[]   = { "organic", "orchestral", "hybrid", "destruction" };
    const char* identityNames[] = { "Organic", "Orchestral", "Hybrid", "Destruction" };
    for (int i = 0; i < morph::NumIdentities; ++i)
        for (const auto& row : morphRows)
            add ({ "", "", Float, Linear, -1, 1, row.offsets[i], "", false, "" },
                 std::string ("morph.") + identityIds[i] + "." + row.id, std::string (identityNames[i]) + " " + row.id);

    const char* effectIds[]   = { "transient", "saturation", "drive", "distortion", "crusher", "compressor", "eq", "reverb", "width", "limiter" };
    const char* effectNames[] = { "Transient Designer", "Saturation", "Tube Drive", "Multiband Distortion", "Bit Crusher",
                                  "Multiband Compressor", "Parametric EQ", "Reverb", "Stereo Width", "Limiter" };
    std::string effectChoices;
    for (int e = 0; e < fx::Count; ++e)
        effectChoices += std::string (e ? "|" : "") + effectNames[e];

    for (int e = 0; e < fx::Count; ++e)
        add ({ ".on", " On", Boolean, Linear, 0, 1, (e == fx::Reverb || e == fx::Limiter || e == fx::StereoWidth) ? 1.0 : 0.0, "", true, "" },
             std::string ("fx.") + effectIds[e], effectNames[e]);
    for (int e = 0; e < fx::Count; ++e)
        add ({ ".mix", " Mix", Float, Linear, 0, 1, e == fx::Reverb ? 0.5 : 1.0, "", true, "" }, std::string ("fx.") + effectIds[e], effectNames[e]);
    for (int e = 0; e < fx::Count; ++e)
        add ({ ".path", " Path", Choice, Linear, 0, 1, 0, "", false, "Serial|Parallel" }, std::string ("fx.") + effectIds[e], effectNames[e]);
    for (int e = 0; e < fx::Count; ++e)
        add ({ "", "", Choice, Linear, 0, fx::Count - 1, double (e), "", false, effectChoices.c_str() },
             "fx.order" + twoDigits (e + 1), "FX Slot " + std::to_string (e + 1));

    // --- pads
    const char* envelopeNames[] = { "Amp", "Pitch", "Timbre", "Mod" };
    for (int p = 0; p < kNumPads; ++p)
    {
        const auto id = "pad" + twoDigits (p + 1) + ".";
        const auto name = "Pad " + std::to_string (p + 1) + " ";
        for (const auto& row : padRows)
            add (row, id, name, p);
        for (int e = 0; e < pad::NumEnvelopes; ++e)
            for (const auto& row : envelopeRows)
                add (row, id + "env" + std::to_string (e + 1) + ".", name + envelopeNames[e] + " Env ", p);

        const auto setDefault = [&] (int index, double value) { parameters[static_cast<std::size_t> (padParameter (p, index))].defaultValue = value; };
        setDefault (pad::envelope (0, env::Decay), 8.0);  // the amp envelope leaves room for the natural decay
        setDefault (pad::VoiceNote, 36 + p);              // C1 when middle C is C3; see docs/MIDI.md
    }

    sortedById.resize (parameters.size());
    std::iota (sortedById.begin(), sortedById.end(), 0);
    std::sort (sortedById.begin(), sortedById.end(), [this] (int a, int b) { return (*this)[a].id < (*this)[b].id; });
}

int ParameterRegistry::find (std::string_view id) const
{
    const auto it = std::lower_bound (sortedById.begin(), sortedById.end(), id,
                                      [this] (int index, std::string_view wanted) { return (*this)[index].id < wanted; });
    return it != sortedById.end() && (*this)[*it].id == id ? *it : -1;
}

// ------------------------------------------------------------------ TitanParameterState

static_assert (std::atomic<double>::is_always_lock_free, "parameter exchange must be lock-free");

TitanParameterState::TitanParameterState() : values (new std::atomic<double>[static_cast<std::size_t> (kNumParameters)])
{
    resetToDefaults();
}

void TitanParameterState::set (int index, double value)
{
    if (index < 0 || index >= kNumParameters)
        return;
    values[static_cast<std::size_t> (index)].store (ParameterRegistry::get()[index].constrain (value), std::memory_order_relaxed);
    version.fetch_add (1, std::memory_order_release);
}

double TitanParameterState::getNormalised (int index) const { return ParameterRegistry::get()[index].toNormalised (get (index)); }
void   TitanParameterState::setNormalised (int index, double n)
{
    if (index >= 0 && index < kNumParameters)
        set (index, ParameterRegistry::get()[index].fromNormalised (n));
}

void TitanParameterState::resetToDefaults()
{
    std::vector<double> defaults;
    for (const auto& p : ParameterRegistry::get().all())
        defaults.push_back (p.defaultValue);
    setAll (defaults);
}

void TitanParameterState::setAll (const std::vector<double>& source)
{
    // Sequence lock: an odd counter tells the reader to keep its previous copy.
    bulkSequence.fetch_add (1, std::memory_order_seq_cst);
    const auto& registry = ParameterRegistry::get();
    const int count = std::min (kNumParameters, static_cast<int> (source.size()));
    for (int i = 0; i < count; ++i)
        values[static_cast<std::size_t> (i)].store (registry[i].constrain (source[static_cast<std::size_t> (i)]), std::memory_order_release);
    bulkSequence.fetch_add (1, std::memory_order_seq_cst);
    version.fetch_add (1, std::memory_order_release);
}

bool TitanParameterState::copyIfChanged (double* destination, std::uint64_t& lastSeen) const
{
    const auto current = version.load (std::memory_order_acquire);
    if (current == lastSeen)
        return false;
    const auto before = bulkSequence.load (std::memory_order_seq_cst);
    if (before & 1u)
        return false;
    for (int i = 0; i < kNumParameters; ++i)
        destination[i] = values[static_cast<std::size_t> (i)].load (std::memory_order_acquire);
    if (bulkSequence.load (std::memory_order_seq_cst) != before)
        return false;                       // torn copy: the caller must discard it and try again later
    lastSeen = current;
    return true;
}
} // namespace titan
