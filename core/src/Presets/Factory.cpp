#include "Presets/Factory.h"

#include "Utilities/Math.h"

#include <initializer_list>
#include <utility>

namespace titan
{
namespace
{
using Values = std::initializer_list<std::pair<int, double>>;

enum BodyModels { Taiko, GranCassa, Hybrid };
enum ImpactTypes { Impulse, Mallet, SoftMallet, HardMallet, HeavyImpact, DoubleImpact, NoiseExcitation, MembraneExcitation, TransientOnly };
enum SubWaves { Sine, Triangle, Variable, PitchModulated, Subharmonic };
enum NoiseTypes { White, Pink, Brown, Filtered, Metallic, Granular };

constexpr int filterDecay = pad::envelope (2, env::Decay);

const Values recipes[kNumPads] = {
    // 0 Deep Taiko
    { { pad::BodyModel, Taiko }, { pad::BodyDiameter, 1.15 }, { pad::BodyTension, 0.42 }, { pad::BodyResonance, 0.50 }, { pad::BodyDamping, 0.22 },
      { pad::BodyCoupling, 0.45 }, { pad::BodyDepth, 0.7 }, { pad::BodySize, 0.6 }, { pad::ImpactType, Mallet }, { pad::ImpactHardness, 0.42 },
      { pad::ImpactLevel, 0.42 }, { pad::SubLevel, 0.45 }, { pad::SubFrequency, 52 }, { pad::SubDive, 7 }, { pad::SubDecay, 0.8 },
      { pad::NoiseLevel, 0.10 }, { pad::NoiseType, Pink }, { pad::NoiseCutoff, 2600 }, { pad::NoiseDecay, 0.09 } },
    // 1 Grand Taiko
    { { pad::BodyModel, Taiko }, { pad::BodyDiameter, 0.78 }, { pad::BodyTension, 0.55 }, { pad::BodyResonance, 0.46 }, { pad::BodyDamping, 0.26 },
      { pad::BodyModalAmp, 0.62 }, { pad::BodyCoupling, 0.35 }, { pad::BodyStrikePos, 0.42 }, { pad::ImpactType, HardMallet }, { pad::ImpactHardness, 0.45 },
      { pad::ImpactLevel, 0.55 }, { pad::ImpactBright, 0.58 }, { pad::SubLevel, 0.25 }, { pad::SubFrequency, 74 }, { pad::SubDecay, 0.45 },
      { pad::NoiseLevel, 0.14 }, { pad::NoiseCutoff, 4200 }, { pad::NoiseDecay, 0.07 } },
    // 2 Cinematic Bass Drum
    { { pad::BodyModel, GranCassa }, { pad::BodyDiameter, 1.0 }, { pad::BodyTension, 0.32 }, { pad::BodyResonance, 0.42 }, { pad::BodyDamping, 0.34 },
      { pad::ImpactType, SoftMallet }, { pad::ImpactHardness, 0.62 }, { pad::ImpactLevel, 0.35 }, { pad::SubLevel, 0.6 }, { pad::SubFrequency, 46 },
      { pad::SubDecay, 1.0 }, { pad::SubPunch, 0.45 }, { pad::NoiseLevel, 0.08 }, { pad::NoiseType, Brown }, { pad::NoiseCutoff, 1500 }, { pad::NoiseDecay, 0.12 } },
    // 3 Massive Gran Cassa
    { { pad::BodyModel, GranCassa }, { pad::BodyDiameter, 1.9 }, { pad::BodyTension, 0.36 }, { pad::BodyResonance, 0.68 }, { pad::BodyDamping, 0.14 },
      { pad::BodyModalAmp, 0.42 }, { pad::BodySize, 0.95 }, { pad::BodyDepth, 0.6 }, { pad::ImpactType, SoftMallet }, { pad::ImpactHardness, 0.35 },
      { pad::ImpactLevel, 0.25 }, { pad::ImpactDuration, 1.4 }, { pad::SubLevel, 0.55 }, { pad::SubFrequency, 34 }, { pad::SubDecay, 2.6 }, { pad::SubDive, 3 },
      { pad::NoiseLevel, 0.06 }, { pad::NoiseType, Brown }, { pad::NoiseCutoff, 900 }, { pad::NoiseDecay, 0.35 }, { pad::SendMaster, 0.8 } },
    // 4 Hybrid Impact
    { { pad::BodyModel, Hybrid }, { pad::BodyDiameter, 1.2 }, { pad::BodyTension, 0.45 }, { pad::BodyResonance, 0.6 }, { pad::BodyMaterial, 0.35 },
      { pad::ImpactType, HeavyImpact }, { pad::ImpactForce, 0.9 }, { pad::ImpactHardness, 0.6 }, { pad::ImpactLevel, 0.6 }, { pad::SubLevel, 0.75 },
      { pad::SubFrequency, 42 }, { pad::SubDive, 14 }, { pad::SubDecay, 1.8 }, { pad::SubHarmonics, 0.3 }, { pad::NoiseLevel, 0.35 }, { pad::NoiseType, Filtered },
      { pad::NoiseCutoff, 1800 }, { pad::NoiseDecay, 0.5 }, { pad::NoiseSweep, -2 }, { pad::VoiceDrive, 0.25 }, { pad::SendMaster, 0.85 } },
    // 5 Low War Drum
    { { pad::BodyModel, Taiko }, { pad::BodyDiameter, 1.4 }, { pad::BodyTension, 0.5 }, { pad::BodyResonance, 0.38 }, { pad::BodyDamping, 0.38 },
      { pad::BodyStrikePos, 0.15 }, { pad::ImpactType, MembraneExcitation }, { pad::ImpactHardness, 0.38 }, { pad::ImpactLevel, 0.4 }, { pad::SubLevel, 0.35 },
      { pad::SubFrequency, 58 }, { pad::SubDecay, 0.5 }, { pad::NoiseLevel, 0.18 }, { pad::NoiseType, Brown }, { pad::NoiseCutoff, 2000 }, { pad::NoiseDecay, 0.14 } },
    // 6 Metallic Drum
    { { pad::BodyModel, Hybrid }, { pad::BodyDiameter, 0.55 }, { pad::BodyTension, 0.7 }, { pad::BodyResonance, 0.62 }, { pad::BodyDamping, 0.1 },
      { pad::BodyMaterial, 0.85 }, { pad::BodyInharm, 0.5 }, { pad::BodyModalAmp, 0.72 }, { pad::BodyModeCount, 32 }, { pad::ImpactType, HardMallet },
      { pad::ImpactHardness, 0.85 }, { pad::ImpactLevel, 0.45 }, { pad::SubLevel, 0.0 }, { pad::NoiseLevel, 0.16 }, { pad::NoiseType, Metallic },
      { pad::NoiseCutoff, 9000 }, { pad::NoiseDecay, 0.35 }, { pad::VoiceWidth, 0.7 } },
    // 7 Resonant Floor Drum
    { { pad::BodyModel, GranCassa }, { pad::BodyDiameter, 0.62 }, { pad::BodyTension, 0.45 }, { pad::BodyResonance, 0.6 }, { pad::BodyDamping, 0.16 },
      { pad::BodyModalAmp, 0.55 }, { pad::BodyStrikePos, 0.35 }, { pad::ImpactType, Mallet }, { pad::ImpactHardness, 0.55 }, { pad::SubLevel, 0.2 },
      { pad::SubFrequency, 80 }, { pad::SubDecay, 0.5 }, { pad::NoiseLevel, 0.08 }, { pad::NoiseCutoff, 3500 }, { pad::NoiseDecay, 0.06 } },
    // 8 Deep Timpani: few, nearly harmonic partials that ring long
    { { pad::BodyModel, Taiko }, { pad::BodyDiameter, 0.74 }, { pad::BodyTension, 0.5 }, { pad::BodyResonance, 0.74 }, { pad::BodyDamping, 0.08 },
      { pad::BodyModalFreq, 0.86 }, { pad::BodyModeCount, 12 }, { pad::BodyStrikePos, 0.62 }, { pad::BodyModalAmp, 0.5 }, { pad::BodyCoupling, 0.05 },
      { pad::ImpactType, SoftMallet }, { pad::ImpactHardness, 0.75 }, { pad::ImpactLevel, 0.25 }, { pad::SubLevel, 0.08 }, { pad::NoiseLevel, 0.03 }, { pad::SendMaster, 0.75 } },
    // 9 Sub Impact
    { { pad::BodyLevel, 0.25 }, { pad::BodyModel, GranCassa }, { pad::BodyDiameter, 1.6 }, { pad::BodyResonance, 0.4 }, { pad::ImpactType, HeavyImpact },
      { pad::ImpactLevel, 0.3 }, { pad::ImpactBright, 0.3 }, { pad::SubLevel, 1.0 }, { pad::SubWave, Variable }, { pad::SubShape, 0.2 }, { pad::SubFrequency, 38 },
      { pad::SubDive, 20 }, { pad::SubDiveTime, 0.07 }, { pad::SubPunch, 0.6 }, { pad::SubDecay, 3.0 }, { pad::SubDrop, 5 }, { pad::SubDropTime, 1.8 },
      { pad::NoiseLevel, 0.05 }, { pad::NoiseType, Brown }, { pad::NoiseCutoff, 700 } },
    // 10 Distorted Taiko
    { { pad::BodyModel, Taiko }, { pad::BodyDiameter, 0.85 }, { pad::BodyTension, 0.5 }, { pad::BodyResonance, 0.5 }, { pad::ImpactType, HardMallet },
      { pad::ImpactHardness, 0.6 }, { pad::ImpactLevel, 0.6 }, { pad::SubLevel, 0.5 }, { pad::SubDistortion, 0.5 }, { pad::SubFrequency, 60 }, { pad::NoiseLevel, 0.25 },
      { pad::NoiseCutoff, 5200 }, { pad::NoiseDecay, 0.16 }, { pad::VoiceDrive, 0.62 }, { pad::VoiceCutoff, 7500 }, { pad::VoiceLevel, 0.62 } },
    // 11 Double Impact
    { { pad::BodyModel, Taiko }, { pad::BodyDiameter, 1.05 }, { pad::BodyTension, 0.46 }, { pad::BodyResonance, 0.48 }, { pad::ImpactType, DoubleImpact },
      { pad::ImpactDouble, 0.85 }, { pad::ImpactDoubleTime, 95 }, { pad::ImpactHardness, 0.55 }, { pad::ImpactLevel, 0.55 }, { pad::SubLevel, 0.45 },
      { pad::SubFrequency, 50 }, { pad::NoiseLevel, 0.15 } },
    // 12 Reverse Impact
    { { pad::BodyModel, Hybrid }, { pad::BodyDiameter, 1.1 }, { pad::BodyResonance, 0.6 }, { pad::BodyMaterial, 0.3 }, { pad::SubLevel, 0.4 }, { pad::SubFrequency, 45 },
      { pad::NoiseLevel, 0.45 }, { pad::NoiseType, Pink }, { pad::NoiseCutoff, 6000 }, { pad::ImpactType, HeavyImpact }, { pad::VoiceReverse, 1 },
      { pad::VoiceReverseTime, 1.6 }, { pad::VoiceReverseHit, 1 }, { pad::NoiseDecay, 0.4 }, { pad::SendMaster, 0.8 } },
    // 13 Cinematic Boom
    { { pad::BodyModel, GranCassa }, { pad::BodyDiameter, 2.1 }, { pad::BodyTension, 0.4 }, { pad::BodyResonance, 0.72 }, { pad::BodyDamping, 0.1 }, { pad::BodySize, 1.0 },
      { pad::ImpactType, HeavyImpact }, { pad::ImpactHardness, 0.4 }, { pad::ImpactLevel, 0.4 }, { pad::ImpactForce, 0.95 }, { pad::SubLevel, 0.85 },
      { pad::SubWave, Subharmonic }, { pad::SubFrequency, 56 }, { pad::SubDecay, 3.6 }, { pad::SubDrop, 7 }, { pad::SubDropTime, 2.2 }, { pad::NoiseLevel, 0.22 },
      { pad::NoiseType, Brown }, { pad::NoiseCutoff, 1200 }, { pad::NoiseDecay, 1.4 }, { pad::SendMaster, 1.0 } },
    // 14 Experimental Drum
    { { pad::BodyModel, Hybrid }, { pad::BodyDiameter, 0.7 }, { pad::BodyResonance, 0.66 }, { pad::BodyMaterial, 0.55 }, { pad::BodyInharm, 0.8 }, { pad::BodyModalFreq, 1.35 },
      { pad::ImpactType, NoiseExcitation }, { pad::SubLevel, 0.3 }, { pad::SubWave, PitchModulated }, { pad::SubShape, 0.7 }, { pad::SubFrequency, 70 },
      { pad::NoiseLevel, 0.35 }, { pad::NoiseType, Granular }, { pad::NoiseDensity, 0.45 }, { pad::NoiseCutoff, 3000 }, { pad::NoiseDecay, 0.9 }, { pad::VoiceWidth, 0.8 },
      { pad::VoiceHitPosMod, 0.6 } },
    // 15 Custom Synth Drum
    { { pad::BodyLevel, 0.4 }, { pad::BodyModel, Hybrid }, { pad::BodyDiameter, 0.6 }, { pad::BodyResonance, 0.4 }, { pad::ImpactType, TransientOnly }, { pad::ImpactTransient, 0.8 },
      { pad::SubLevel, 0.8 }, { pad::SubWave, Triangle }, { pad::SubFrequency, 55 }, { pad::SubDive, 30 }, { pad::SubDiveTime, 0.045 }, { pad::SubDecay, 0.6 },
      { pad::NoiseLevel, 0.2 }, { pad::NoiseFilter, 2 }, { pad::NoiseCutoff, 5000 }, { pad::NoiseDecay, 0.1 }, { pad::VoiceCutoff, 9000 }, { pad::VoiceFilterEnv, 1.0 },
      { filterDecay, 0.2 } }
};

constexpr double panPositions[kNumPads] = { 0, -0.18, 0, 0, 0, 0.2, 0.35, -0.35, 0.3, 0, -0.1, 0, 0, 0, 0.25, 0 };

struct Spec
{
    const char* name; const char* category;
    int    lead;                            // recipe that moves to pad 1 (C1)
    double tune, size, decay;               // semitones, diameter factor, decay factor
    double material, damping, inharm, hardness;  // offsets
    double sub, noise, drive;               // factors for sub and noise, offset for drive
    double morphX, morphY, morphAmount;
    double reverbSize, reverbDecay, reverbMix;
    int    effects;                         // combination of the bits below
    CinematicAlgorithm pattern; double tempo, intensity, density, complexity;
};

enum : int { Trans = 1, Sat = 2, Tube = 4, Mbd = 8, Crush = 16, Comp = 32, Eq = 64,
             Clean = 128 };   // no distortion anywhere: heavy bass presets that must not break up
using CA = CinematicAlgorithm;

const Spec specs[] = {
    // name                  category              lead tune  size  dec   mat    damp   inh   hard   sub  noise drive  mX   mY   mA    rS    rD    rM    fx                   pattern                     bpm  int   den   cpx
    { "Temple Thunder",      "Taiko",               0,  0.0, 1.00, 1.00, 0.00,  0.00, 0.00, 0.00,  1.0, 1.0, 0.00,  0.0, 0.0, 0.15, 0.60, 2.4,  0.45, Trans | Comp,        CA::SlowWarDrums,            84, 0.80, 0.55, 0.40 },
    { "Kodo Procession",     "Taiko",               1,  1.0, 0.95, 0.85, 0.00,  0.05, 0.00, 0.10,  0.7, 1.2, 0.00,  0.0, 0.0, 0.35, 0.45, 1.7,  0.40, Trans | Comp,        CA::RapidTaiko,             126, 0.75, 0.60, 0.50 },
    { "Odaiko Summit",       "Taiko",               0, -4.0, 1.25, 1.35, 0.00, -0.05, 0.00,-0.05,  1.2, 0.8, 0.00,  0.4, 0.0, 0.25, 0.80, 3.6,  0.55, Comp | Eq,           CA::SlowWarDrums,            66, 0.90, 0.35, 0.25 },
    { "Dry Dojo Skins",      "Taiko",               1,  2.0, 0.85, 0.50, 0.00,  0.25, 0.00, 0.15,  0.5, 1.0, 0.00,  0.0, 0.0, 0.30, 0.20, 0.7,  0.18, Trans,               CA::RapidTaiko,             138, 0.65, 0.70, 0.70 },

    { "Concert Hall Cassa",  "Orchestral Drums",    3,  0.0, 1.10, 1.15, 0.00, -0.05, 0.00,-0.15,  0.8, 0.6, 0.00,  1.0, 0.0, 0.45, 0.85, 3.4,  0.65, Eq,                  CA::EpicCrescendo,           72, 0.70, 0.40, 0.30 },
    { "Timpani Ceremony",    "Orchestral Drums",    8,  0.0, 1.00, 1.20, 0.00, -0.05, 0.00,-0.05,  0.5, 0.4, 0.00,  1.0, 0.0, 0.35, 0.75, 2.8,  0.55, Comp,                CA::EpicCrescendo,           92, 0.75, 0.50, 0.45 },
    { "Romantic Bass Drum",  "Orchestral Drums",    2, -2.0, 1.20, 1.30, 0.00, -0.05, 0.00,-0.20,  0.9, 0.5, 0.00,  1.0, 0.0, 0.60, 0.80, 3.0,  0.60, 0,                   CA::SlowWarDrums,            60, 0.60, 0.30, 0.20 },
    { "Chamber Skins",       "Orchestral Drums",    7,  1.0, 0.90, 0.80, 0.00,  0.10, 0.00,-0.05,  0.5, 0.7, 0.00,  0.8, 0.0, 0.30, 0.35, 1.3,  0.35, Eq,                  CA::IrregularPercussion,    104, 0.55, 0.50, 0.50 },

    { "Colossus Falls",      "Massive Impacts",     4, -3.0, 1.30, 1.50, 0.05, -0.05, 0.05, 0.10,  1.4, 1.3, 0.00,  0.6, 0.7, 0.45, 0.90, 4.5,  0.65, Trans | Comp | Clean, CA::MassiveFinalImpact,      80, 1.00, 0.60, 0.50 },
    { "World Ender",         "Massive Impacts",    13, -5.0, 1.35, 1.80, 0.10, -0.05, 0.10, 0.10,  1.5, 1.4, 0.20,  0.8, 1.0, 0.50, 1.00, 6.5,  0.70, Tube | Mbd | Comp,   CA::MassiveFinalImpact,      70, 1.00, 0.70, 0.60 },
    { "Granite Double",      "Massive Impacts",    11, -2.0, 1.20, 1.10, 0.00,  0.05, 0.00, 0.10,  1.2, 1.1, 0.10,  0.3, 0.5, 0.35, 0.70, 2.6,  0.50, Trans | Sat | Comp,  CA::DoubleHit,               88, 0.95, 0.55, 0.45 },
    { "Seismic Gate",        "Massive Impacts",     9, -3.0, 1.15, 0.90, 0.00,  0.10, 0.00, 0.05,  1.5, 0.9, 0.15,  0.5, 0.8, 0.40, 0.55, 1.6,  0.45, Trans | Tube | Comp, CA::DoubleHit,               96, 0.95, 0.70, 0.65 },

    { "Abyssal Pulse",       "Deep Cinematic",      9, -5.0, 1.30, 1.60, 0.00, -0.05, 0.00,-0.10,  1.6, 0.6, 0.00,  0.7, 0.2, 0.35, 0.85, 4.0,  0.50, Eq | Comp,           CA::PolyrhythmicPulse,       76, 0.80, 0.45, 0.30 },
    { "Black Water",         "Deep Cinematic",     13, -7.0, 1.40, 1.70, 0.00, -0.08, 0.00,-0.20,  1.4, 0.8, 0.00,  1.0, 0.1, 0.50, 0.95, 5.5,  0.65, 0,                   CA::SlowWarDrums,            54, 0.75, 0.25, 0.20 },
    { "Tectonic Drift",      "Deep Cinematic",      3, -4.0, 1.30, 1.50, 0.05, -0.05, 0.05,-0.05,  1.4, 1.1, 0.05,  0.6, 0.5, 0.40, 0.85, 4.2,  0.55, Sat | Comp,          CA::EpicCrescendo,           62, 0.85, 0.45, 0.40 },
    { "Heart of the Deep",   "Deep Cinematic",      2, -3.0, 1.10, 0.80, 0.00,  0.10, 0.00,-0.10,  1.4, 0.4, 0.00,  0.5, 0.0, 0.30, 0.60, 2.2,  0.35, Eq | Comp,           CA::DoubleHit,               64, 0.80, 0.30, 0.20 },

    { "Carbon Ritual",       "Hybrid Percussion",   4,  0.0, 1.00, 0.95, 0.15,  0.00, 0.10, 0.10,  1.1, 1.3, 0.12,  0.2, 1.0, 0.50, 0.55, 2.0,  0.45, Trans | Sat | Comp,  CA::TrailerBuild,           110, 0.85, 0.65, 0.55 },
    { "Synthetic Tribe",     "Hybrid Percussion",  15,  0.0, 0.95, 0.85, 0.10,  0.05, 0.10, 0.10,  1.2, 1.2, 0.10,  0.0, 1.0, 0.60, 0.45, 1.5,  0.35, Sat | Comp,          CA::RapidTaiko,             120, 0.80, 0.60, 0.70 },
    { "Voltage Drums",       "Hybrid Percussion",  10,  1.0, 0.95, 0.75, 0.20,  0.05, 0.15, 0.20,  1.1, 1.4, 0.18,  0.3, 1.0, 0.55, 0.40, 1.2,  0.30, Tube | Comp,         CA::RhythmicStutter,        128, 0.85, 0.75, 0.70 },
    { "Bronze and Circuit",  "Hybrid Percussion",   6, -1.0, 1.10, 1.20, 0.20, -0.05, 0.10, 0.05,  0.9, 1.1, 0.05,  0.4, 0.8, 0.40, 0.70, 2.8,  0.50, Comp | Eq,           CA::PolyrhythmicPulse,       98, 0.75, 0.60, 0.70 },

    { "Anvil Choir",         "Metallic",            6, -3.0, 1.30, 1.40, 0.35, -0.10, 0.20, 0.20,  0.5, 1.3, 0.00,  0.2, 0.9, 0.30, 0.75, 3.2,  0.50, Trans | Comp,        CA::IrregularPercussion,     90, 0.80, 0.55, 0.60 },
    { "Rusted Hull",         "Metallic",            6,-10.0, 1.60, 1.30, 0.45, -0.05, 0.35, 0.10,  0.9, 1.6, 0.15,  0.6, 1.0, 0.45, 0.80, 3.8,  0.50, Tube | Comp,         CA::SlowWarDrums,            72, 0.85, 0.50, 0.55 },
    { "Plate Tectonics",     "Metallic",            6, -6.0, 1.45, 1.70, 0.50, -0.10, 0.10, 0.00,  0.7, 0.9, 0.00,  0.9, 0.6, 0.35, 0.90, 4.6,  0.60, Eq,                  CA::PolyrhythmicPulse,       80, 0.70, 0.45, 0.45 },
    { "Gamelan Machine",     "Metallic",            7,  5.0, 0.80, 1.10, 0.60, -0.10, 0.25, 0.15,  0.3, 0.8, 0.00,  0.0, 0.8, 0.35, 0.50, 2.0,  0.40, Comp,                CA::ExperimentalSequence,   112, 0.65, 0.60, 0.65 },

    { "Night Siege",         "Dark Trailer",        5, -2.0, 1.15, 1.00, 0.05,  0.00, 0.05, 0.10,  1.3, 1.3, 0.18,  0.7, 0.8, 0.45, 0.70, 2.6,  0.50, Trans | Mbd | Comp,  CA::TrailerBuild,           100, 0.95, 0.70, 0.60 },
    { "Dread Engine",        "Dark Trailer",       10, -4.0, 1.20, 0.95, 0.15,  0.00, 0.15, 0.10,  1.3, 1.5, 0.25,  1.0, 1.0, 0.50, 0.65, 2.4,  0.45, Tube | Mbd | Comp,   CA::RhythmicStutter,         92, 0.95, 0.65, 0.60 },
    { "Obsidian Trailer",    "Dark Trailer",        4, -3.0, 1.25, 1.20, 0.05, -0.03, 0.05, 0.10,  1.4, 1.2, 0.00,  0.8, 0.7, 0.40, 0.85, 3.6,  0.60, Trans | Comp | Clean, CA::EpicCrescendo,           90, 1.00, 0.70, 0.70 },
    { "Last Transmission",   "Dark Trailer",       12, -5.0, 1.20, 1.30, 0.20,  0.00, 0.20, 0.00,  1.1, 1.6, 0.15,  1.0, 0.9, 0.55, 0.90, 5.0,  0.60, Crush | Comp,        CA::MassiveFinalImpact,      74, 0.95, 0.55, 0.55 },

    { "Broken Physics",      "Experimental",       14,  3.0, 0.80, 1.20, 0.30, -0.05, 0.60, 0.10,  0.8, 1.4, 0.10,  1.0, 1.0, 0.50, 0.60, 2.6,  0.45, Crush,               CA::ExperimentalSequence,   106, 0.80, 0.60, 0.90 },
    { "Granular Ghosts",     "Experimental",       14, -5.0, 1.10, 1.60, 0.10, -0.05, 0.40,-0.10,  0.7, 1.9, 0.00,  0.5, 0.6, 0.40, 1.00, 7.0,  0.75, Eq,                  CA::ExperimentalSequence,    70, 0.60, 0.45, 0.80 },
    { "Bit Decay",           "Experimental",       15, -2.0, 0.90, 0.80, 0.20,  0.00, 0.40, 0.15,  1.2, 1.3, 0.20,  0.8, 1.0, 0.65, 0.40, 1.4,  0.30, Crush | Sat | Comp,  CA::RhythmicStutter,        132, 0.85, 0.80, 0.90 },
    { "Infinite Membrane",   "Experimental",        8, -7.0, 1.40, 2.60, 0.25, -0.10, 0.30,-0.15,  0.7, 0.8, 0.00,  1.0, 0.5, 0.45, 1.00, 9.0,  0.70, Eq,                  CA::PolyrhythmicPulse,       58, 0.65, 0.40, 0.60 },

    { "Marching Titans",     "Rhythmic Patterns",   5,  0.0, 1.10, 0.85, 0.00,  0.05, 0.00, 0.08,  1.1, 1.1, 0.06,  0.3, 0.3, 0.30, 0.55, 1.8,  0.40, Trans | Comp,        CA::SlowWarDrums,           108, 0.90, 0.85, 0.85 },
    { "Pursuit Engine",      "Rhythmic Patterns",   1,  1.0, 0.95, 0.65, 0.05,  0.12, 0.00, 0.15,  0.9, 1.2, 0.08,  0.1, 0.7, 0.35, 0.40, 1.1,  0.28, Trans | Sat | Comp,  CA::RapidTaiko,             148, 0.90, 0.85, 0.80 },
    { "Three Against Four",  "Rhythmic Patterns",   0,  0.0, 1.00, 0.85, 0.00,  0.05, 0.00, 0.05,  0.9, 1.0, 0.00,  0.2, 0.4, 0.25, 0.50, 1.8,  0.38, Comp,                CA::PolyrhythmicPulse,      104, 0.80, 0.80, 0.90 },
    { "Uneven Ground",       "Rhythmic Patterns",   7, -1.0, 1.05, 0.80, 0.05,  0.06, 0.05, 0.08,  1.0, 1.1, 0.05,  0.3, 0.6, 0.30, 0.50, 1.6,  0.38, Trans | Comp,        CA::IrregularPercussion,    118, 0.85, 0.75, 0.80 },

    { "Braam Drum",          "Designed Hits",      13, -4.0, 1.25, 1.50, 0.20, -0.05, 0.15, 0.05,  1.5, 1.2, 0.35,  1.0, 0.8, 0.45, 0.85, 4.0,  0.55, Tube | Mbd | Comp,   CA::DoubleHit,               75, 1.00, 0.35, 0.30 },
    { "Suction and Slam",    "Designed Hits",      12, -2.0, 1.15, 1.10, 0.10,  0.00, 0.05, 0.10,  1.3, 1.5, 0.12,  0.5, 0.8, 0.40, 0.80, 3.0,  0.55, Trans | Sat | Comp,  CA::MassiveFinalImpact,      85, 1.00, 0.50, 0.40 },
    { "Falling Monolith",    "Designed Hits",       9, -2.0, 1.30, 1.90, 0.00, -0.05, 0.00, 0.00,  1.6, 1.1, 0.10,  0.6, 0.6, 0.35, 0.95, 5.0,  0.55, Sat | Comp,          CA::MassiveFinalImpact,      65, 1.00, 0.40, 0.30 },
    { "Shattered Bell",      "Designed Hits",       6, -8.0, 1.50, 1.90, 0.55, -0.10, 0.55, 0.10,  0.9, 1.4, 0.12,  1.0, 1.0, 0.35, 0.95, 6.0,  0.65, Mbd | Eq,            CA::TrailerBuild,            84, 0.85, 0.50, 0.70 },
};
constexpr int numSpecs = static_cast<int> (std::size (specs));
static_assert (numSpecs >= 40);

void set (TitanPreset& preset, int parameter, double value)
{
    preset[parameter] = ParameterRegistry::get()[parameter].constrain (value);
}
void setPad (TitanPreset& preset, int padIndex, int p, double value) { set (preset, padParameter (padIndex, p), value); }

void route (TitanPreset& p, int slot, int source, int destination, double depth, int polarity)
{
    set (p, glob::matrixParam (slot, matrix::Source), source);
    set (p, glob::matrixParam (slot, matrix::Destination), destination);
    set (p, glob::matrixParam (slot, matrix::Depth), depth);
    set (p, glob::matrixParam (slot, matrix::Polarity), polarity);
}
} // namespace

const char* defaultPadName (int index)
{
    constexpr const char* names[kNumPads] = { "Deep Taiko", "Grand Taiko", "Cinematic Bass Drum", "Massive Gran Cassa", "Hybrid Impact", "Low War Drum",
        "Metallic Drum", "Resonant Floor Drum", "Deep Timpani", "Sub Impact", "Distorted Taiko", "Double Impact", "Reverse Impact", "Cinematic Boom",
        "Experimental Drum", "Custom Synth Drum" };
    return index >= 0 && index < kNumPads ? names[index] : "";
}

void applyDrumRecipe (TitanPreset& preset, int padIndex, int recipe)
{
    const auto& registry = ParameterRegistry::get();
    for (int p = 0; p < pad::Count; ++p)
        if (p != pad::VoiceNote)
            preset.pad (padIndex, p) = registry[padParameter (padIndex, p)].defaultValue;
    for (const auto& [p, value] : recipes[recipe])
        setPad (preset, padIndex, p, value);
    setPad (preset, padIndex, pad::VoicePan, panPositions[recipe]);
}

int numFactoryPresets() { return numSpecs; }

TitanPreset makeFactoryPreset (int index)
{
    index = std::clamp (index, 0, numSpecs - 1);
    const auto& s = specs[index];
    TitanPreset p;
    p.name = s.name;
    p.category = s.category;
    p.author = "TITAN Factory";
    p.description = std::string (defaultPadName (s.lead)) + " lead, " + cinematicAlgorithmName (s.pattern) + " pattern";

    // The lead drum swaps places with pad 1, so C1 always plays the signature sound.
    for (int padIndex = 0; padIndex < kNumPads; ++padIndex)
    {
        const int recipe = padIndex == 0 ? s.lead : padIndex == s.lead ? 0 : padIndex;
        applyDrumRecipe (p, padIndex, recipe);
        p.padNames[static_cast<std::size_t> (padIndex)] = defaultPadName (recipe);
        const auto adjust = [&] (int parameter, auto change) { setPad (p, padIndex, parameter, change (p.pad (padIndex, parameter))); };
        const auto variation = [&] (int purpose, double depth)
        {
            return depth * (2.0 * hash01 (0x7174, static_cast<std::uint64_t> (index), static_cast<std::uint64_t> (padIndex), static_cast<std::uint64_t> (purpose)) - 1.0);
        };
        adjust (pad::VoicePitch,     [&] (double v) { return v + s.tune + variation (1, 0.8); });
        adjust (pad::SubFrequency,   [&] (double v) { return v * semitones (-0.5 * s.tune); });    // subs follow half way: they must stay audible
        adjust (pad::BodyDiameter,   [&] (double v) { return v * s.size * (1.0 + variation (2, 0.05)); });
        adjust (pad::VoiceDecay,     [&] (double v) { return v * s.decay; });
        adjust (pad::BodyMaterial,   [&] (double v) { return v + s.material; });
        adjust (pad::BodyDamping,    [&] (double v) { return v + s.damping + variation (3, 0.03); });
        adjust (pad::BodyInharm,     [&] (double v) { return v + s.inharm; });
        adjust (pad::ImpactHardness, [&] (double v) { return v + s.hardness + variation (4, 0.05); });
        adjust (pad::SubLevel,       [&] (double v) { return v * s.sub; });
        adjust (pad::NoiseLevel,     [&] (double v) { return v * s.noise; });
        adjust (pad::VoiceDrive,     [&] (double v) { return v + s.drive; });
        adjust (pad::BodyStrikePos,  [&] (double v) { return v + variation (5, 0.08); });
    }

    set (p, glob::MorphX, s.morphX);
    set (p, glob::MorphY, s.morphY);
    set (p, glob::MorphAmount, s.morphAmount);
    set (p, glob::RevSize, s.reverbSize);
    set (p, glob::RevDecay, s.reverbDecay);
    set (p, glob::RevPreDelay, 8.0 + 30.0 * s.reverbSize);
    set (p, glob::RevDamp, 7500.0 - 3500.0 * s.reverbSize);
    set (p, glob::fxMix (fx::Reverb), s.reverbMix);
    set (p, glob::Tempo, s.tempo);

    const auto enable = [&] (int bit, int effect) { set (p, glob::fxOn (effect), (s.effects & bit) ? 1.0 : 0.0); };
    enable (Trans, fx::TransientDesigner);
    enable (Sat, fx::Saturation);
    enable (Tube, fx::TubeDrive);
    enable (Mbd, fx::MultibandDistortion);
    enable (Crush, fx::BitCrusher);
    enable (Comp, fx::MultibandCompressor);
    enable (Eq, fx::ParametricEq);
    set (p, glob::LimGain, 3.0);
    set (p, glob::CompLow, -12.0);          // keeps the weight of the bass
    if (s.effects & Clean)
    {
        set (p, glob::LimGain, 0.0);
        for (int i = 0; i < morph::NumIdentities; ++i)
            set (p, glob::morphParam (i, morph::VoiceDriveTarget), 0.0);
        for (int padIndex = 0; padIndex < kNumPads; ++padIndex)
        {
            setPad (p, padIndex, pad::VoiceDrive, 0.0);
            setPad (p, padIndex, pad::SubDistortion, 0.0);
        }
    }
    set (p, glob::EqLowGain, 2.5);
    set (p, glob::EqMid1Gain, -2.5);
    set (p, glob::EqHighGain, 1.5);
    set (p, glob::SatDrive, 3.0 + 4.0 * s.intensity);
    set (p, glob::CrushBits, 8.0 + 4.0 * (1.0 - s.complexity));
    set (p, glob::CrushRate, 14000.0);
    set (p, glob::fxMix (fx::BitCrusher), 0.55);
    set (p, glob::fxMix (fx::MultibandDistortion), 0.6);
    set (p, glob::fxMix (fx::TubeDrive), 0.7);

    // Every kit is playable: velocity opens the sound, the mod wheel adds morph-like dirt, aftertouch room.
    route (p, 0, 9, 14 - 1, 0.10, 0);       // velocity -> filter cutoff
    route (p, 1, 11, 18, 0.45, 0);          // mod wheel -> distortion
    route (p, 2, 10, 19, 0.40, 0);          // aftertouch -> reverb send
    route (p, 3, 13, 8, 0.06, 2);           // random -> strike position
    if (std::string_view (s.category) == "Experimental")
    {
        set (p, glob::lfoParam (0, lfo::Wave), 6);
        set (p, glob::lfoParam (0, lfo::Rate), 0.7 + 2.0 * s.complexity);
        route (p, 4, 5, 1, 0.12 * s.complexity, 2);     // LFO 1 -> diameter
        set (p, glob::lfoParam (1, lfo::Wave), 0);
        set (p, glob::lfoParam (1, lfo::Rate), 0.23);
        route (p, 5, 6, 17, 0.35, 2);                   // LFO 2 -> stereo position
        set (p, glob::MorphRandom, 0.4);
    }
    if (s.pattern == CA::EpicCrescendo || s.pattern == CA::TrailerBuild)
        route (p, 6, 14, 19, 0.25, 0);                  // sequencer position -> reverb: builds open up
    if (std::string_view (s.name) == "Colossus Falls")  // the swell announces the impact, it must not cover it
        setPad (p, 12, pad::VoiceLevel, 0.2);
    if (index == 31)                                    // Infinite Membrane lives up to its name on two pads
        for (const int padIndex : { 0, 8 })
        {
            setPad (p, padIndex, pad::VoiceInfinite, 1.0);
            setPad (p, padIndex, pad::VoiceRetrigger, 1.0);
            setPad (p, padIndex, pad::VoiceLevel, 0.45);
        }

    // Pattern A is the main groove, B a variation, C a denser mutation, D the crescendo into the next section.
    GeneratorSettings g;
    g.intensity = s.intensity;
    g.density = s.density;
    g.complexity = s.complexity;
    g.randomness = 0.2;
    g.seed = 1000 + static_cast<std::uint64_t> (index);
    auto& q = *p.sequence;
    generateCinematic (q.patterns[0], s.pattern, g);
    q.patterns[0].settings.seed = static_cast<std::uint32_t> (g.seed);
    q.patterns[1] = q.patterns[0];
    variatePattern (q.patterns[1], 0.6, g.seed + 1);
    q.patterns[2] = q.patterns[0];
    mutatePattern (q.patterns[2], 0.5, g.seed + 2);
    generateFill (q.patterns[2], 48, 16, g);
    auto finale = g;
    finale.seed += 3;
    generateCinematic (q.patterns[3], s.pattern == CA::EpicCrescendo ? CA::TrailerBuild : CA::EpicCrescendo, finale);
    for (int i = 0; i < 4; ++i)
        q.chain[static_cast<std::size_t> (i)] = { i, 1, 0 };
    q.chainLength = 4;

    q.scenes[1] = { 0, 0.7f, 0.75f, 0.0f, 0.10f };      // restrained
    q.scenes[2] = { 0, 1.0f, 1.0f, 0.0f, 0.15f };       // full
    q.scenes[3] = { 0, 1.1f, 1.0f, -2.0f, 0.05f };      // heavy
    const ArrangementEntry song[] = { { 0, 2, 1 }, { 1, 2, 2 }, { 2, 1, 2 }, { 3, 1, 3 } };
    std::copy (std::begin (song), std::end (song), q.song.begin());
    q.songLength = 4;
    return p;
}
} // namespace titan
