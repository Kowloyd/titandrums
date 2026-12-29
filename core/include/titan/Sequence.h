// TITAN DRUMS - sequencer data model and pattern generators.
//
// Everything here is plain data. Generators never allocate, so the same code runs on the
// control thread (editing) and on the audio thread (MIDI triggered fills). Every generator
// writes ordinary steps, therefore all generated patterns stay fully editable.
#pragma once

#include "titan/Types.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace titan
{
inline constexpr int kNumLanes     = kNumPads;
inline constexpr int kMaxSteps     = 64;
inline constexpr int kNumBanks     = 4;
inline constexpr int kSlotsPerBank = 4;   // A B C D
inline constexpr int kNumPatterns  = kNumBanks * kSlotsPerBank;
inline constexpr int kNumScenes    = 16;
inline constexpr int kMaxChain     = 32;
inline constexpr int kMaxSections  = 128;
inline constexpr double kBaseStepPpq = 0.25; // pattern length is counted in 16th notes

enum class StepLock : int { Pitch, Decay, Pan, Morph, ImpactForce, SubAmount, NoiseAmount, BodyResonance, FilterCutoff, Count };
inline constexpr int kNumStepLocks = static_cast<int> (StepLock::Count);
int padParameterForLock (StepLock lock);  // -1 for Morph, which overrides the morph amount

struct GenericLock
{
    int   padParameter = -1;              // any pad:: parameter, -1 = unused
    float value = 0.0f;
    bool operator== (const GenericLock&) const = default;
};

struct Step
{
    bool          enabled = false;
    bool          accent = false;
    std::uint8_t  ratchets = 1;           // 1..8 hits inside the step
    std::uint16_t lockMask = 0;           // bit n = StepLock n is active
    float         velocity = 0.8f;        // 0..1
    float         probability = 1.0f;     // 0..1
    float         gate = 1.0f;            // 1 = natural ring, below 1 the hit is damped after gate * step
    float         microTiming = 0.0f;     // -0.5..0.5 step
    std::array<float, kNumStepLocks> lockValues {};       // in the unit of the parameter
    std::array<GenericLock, 4>       genericLocks {};     // free locks: any pad parameter

    void setLock (StepLock lock, double value);
    void clearLock (StepLock lock);
    bool hasLock (StepLock lock) const { return (lockMask >> static_cast<int> (lock)) & 1; }
    bool operator== (const Step&) const = default;
};

enum class StepDivision  : std::uint8_t { Quarter, Eighth, Sixteenth, ThirtySecond, SixtyFourth };
enum class StepFeel      : std::uint8_t { Straight, Dotted, Triplet };
enum class PlayDirection : std::uint8_t { Forward, Reverse, PingPong, Random };

struct LaneSettings
{
    int           pad = 0;                // sound triggered by the lane
    int           length = 0;             // 0 = follow the pattern length, otherwise 1..64
    StepDivision  division = StepDivision::Sixteenth;
    StepFeel      feel = StepFeel::Straight;
    PlayDirection direction = PlayDirection::Forward;
    double        speed = 1.0;            // playback speed multiplier, 0.125..8
    int           rotation = 0;
    float         swing = -1.0f;          // below 0: inherit from the pattern
    float         density = 1.0f;         // scales step probability
    float         ratchetRandom = 0.0f;   // chance that a hit becomes a random ratchet
    float         humanize = 0.0f;        // random timing and velocity
    bool          mute = false;
    bool          solo = false;

    double stepLengthPpq() const;
    bool operator== (const LaneSettings&) const = default;
};

struct Lane
{
    LaneSettings settings;
    std::array<Step, kMaxSteps> steps {};
};

struct PatternSettings
{
    int           length = kMaxSteps;     // in 16th notes, 1..64
    float         swing = 0.0f;           // 0..1, delays every second step by up to half a step
    float         grooveAmount = 0.0f;
    bool          resetLanesOnLoop = false; // true: lanes restart with the pattern, false: free polymeter
    std::uint32_t seed = 1;               // drives probability, random direction and humanisation
    std::array<float, 16> grooveTiming {};   // -0.5..0.5 step
    std::array<float, 16> grooveVelocity {}; // -1..1

    double lengthPpq() const { return length * kBaseStepPpq; }
    bool operator== (const PatternSettings&) const = default;
};

struct Pattern
{
    PatternSettings settings;
    std::array<Lane, kNumLanes> lanes {};
    Pattern();
};

struct Scene
{
    std::uint16_t muteMask = 0;           // bit n mutes lane n
    float velocityScale = 1.0f;
    float densityScale = 1.0f;
    float pitchOffset = 0.0f;             // semitones
    float variation = 0.0f;               // random velocity variation, 0..1
    bool operator== (const Scene&) const = default;
};

struct ArrangementEntry
{
    int pattern = 0;
    int repeats = 1;
    int scene = 0;
    bool operator== (const ArrangementEntry&) const = default;
};

/** Complete sequencer content: patterns, scenes, chain and song. Around 2 MB, allocate it on the heap. */
struct TitanSequencerState
{
    std::array<Pattern, kNumPatterns>   patterns {};
    std::array<Scene, kNumScenes>       scenes {};
    std::array<ArrangementEntry, kMaxChain>    chain {};
    std::array<ArrangementEntry, kMaxSections> song {};
    int  chainLength = 0;
    int  songLength = 0;
    bool songLoop = false;
    int  songLoopStart = 0, songLoopEnd = 0;  // section range [start, end) repeated while songLoop is on
    int  selectedPattern = 0;
};

// ------------------------------------------------------------------ generators

struct GeneratorSettings
{
    double intensity = 0.7, density = 0.6, complexity = 0.5, randomness = 0.2;
    std::uint64_t seed = 1;
};

enum class RollStyle { SlowOrchestral, RapidTaiko, DramaticBuildUp, Irregular, FinalImpactTransition, Count };

struct RollSettings
{
    int    startStep = 0, lengthSteps = 16;
    double speed = 1.0;              // hits per step, 0.25..8
    double density = 1.0;            // chance of each hit
    double velocityStart = 0.25;     // start < end: crescendo, start > end: decrescendo
    double velocityEnd = 1.0;
    int    accentEvery = 0;          // 0 = no accents
    double ratchetDensity = 0.0;     // extra ratchets towards the end
    double humanize = 0.1;
    double randomness = 0.0;
    bool   finalImpact = true;       // strong hit on the step after the roll
    int    finalLane = 0;
    std::uint64_t seed = 1;

    static RollSettings forStyle (RollStyle style);
};

enum class CinematicAlgorithm
{
    EpicCrescendo, TrailerBuild, MassiveFinalImpact, DoubleHit, SlowWarDrums,
    RapidTaiko, RhythmicStutter, PolyrhythmicPulse, IrregularPercussion, ExperimentalSequence, Count
};
const char* cinematicAlgorithmName (CinematicAlgorithm algorithm);

enum class GrooveTemplate { None, LaidBack, Pushed, HeavyDownbeat, TaikoShuffle, Count };

bool euclideanHit (int step, int pulses, int length);

void clearPattern (Pattern&);
void generateEuclidean (Pattern&, int lane, int pulses, int length, int rotation, float velocity = 0.85f);
void generatePolyrhythm (Pattern&, int laneA, int pulsesA, int laneB, int pulsesB, double spanPpq = 4.0);
void generateRandom (Pattern&, std::uint32_t laneMask, const GeneratorSettings&);
void generateFill (Pattern&, int startStep, int lengthSteps, const GeneratorSettings&);
void generateRoll (Pattern&, int lane, const RollSettings&);
void generateCinematic (Pattern&, CinematicAlgorithm, const GeneratorSettings&);
void variatePattern (Pattern&, double amount, std::uint64_t seed); // keeps the rhythm, changes dynamics
void mutatePattern (Pattern&, double amount, std::uint64_t seed);  // adds, removes and moves hits
void rotateLane (Pattern&, int lane, int steps);
void applyGroove (Pattern&, GrooveTemplate, float amount);
} // namespace titan
