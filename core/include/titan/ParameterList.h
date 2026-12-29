// TITAN DRUMS - the single source of truth for parameters.
//
// X (enum, id, name, type, scale, min, max, default, unit, automatable, choices)
// The enums and the runtime registry are both generated from these lists.
#pragma once

// ---------------------------------------------------------------------------- per pad
#define TITAN_PAD_PARAMETERS(X) \
    /* BODY ENGINE */ \
    X (BodyLevel,      "body.level",        "Body Level",        Float,   Linear,      0,    1,    0.8,  "",   true,  "") \
    X (BodyModel,      "body.model",        "Body Model",        Choice,  Linear,      0,    2,    0,    "",   true,  "Taiko|Gran Cassa|Hybrid Membrane") \
    X (BodyDiameter,   "body.diameter",     "Diameter",          Float,   Logarithmic, 0.15, 2.4,  0.9,  "m",  true,  "") \
    X (BodyTension,    "body.tension",      "Tension",           Float,   Linear,      0,    1,    0.45, "",   true,  "") \
    X (BodyDamping,    "body.damping",      "Damping",           Float,   Linear,      0,    1,    0.25, "",   true,  "") \
    X (BodyResonance,  "body.resonance",    "Resonance",         Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (BodyMaterial,   "body.material",     "Material",          Float,   Linear,      0,    1,    0.1,  "",   true,  "") \
    X (BodySize,       "body.size",         "Body Size",         Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (BodyDepth,      "body.depth",        "Body Depth",        Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (BodyStrikePos,  "body.strikePosition","Strike Position",  Float,   Linear,      0,    1,    0.3,  "",   true,  "") \
    X (BodyModeCount,  "body.modeCount",    "Mode Count",        Integer, Linear,      4,    32,   24,   "",   false, "") \
    X (BodyModalFreq,  "body.modalFrequency","Modal Frequency",  Float,   Logarithmic, 0.5,  2,    1,    "x",  true,  "") \
    X (BodyModalAmp,   "body.modalAmplitude","Modal Amplitude",  Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (BodyModalDecay, "body.modalDecay",   "Modal Decay",       Float,   Logarithmic, 0.25, 4,    1,    "x",  true,  "") \
    X (BodyInharm,     "body.inharmonicity","Inharmonicity",     Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (BodyCoupling,   "body.coupling",     "Coupling",          Float,   Linear,      0,    1,    0.3,  "",   true,  "") \
    X (BodyExcitation, "body.excitation",   "Excitation Force",  Float,   Linear,      0,    2,    1,    "",   true,  "") \
    /* IMPACT ENGINE */ \
    X (ImpactLevel,    "impact.level",      "Impact Level",      Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (ImpactType,     "impact.type",       "Impact Type",       Choice,  Linear,      0,    8,    1,    "",   true,  "Impulse|Mallet|Soft Mallet|Hard Mallet|Heavy Impact|Double Impact|Noise Excitation|Membrane Excitation|Transient") \
    X (ImpactForce,    "impact.force",      "Impact Force",      Float,   Linear,      0,    1,    0.7,  "",   true,  "") \
    X (ImpactHardness, "impact.hardness",   "Mallet Hardness",   Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (ImpactAttack,   "impact.attack",     "Impact Attack",     Float,   Linear,      0,    50,   0,    "ms", true,  "") \
    X (ImpactTransient,"impact.transient",  "Transient Amount",  Float,   Linear,      0,    1,    0.35, "",   true,  "") \
    X (ImpactBright,   "impact.brightness", "Impact Brightness", Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (ImpactShape,    "impact.shape",      "Excitation Shape",  Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (ImpactDuration, "impact.duration",   "Excitation Duration",Float,  Logarithmic, 0.25, 4,    1,    "x",  true,  "") \
    X (ImpactDouble,   "impact.double",     "Double Strike Amount",Float, Linear,      0,    1,    0,    "",   true,  "") \
    X (ImpactDoubleTime,"impact.doubleTime","Double Strike Time",Float,   Logarithmic, 5,    200,  35,   "ms", true,  "") \
    X (ImpactRandom,   "impact.randomness", "Impact Randomness", Float,   Linear,      0,    1,    0.15, "",   true,  "") \
    /* SUB ENGINE */ \
    X (SubLevel,       "sub.level",         "Sub Amount",        Float,   Linear,      0,    1,    0.4,  "",   true,  "") \
    X (SubWave,        "sub.waveform",      "Sub Waveform",      Choice,  Linear,      0,    4,    0,    "",   true,  "Sine|Triangle|Variable|Pitch-Modulated Sine|Subharmonic") \
    X (SubFrequency,   "sub.frequency",     "Sub Frequency",     Float,   Logarithmic, 16,   200,  48,   "Hz", true,  "") \
    X (SubShape,       "sub.shape",         "Sub Shape",         Float,   Linear,      0,    1,    0.3,  "",   true,  "") \
    X (SubPunch,       "sub.punch",         "Sub Punch",         Float,   Linear,      0,    1,    0.3,  "",   true,  "") \
    X (SubDrop,        "sub.drop",          "Sub Drop",          Float,   Linear,      0,    36,   0,    "st", true,  "") \
    X (SubDropTime,    "sub.dropTime",      "Sub Drop Time",     Float,   Logarithmic, 0.05, 6,    1,    "s",  true,  "") \
    X (SubDive,        "sub.pitchDive",     "Pitch Dive",        Float,   Linear,      0,    48,   6,    "st", true,  "") \
    X (SubDiveTime,    "sub.pitchDiveTime", "Pitch Dive Time",   Float,   Logarithmic, 0.005,1,    0.05, "s",  true,  "") \
    X (SubPitchEnv,    "sub.pitchEnvelope", "Sub Pitch Env",     Float,   Linear,      -48,  48,   0,    "st", true,  "") \
    X (SubSustain,     "sub.sustain",       "Sub Sustain",       Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (SubDecay,       "sub.decay",         "Sub Decay",         Float,   Logarithmic, 0.05, 12,   0.9,  "s",  true,  "") \
    X (SubHarmonics,   "sub.harmonics",     "Harmonic Enhancement",Float, Linear,      0,    1,    0.1,  "",   true,  "") \
    X (SubPhaseReset,  "sub.phaseReset",    "Phase Reset",       Boolean, Linear,      0,    1,    1,    "",   false, "") \
    X (SubDistortion,  "sub.distortion",    "Sub Distortion",    Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (SubWidth,       "sub.width",         "Sub Stereo Width",  Float,   Linear,      0,    1,    0,    "",   true,  "") \
    /* NOISE ENGINE */ \
    X (NoiseLevel,     "noise.level",       "Noise Amount",      Float,   Linear,      0,    1,    0.15, "",   true,  "") \
    X (NoiseType,      "noise.type",        "Noise Type",        Choice,  Linear,      0,    5,    0,    "",   true,  "White|Pink|Brown|Filtered|Metallic|Granular") \
    X (NoiseDensity,   "noise.density",     "Noise Density",     Float,   Linear,      0,    1,    1,    "",   true,  "") \
    X (NoiseColor,     "noise.color",       "Noise Color",       Float,   Linear,      -1,   1,    0,    "",   true,  "") \
    X (NoiseCutoff,    "noise.cutoff",      "Noise Cutoff",      Float,   Logarithmic, 40,   20000,5000, "Hz", true,  "") \
    X (NoiseResonance, "noise.resonance",   "Noise Resonance",   Float,   Linear,      0,    1,    0.1,  "",   true,  "") \
    X (NoiseFilter,    "noise.filter",      "Noise Filter",      Choice,  Linear,      0,    2,    0,    "",   true,  "Low-pass|Band-pass|High-pass") \
    X (NoiseAttack,    "noise.attack",      "Noise Attack",      Float,   Linear,      0,    2000, 0,    "ms", true,  "") \
    X (NoiseDecay,     "noise.decay",       "Noise Decay",       Float,   Logarithmic, 0.005,8,    0.15, "s",  true,  "") \
    X (NoiseSweep,     "noise.sweep",       "Noise Filter Sweep",Float,   Linear,      -6,   6,    0,    "oct",true,  "") \
    X (NoiseMod,       "noise.modulation",  "Noise Modulation",  Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (NoiseRandom,    "noise.randomness",  "Noise Randomness",  Float,   Linear,      0,    1,    0.1,  "",   true,  "") \
    X (NoiseTexture,   "noise.texture",     "Transient Texture", Float,   Linear,      0,    1,    0.2,  "",   true,  "") \
    /* VOICE */ \
    X (VoiceLevel,     "voice.level",       "Pad Level",         Float,   Linear,      0,    1,    0.8,  "",   true,  "") \
    X (VoicePan,       "voice.pan",         "Stereo Position",   Float,   Linear,      -1,   1,    0,    "",   true,  "") \
    X (VoicePitch,     "voice.pitch",       "Pitch",             Float,   Linear,      -36,  36,   0,    "st", true,  "") \
    X (VoicePitchEnv,  "voice.pitchEnvelope","Pitch Env Amount", Float,   Linear,      -24,  24,   0,    "st", true,  "") \
    X (VoiceDecay,     "voice.decay",       "Decay",             Float,   Logarithmic, 0.1,  4,    1,    "x",  true,  "") \
    X (VoiceCutoff,    "voice.cutoff",      "Filter Cutoff",     Float,   Logarithmic, 30,   20000,20000,"Hz", true,  "") \
    X (VoiceReso,      "voice.filterResonance","Filter Resonance",Float,  Linear,      0,    1,    0,    "",   true,  "") \
    X (VoiceFilterEnv, "voice.filterEnvelope","Filter Env Amount",Float,  Linear,      -8,   8,    0,    "oct",true,  "") \
    X (VoiceDrive,     "voice.distortion",  "Distortion",        Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (VoiceWidth,     "voice.width",       "Body Stereo Width", Float,   Linear,      0,    1,    0.35, "",   true,  "") \
    X (VoiceVelSens,   "voice.velocitySensitivity","Velocity Sensitivity",Float,Linear,0,    1,    0.8,  "",   false, "") \
    X (VoiceVelMorph,  "voice.velocityMorph","Velocity Morph",   Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (VoiceHumanize,  "voice.microVariation","Micro Variation", Float,   Linear,      0,    1,    0.15, "",   true,  "") \
    X (VoiceRandomHit, "voice.randomImpact","Random Impact",     Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (VoiceHitPosMod, "voice.hitPositionMod","Hit Position Modulation",Float,Linear,  0,    1,    0,    "",   true,  "") \
    X (VoiceStrikes,   "voice.multiStrike", "Multi-Strike Count",Integer, Linear,      1,    8,    1,    "",   true,  "") \
    X (VoiceStrikeTime,"voice.multiStrikeTime","Multi-Strike Spacing",Float,Logarithmic,8,   500,  70,   "ms", true,  "") \
    X (VoiceStrikeRamp,"voice.multiStrikeRamp","Multi-Strike Ramp",Float, Linear,      -1,   1,    -0.4, "",   true,  "") \
    X (VoiceReverse,   "voice.reverse",     "Reverse Engine",    Boolean, Linear,      0,    1,    0,    "",   true,  "") \
    X (VoiceReverseTime,"voice.reverseTime","Reverse Time",      Float,   Logarithmic, 0.1,  8,    1.5,  "s",  true,  "") \
    X (VoiceReverseBeats,"voice.reverseBeats","Reverse Length (0 = use time)",Float,Linear,0, 16,   0,    "beats",true,"") \
    X (VoiceReverseHit,"voice.reverseHit",  "Reverse Final Hit", Boolean, Linear,      0,    1,    1,    "",   true,  "") \
    X (VoiceFreeze,    "voice.freeze",      "Freeze",            Boolean, Linear,      0,    1,    0,    "",   true,  "") \
    X (VoiceInfinite,  "voice.infinite",    "Infinite Decay",    Boolean, Linear,      0,    1,    0,    "",   true,  "") \
    X (VoiceNote,      "voice.midiNote",    "MIDI Note",         Integer, Linear,      0,    127,  36,   "",   false, "") \
    X (VoiceChoke,     "voice.chokeGroup",  "Choke Group",       Integer, Linear,      0,    8,    0,    "",   false, "") \
    X (VoicePriority,  "voice.priority",    "Voice Priority",    Integer, Linear,      0,    3,    1,    "",   false, "") \
    X (VoiceRetrigger, "voice.retrigger",   "Retrigger",         Choice,  Linear,      0,    1,    0,    "",   false, "Overlap|Cut Previous") \
    X (VoiceNoteOff,   "voice.noteOff",     "Note Off",          Choice,  Linear,      0,    1,    0,    "",   false, "Ignore|Release") \
    X (SendBody,       "send.body",         "Body Reverb Send",  Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (SendImpact,     "send.impact",       "Impact Reverb Send",Float,   Linear,      0,    1,    0.55, "",   true,  "") \
    X (SendSub,        "send.sub",          "Sub Reverb Send",   Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (SendNoise,      "send.noise",        "Noise Reverb Send", Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (SendMaster,     "send.reverb",       "Reverb Send",       Float,   Linear,      0,    1,    0.7,  "",   true,  "") \
    X (SendDirect,     "send.direct",       "Direct Out (skip FX)",Float, Linear,      0,    1,    0,    "",   true,  "")

// Four envelopes per pad: ENV 1 amp, 2 pitch, 3 timbre, 4 modulation.
#define TITAN_ENVELOPE_PARAMETERS(X) \
    X (Attack,  "attack",  "Attack",  Float,  Logarithmic, 0.0001, 10, 0.0001, "s", true,  "") \
    X (Hold,    "hold",    "Hold",    Float,  Linear,      0,      5,  0,      "s", false, "") \
    X (Decay,   "decay",   "Decay",   Float,  Logarithmic, 0.002,  30, 0.3,    "s", true,  "") \
    X (Sustain, "sustain", "Sustain", Float,  Linear,      0,      1,  0,      "",  true,  "") \
    X (Release, "release", "Release", Float,  Logarithmic, 0.002,  20, 0.15,   "s", false, "") \
    X (Curve,   "curve",   "Curve",   Choice, Linear,      0,      3,  1,      "",  false, "Linear|Exponential|Logarithmic|Custom") \
    X (Shape,   "shape",   "Curve Shape", Float, Linear,   -1,     1,  0.5,    "",  false, "")

// ---------------------------------------------------------------------------- global
#define TITAN_GLOBAL_PARAMETERS(X) \
    X (MasterGain,     "master.gain",       "Master Gain",       Float,   Linear,      -60,  12,   0,    "dB", true,  "") \
    X (ImpactMacro,    "macro.globalImpact","Global Impact",     Float,   Linear,      0,    1,    0.5,  "",   true,  "") \
    X (Freeze,         "macro.freeze",      "Freeze All",        Boolean, Linear,      0,    1,    0,    "",   true,  "") \
    X (Polyphony,      "voice.polyphony",   "Polyphony",         Integer, Linear,      1,    32,   16,   "",   false, "") \
    X (MorphX,         "morph.x",           "Morph X",           Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (MorphY,         "morph.y",           "Morph Y",           Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (MorphAmount,    "morph.amount",      "Morph Amount",      Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (MorphRandom,    "morph.random",      "Morph Randomization",Float,  Linear,      0,    1,    0,    "",   true,  "") \
    X (MorphModSource, "morph.modSource",   "Morph Mod Source",  Choice,  Linear,      0,    4,    0,    "",   false, "Off|LFO 1|LFO 2|LFO 3|LFO 4") \
    X (MorphModDepth,  "morph.modDepth",    "Morph Modulation",  Float,   Linear,      -1,   1,    0,    "",   true,  "") \
    X (MatrixSmooth,   "matrix.smoothing",  "Modulation Smoothing",Float, Linear,      0,    200,  5,    "ms", false, "") \
    X (MidiChannel,    "midi.channel",      "MIDI Channel (0 = omni)",Integer,Linear,  0,    16,   0,    "",   false, "") \
    X (MidiPerform,    "midi.performance",  "Performance Notes", Boolean, Linear,      0,    1,    1,    "",   false, "") \
    X (MidiPerformBase,"midi.performanceBase","Performance Base Note",Integer,Linear,  0,    104,  0,    "",   false, "") \
    X (BendRange,      "midi.bendRange",    "Pitch Bend Range",  Float,   Linear,      0,    24,   2,    "st", false, "") \
    X (Tempo,          "seq.tempo",         "Tempo",             Float,   Linear,      20,   300,  100,  "BPM",true,  "") \
    X (HostSync,       "seq.hostSync",      "Host Sync",         Boolean, Linear,      0,    1,    1,    "",   false, "") \
    X (SeqEnable,      "seq.enable",        "Sequencer On",      Boolean, Linear,      0,    1,    1,    "",   true,  "") \
    X (SeqMode,        "seq.mode",          "Playback Mode",     Choice,  Linear,      0,    2,    0,    "",   true,  "Pattern|Chain|Song") \
    X (SeqSwing,       "seq.swing",         "Swing",             Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (SeqDensity,     "seq.density",       "Rhythm Density",    Float,   Linear,      0,    1,    1,    "",   true,  "") \
    X (SeqSwitchQuant, "seq.switchQuantize","Pattern Switch Quantize",Choice,Linear,   0,    3,    2,    "",   false, "Immediate|Beat|Bar|Pattern End") \
    X (SeqRecord,      "seq.record",        "Record",            Boolean, Linear,      0,    1,    0,    "",   false, "") \
    X (SeqRecordQuant, "seq.recordQuantize","Record Quantize",   Boolean, Linear,      0,    1,    1,    "",   false, "") \
    X (RollSpeed,      "roll.speed",        "Roll Speed",        Float,   Logarithmic, 1,    32,   8,    "/beat",true,"") \
    X (RollDensity,    "roll.density",      "Roll Density",      Float,   Linear,      0,    1,    1,    "",   true,  "") \
    X (RollLength,     "roll.length",       "Roll Length",       Float,   Logarithmic, 0.5,  32,   4,    "beats",true,"") \
    X (RollCrescendo,  "roll.crescendo",    "Roll Crescendo",    Float,   Linear,      -1,   1,    0.8,  "",   true,  "") \
    X (RollHumanize,   "roll.humanize",     "Roll Humanize",     Float,   Linear,      0,    1,    0.2,  "",   true,  "") \
    X (RollFinal,      "roll.finalImpact",  "Roll Final Impact", Boolean, Linear,      0,    1,    1,    "",   false, "") \
    X (FillIntensity,  "fill.intensity",    "Fill Intensity",    Float,   Linear,      0,    1,    0.7,  "",   true,  "") \
    X (FillDensity,    "fill.density",      "Fill Density",      Float,   Linear,      0,    1,    0.6,  "",   true,  "") \
    X (FxParallelGain, "fx.parallelGain",   "Parallel Path Gain",Float,   Linear,      0,    1,    0.7,  "",   true,  "") \
    X (TransAttack,    "fx.transient.attack","Transient Attack", Float,   Linear,      -1,   1,    0.3,  "",   true,  "") \
    X (TransSustain,   "fx.transient.sustain","Transient Sustain",Float,  Linear,      -1,   1,    0,    "",   true,  "") \
    X (SatDrive,       "fx.saturation.drive","Saturation Drive", Float,   Linear,      0,    36,   6,    "dB", true,  "") \
    X (SatTone,        "fx.saturation.tone","Saturation Tone",   Float,   Logarithmic, 500,  20000,14000,"Hz", true,  "") \
    X (TubeDrive,      "fx.drive.amount",   "Tube Drive",        Float,   Linear,      0,    36,   8,    "dB", true,  "") \
    X (TubeBias,       "fx.drive.bias",     "Tube Bias",         Float,   Linear,      0,    1,    0.3,  "",   true,  "") \
    X (MbdLow,         "fx.distortion.low", "Dist Low Drive",    Float,   Linear,      0,    40,   4,    "dB", true,  "") \
    X (MbdMid,         "fx.distortion.mid", "Dist Mid Drive",    Float,   Linear,      0,    40,   12,   "dB", true,  "") \
    X (MbdHigh,        "fx.distortion.high","Dist High Drive",   Float,   Linear,      0,    40,   8,    "dB", true,  "") \
    X (MbdXLow,        "fx.distortion.crossoverLow","Dist Crossover Low",Float,Logarithmic,60,600, 160,  "Hz", true,  "") \
    X (MbdXHigh,       "fx.distortion.crossoverHigh","Dist Crossover High",Float,Logarithmic,800,10000,2500,"Hz",true,"") \
    X (CrushBits,      "fx.crusher.bits",   "Crusher Bits",      Float,   Linear,      2,    24,   12,   "bit",true,  "") \
    X (CrushRate,      "fx.crusher.rate",   "Crusher Rate",      Float,   Logarithmic, 500,  48000,16000,"Hz", true,  "") \
    X (CompLow,        "fx.compressor.lowThreshold","Comp Low Threshold",Float,Linear, -60,  0,    -18,  "dB", true,  "") \
    X (CompMid,        "fx.compressor.midThreshold","Comp Mid Threshold",Float,Linear, -60,  0,    -20,  "dB", true,  "") \
    X (CompHigh,       "fx.compressor.highThreshold","Comp High Threshold",Float,Linear,-60, 0,    -24,  "dB", true,  "") \
    X (CompRatio,      "fx.compressor.ratio","Comp Ratio",       Float,   Logarithmic, 1,    20,   3,    ":1", true,  "") \
    X (CompAttack,     "fx.compressor.attack","Comp Attack",     Float,   Logarithmic, 0.1,  100,  12,   "ms", true,  "") \
    X (CompRelease,    "fx.compressor.release","Comp Release",   Float,   Logarithmic, 10,   1000, 140,  "ms", true,  "") \
    X (CompMakeup,     "fx.compressor.makeup","Comp Makeup",     Float,   Linear,      0,    24,   3,    "dB", true,  "") \
    X (EqLowFreq,      "fx.eq.lowFrequency","EQ Low Freq",       Float,   Logarithmic, 20,   500,  70,   "Hz", true,  "") \
    X (EqLowGain,      "fx.eq.lowGain",     "EQ Low Gain",       Float,   Linear,      -18,  18,   0,    "dB", true,  "") \
    X (EqMid1Freq,     "fx.eq.mid1Frequency","EQ Mid 1 Freq",    Float,   Logarithmic, 60,   4000, 300,  "Hz", true,  "") \
    X (EqMid1Gain,     "fx.eq.mid1Gain",    "EQ Mid 1 Gain",     Float,   Linear,      -18,  18,   0,    "dB", true,  "") \
    X (EqMid1Q,        "fx.eq.mid1Q",       "EQ Mid 1 Q",        Float,   Logarithmic, 0.2,  10,   0.9,  "",   true,  "") \
    X (EqMid2Freq,     "fx.eq.mid2Frequency","EQ Mid 2 Freq",    Float,   Logarithmic, 300,  12000,2500, "Hz", true,  "") \
    X (EqMid2Gain,     "fx.eq.mid2Gain",    "EQ Mid 2 Gain",     Float,   Linear,      -18,  18,   0,    "dB", true,  "") \
    X (EqMid2Q,        "fx.eq.mid2Q",       "EQ Mid 2 Q",        Float,   Logarithmic, 0.2,  10,   0.9,  "",   true,  "") \
    X (EqHighFreq,     "fx.eq.highFrequency","EQ High Freq",     Float,   Logarithmic, 1500, 18000,8000, "Hz", true,  "") \
    X (EqHighGain,     "fx.eq.highGain",    "EQ High Gain",      Float,   Linear,      -18,  18,   0,    "dB", true,  "") \
    X (RevSize,        "fx.reverb.size",    "Reverb Size",       Float,   Linear,      0,    1,    0.65, "",   true,  "") \
    X (RevDecay,       "fx.reverb.decay",   "Reverb Decay",      Float,   Logarithmic, 0.2,  20,   2.8,  "s",  true,  "") \
    X (RevPreDelay,    "fx.reverb.preDelay","Reverb Pre-Delay",  Float,   Linear,      0,    200,  18,   "ms", true,  "") \
    X (RevDamp,        "fx.reverb.damping", "Reverb Damping",    Float,   Logarithmic, 500,  20000,5000, "Hz", true,  "") \
    X (RevLowCut,      "fx.reverb.lowCut",  "Reverb Low Cut",    Float,   Logarithmic, 20,   800,  90,   "Hz", true,  "") \
    X (RevMod,         "fx.reverb.modulation","Reverb Modulation",Float,  Linear,      0,    1,    0.3,  "",   true,  "") \
    X (RevInsert,      "fx.reverb.insert",  "Reverb Chain Input",Float,   Linear,      0,    1,    0,    "",   true,  "") \
    X (WidthAmount,    "fx.width.amount",   "Stereo Width",      Float,   Linear,      0,    2,    1.15, "x",  true,  "") \
    X (WidthMono,      "fx.width.monoBelow","Mono Below",        Float,   Logarithmic, 20,   400,  110,  "Hz", true,  "") \
    X (LimCeiling,     "fx.limiter.ceiling","Limiter Ceiling",   Float,   Linear,      -24,  0,    -0.5, "dB", true,  "") \
    X (LimRelease,     "fx.limiter.release","Limiter Release",   Float,   Logarithmic, 5,    1000, 120,  "ms", true,  "") \
    X (LimGain,        "fx.limiter.gain",   "Limiter Input Gain",Float,   Linear,      0,    24,   0,    "dB", true,  "")

// Four LFOs (shared settings, independent state in every voice).
#define TITAN_LFO_PARAMETERS(X) \
    X (Wave,      "waveform",  "Waveform",  Choice,  Linear,      0,    8,   0,    "",   false, "Sine|Triangle|Saw|Reverse Saw|Square|Sample and Hold|Random Smooth|Random Stepped|Custom") \
    X (Rate,      "rate",      "Frequency", Float,   Logarithmic, 0.01, 40,  1,    "Hz", true,  "") \
    X (Sync,      "sync",      "Sync",      Boolean, Linear,      0,    1,   0,    "",   false, "") \
    X (Division,  "division",  "Rate",      Choice,  Linear,      0,    11,  4,    "",   true,  "4/1|2/1|1/1|1/2|1/4|1/4T|1/8|1/8T|1/16|1/16T|1/32|1/4D") \
    X (Phase,     "phase",     "Phase",     Float,   Linear,      0,    1,   0,    "",   true,  "") \
    X (Depth,     "depth",     "Depth",     Float,   Linear,      0,    1,   1,    "",   true,  "") \
    X (Offset,    "offset",    "Offset",    Float,   Linear,      -1,   1,   0,    "",   true,  "") \
    X (Retrigger, "retrigger", "Retrigger", Boolean, Linear,      0,    1,   1,    "",   false, "") \
    X (FadeIn,    "fadeIn",    "Fade In",   Float,   Linear,      0,    10,  0,    "s",  false, "")

#define TITAN_MATRIX_PARAMETERS(X) \
    X (Source,      "source",      "Source",      Choice,  Linear, 0,  17,  0, "", false, "Off|ENV 1|ENV 2|ENV 3|ENV 4|LFO 1|LFO 2|LFO 3|LFO 4|Velocity|Aftertouch|Mod Wheel|MIDI CC|Random|Sequencer Position|Sequencer Accent|Morph X|Morph Y") \
    X (Destination, "destination", "Destination", Choice,  Linear, 0,  19,  0, "", false, "Off|Body Diameter|Tension|Damping|Resonance|Modal Frequency|Modal Decay|Impact Force|Strike Position|Mallet Hardness|Sub Frequency|Sub Amount|Noise Amount|Filter Cutoff|Filter Resonance|Pitch|Decay|Stereo Position|Distortion|Reverb Send") \
    X (Depth,       "depth",       "Depth",       Float,   Linear, -1, 1,   0, "", true,  "") \
    X (Polarity,    "polarity",    "Polarity",    Choice,  Linear, 0,  2,   0, "", false, "Positive|Negative|Bipolar") \
    X (SourceScale, "sourceScale", "Source Scale",Float,   Linear, 0,  2,   1, "", false, "") \
    X (DestScale,   "destScale",   "Dest Scale",  Float,   Linear, 0,  2,   1, "", false, "") \
    X (Controller,  "cc",          "CC Number",   Integer, Linear, 0,  127, 2, "", false, "") \
    X (Pad,         "pad",         "Pad (0 = all)",Integer,Linear, 0,  16,  0, "", false, "")

// Synthesis characteristics each morph identity can push (offset in normalised range).
// X (pad parameter, id, organic, orchestral, hybrid, destruction)
#define TITAN_MORPH_TARGETS(X) \
    X (BodyDiameter,    "diameter",    0.02,  0.12,  0.05,  0.10) \
    X (BodyTension,     "tension",     0.05, -0.08,  0.00, -0.15) \
    X (BodyDamping,     "damping",     0.10, -0.12, -0.05,  0.05) \
    X (BodyResonance,   "resonance",  -0.05,  0.20,  0.10,  0.15) \
    X (BodyMaterial,    "material",   -0.15, -0.05,  0.35,  0.60) \
    X (BodyModalAmp,    "modalAmp",    0.05, -0.12,  0.15,  0.30) \
    X (BodyInharm,      "inharmonicity",0.00, 0.00,  0.20,  0.55) \
    X (BodyCoupling,    "coupling",    0.20,  0.15,  0.00, -0.10) \
    X (ImpactHardness,  "hardness",   -0.10, -0.25,  0.15,  0.35) \
    X (ImpactBright,    "brightness", -0.10, -0.20,  0.15,  0.35) \
    X (ImpactTransient, "transient",  -0.05, -0.15,  0.20,  0.35) \
    X (SubLevel,        "sub",        -0.15,  0.05,  0.30,  0.25) \
    X (NoiseLevel,      "noise",       0.02, -0.05,  0.15,  0.35) \
    X (VoiceDrive,      "distortion",  0.00,  0.00,  0.20,  0.75) \
    X (VoiceCutoff,     "cutoff",     -0.05, -0.15,  0.00,  0.00) \
    X (SendMaster,      "reverb",     -0.10,  0.30,  0.10,  0.05)

namespace titan
{
#define TITAN_ENUM(e, ...) e,

namespace env   { enum : int { TITAN_ENVELOPE_PARAMETERS (TITAN_ENUM) Count }; }
namespace lfo   { enum : int { TITAN_LFO_PARAMETERS (TITAN_ENUM) Count, NumLfos = 4, CustomPoints = 16 }; }
namespace matrix{ enum : int { TITAN_MATRIX_PARAMETERS (TITAN_ENUM) Count, NumSlots = 16 }; }
namespace pad
{
    enum : int { TITAN_PAD_PARAMETERS (TITAN_ENUM) ScalarCount,
                 EnvelopeBase = ScalarCount, NumEnvelopes = 4,
                 Count = EnvelopeBase + NumEnvelopes * env::Count };
    constexpr int envelope (int e, int field) { return EnvelopeBase + e * env::Count + field; }
}
namespace morph
{
#define TITAN_MORPH_ENUM(p, ...) p##Target,
    enum : int { TITAN_MORPH_TARGETS (TITAN_MORPH_ENUM) NumTargets, NumIdentities = 4 };
#undef TITAN_MORPH_ENUM
}
namespace fx
{
    enum : int { TransientDesigner, Saturation, TubeDrive, MultibandDistortion, BitCrusher,
                 MultibandCompressor, ParametricEq, Reverb, StereoWidth, Limiter, Count };
}
namespace glob
{
    enum : int { TITAN_GLOBAL_PARAMETERS (TITAN_ENUM) ScalarCount,
                 LfoBase      = ScalarCount,
                 LfoShapeBase = LfoBase + int (lfo::NumLfos) * int (lfo::Count),
                 MatrixBase   = LfoShapeBase + int (lfo::NumLfos) * int (lfo::CustomPoints),
                 MorphBase    = MatrixBase + int (matrix::NumSlots) * int (matrix::Count),
                 FxOnBase     = MorphBase + int (morph::NumIdentities) * int (morph::NumTargets),
                 FxMixBase    = FxOnBase + int (fx::Count),
                 FxPathBase   = FxMixBase + int (fx::Count),
                 FxOrderBase  = FxPathBase + int (fx::Count),
                 Count        = FxOrderBase + int (fx::Count) };
    constexpr int lfoParam (int l, int field)       { return LfoBase + l * lfo::Count + field; }
    constexpr int lfoShape (int l, int point)       { return LfoShapeBase + l * lfo::CustomPoints + point; }
    constexpr int matrixParam (int slot, int field) { return MatrixBase + slot * matrix::Count + field; }
    constexpr int morphParam (int identity, int t)  { return MorphBase + identity * morph::NumTargets + t; }
    constexpr int fxOn (int effect)                 { return FxOnBase + effect; }
    constexpr int fxMix (int effect)                { return FxMixBase + effect; }
    constexpr int fxPath (int effect)               { return FxPathBase + effect; }  // 0 serial, 1 parallel
    constexpr int fxOrder (int position)            { return FxOrderBase + position; }
}
#undef TITAN_ENUM
} // namespace titan
