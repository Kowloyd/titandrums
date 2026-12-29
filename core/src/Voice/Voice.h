// One polyphonic voice: four engines, four envelopes, four LFOs, mixer, distortion, filter and pan.
#pragma once

#include "Effects/Filters.h"
#include "Modulation/Lfo.h"
#include "Modulation/Modulation.h"
#include "Synthesis/BodyEngine.h"
#include "Synthesis/Envelope.h"
#include "Synthesis/ImpactEngine.h"
#include "Synthesis/NoiseEngine.h"
#include "Synthesis/SubEngine.h"

namespace titan
{
struct VoiceTrigger
{
    int    pad = 0;
    double velocity = 0.8;                  // 0..1
    bool   hasLocks = false;                // locks is valid (sequencer hit)
    Step   locks {};
    double pitchOffset = 0.0;               // semitones, from scenes
    double sequencerPosition = 0.0;         // 0..1 inside the lane
    double accent = 0.0;
    double gateSeconds = 0.0;               // 0 = ring out
};

/** Accumulation targets for one render segment (at most kControlInterval samples). */
struct VoiceBus
{
    double left[kControlInterval], right[kControlInterval];               // into the effect chain
    double directLeft[kControlInterval], directRight[kControlInterval];   // skips the effects
    double sendLeft[kControlInterval], sendRight[kControlInterval];       // reverb send
    void clear() { *this = VoiceBus {}; }
};

class Voice
{
public:
    void prepare (double sampleRate);
    void start (const VoiceTrigger&, PerformanceState&, std::uint64_t hitSeed);
    void render (PerformanceState&, VoiceBus&, int offset, int numSamples);

    void release();                         // choke, gate end, note off: uses the amp release time
    void fadeOut();                         // stolen: 4 ms, click free
    void kill()              { active = false; }

    bool   isActive() const  { return active; }
    bool   isFading() const  { return fadeStep > 0.0; }
    bool   isReleasing() const { return envelopes[0].isReleasing() || isFading(); }
    int    padIndex() const  { return trigger.pad; }
    int    chokeGroup() const { return static_cast<int> (effective[pad::VoiceChoke]); }
    int    priority() const  { return static_cast<int> (effective[pad::VoicePriority]); }
    double loudness() const  { return level; }
    std::uint64_t startOrder = 0;

private:
    void controlTick (PerformanceState&);
    void beginImpact();

    struct Ramp
    {
        double value = 0, step = 0;
        void target (double t, bool jump) { if (jump) { value = t; step = 0; } else step = (t - value) / kControlInterval; }
        double next() { const double v = value; value += step; return v; }
    };

    VoiceTrigger trigger;
    std::array<double, pad::Count> effective {};
    VoiceModulation modulation;
    VoiceSources sources;
    // One generator per consumer: the engines render whole chunks, so a shared generator would make
    // the sound depend on how the host splits its buffers.
    Random random, impactRandom, noiseRandom, swellRandom;

    BodyEngine body;
    ImpactEngine impact;
    SubEngine sub;
    NoiseEngine noise;
    Envelope envelopes[4];
    LfoVoice lfos[lfo::NumLfos];

    Ramp bodyGain, impactGain, subGain, noiseGain, amp, panLeft, panRight, drive, driveScale, direct;
    Ramp sendGain[4];
    SvfCoefficients filterCoefficients;
    Svf filters[4];
    SvfCoefficients driveCrossover;
    Svf driveSplit[4];

    double fs = 48000.0;
    double hitForce = 0.0, hitGain = 0.0, hitPitch = 0.0;
    double age = 0.0;                       // seconds since the trigger
    double reverseLength = 0.0;             // > 0 while the swell is running
    double bodySwellState = 0.0;
    double fade = 1.0, fadeStep = 0.0;
    double level = 0.0, quietTime = 0.0;
    double chunkPeak = 0.0;
    int    countdown = 0;                   // samples until the next control tick
    bool   active = false, first = true, reversing = false, held = false;
};
} // namespace titan
