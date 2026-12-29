// TITAN DRUMS - universal parameter system: definitions, conversion and thread-safe state.
//
// Every value lives at one flat index:  [ globals | pad 0 | pad 1 | ... | pad 15 ].
// String IDs ("fx.reverb.size", "pad03.body.tension") are the stable, serialised identity;
// indices may move between versions and must never be stored.
#pragma once

#include "titan/ParameterList.h"
#include "titan/Types.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace titan
{
enum class ParameterType  { Float, Integer, Boolean, Choice };
enum class ParameterScale { Linear, Logarithmic };

struct TitanParameter
{
    int                      index = 0;
    int                      pad = -1;          // -1 for global parameters
    std::string              id;
    std::string              name;
    std::string              unit;
    ParameterType            type  = ParameterType::Float;
    ParameterScale           scale = ParameterScale::Linear;
    double                   minimum = 0.0, maximum = 1.0, defaultValue = 0.0;
    bool                     automatable = false; // worth publishing to a host automation list
    std::vector<std::string> choices;

    double      constrain (double value) const;        // clamps, rounds discrete types, replaces NaN by default
    double      toNormalised (double value) const;     // -> 0..1
    double      fromNormalised (double normalised) const;
    std::string toText (double value) const;
    double      fromText (std::string_view text) const;
};

/** Immutable table of all parameters. Created once, readable from any thread afterwards. */
class ParameterRegistry
{
public:
    static const ParameterRegistry& get();

    int size() const { return static_cast<int> (parameters.size()); }
    const TitanParameter& operator[] (int index) const { return parameters[static_cast<std::size_t> (index)]; }
    int find (std::string_view id) const;             // -1 when unknown
    const std::vector<TitanParameter>& all() const { return parameters; }

private:
    ParameterRegistry();
    std::vector<TitanParameter> parameters;
    std::vector<int> sortedById;
};

inline constexpr int kNumParameters = glob::Count + kNumPads * pad::Count;
constexpr int globalParameter (int g)          { return g; }
constexpr int padParameter (int padIndex, int p) { return glob::Count + padIndex * pad::Count + p; }

/** Lock-free value store shared by all threads. Each value is an independent atomic. */
class TitanParameterState
{
public:
    TitanParameterState();

    double get (int index) const { return values[static_cast<std::size_t> (index)].load (std::memory_order_relaxed); }
    void   set (int index, double value);             // any thread, wait-free; the value is constrained
    double getNormalised (int index) const;
    void   setNormalised (int index, double normalised);
    void   resetToDefaults();
    void   setAll (const std::vector<double>& source); // one writer at a time; readers never see a half-written set

    /** Copies everything if it changed since lastSeen. Returns false if unchanged or a bulk write is in progress. */
    bool   copyIfChanged (double* destination, std::uint64_t& lastSeen) const;

private:
    std::unique_ptr<std::atomic<double>[]> values;
    std::atomic<std::uint64_t> version { 1 };
    std::atomic<std::uint32_t> bulkSequence { 0 };    // odd while setAll() is writing
};
} // namespace titan
