# Architecture

## 1. Layers

```
  GUI pages (gui/)          read parameters() and telemetry(), send commands, change values through ParameterGateway
        |
  JUCE wrapper              VST3, AU, Standalone from one target
        |
  Host adapter              PluginProcessor.cpp: MIDI, transport, state, automation -> core types
        |
  titan::core               public headers in core/include/titan, nothing else is visible
```

The dependency direction is strictly downwards. The core includes only the C++ standard library. It compiles, runs and
is tested without JUCE. All plugin formats link the same static library; no DSP code exists twice. JUCE produces the
formats from one target, so there are no separate source folders per format.

## 2. Modules inside the core

| Module | Files | Depends on |
|---|---|---|
| Parameters | `ParameterList.h`, `Parameters.*` | – |
| Sequence data, generators | `Sequence.h`, `Sequencer/Generators.cpp` | Parameters (lock targets) |
| Timing | `Timing/TransportTracker.h` | Types |
| Sequencer | `Sequencer/Sequencer.*` | Timing, sequence data |
| Synthesis | `BodyEngine`, `ImpactEngine`, `SubEngine`, `NoiseEngine`, `Envelope` | Parameters |
| Modulation | `Modulation.*`, `Lfo.h` | Parameters, sequence data (locks) |
| Voice | `Voice.*`, `VoiceManager.*` | Synthesis, Modulation, filters |
| Effects | `FxRack.*`, `Reverb.*`, `Dynamics.h`, `Oversampler.h`, `Filters.h` | Parameters |
| Presets | `Preset.cpp`, `Factory.cpp`, `PresetLibrary.cpp`, `Json.*` | Parameters, sequence data |
| Engine | `Engine.cpp` | everything above |

## 3. Signal flow

```
 MIDI / sequencer / roll / multi-strike -> pending hits (sample time) -> VoiceManager
 per voice:  IMPACT --force--> BODY --+
                |--contact sound------+--> distortion -> filter -> amp envelope -> pan --> main bus --> FX rack --+
             SUB ---------------------+                                              \-> reverb send ------^      +--> master
             NOISE -------------------+                                               \-> direct bus (latency aligned) -+
```

**Body.** 4–32 circular membrane modes (roots of Bessel functions, computed at start-up), excited by the force pulse of the
impact engine. The strike position sets how strongly each mode is driven. Two coupled heads are represented by their normal
modes: pairs with split frequencies. That is the exact solution of the coupled system and, having no feedback path, cannot
become unstable. Three cavity modes model body size and depth. Loud hits raise tension (pitch glide) and damping.

**Voice stealing.** Lowest priority, then released, then quietest voice. The victim fades for 4 ms in one of 8 spare slots.

**Morph.** Four identities (corners of the X/Y pad) are sets of offsets for 16 synthesis parameters, bilinearly
interpolated. The offsets themselves are parameters, so the identities can be edited and are stored in presets.

**Effects.** Free order, each with on, mix and path (serial or parallel). Saturation, tube and multiband distortion run at
twice the sample rate, nothing else does. A leveler in front of them lowers signals above -6 dBFS and returns half of the
difference afterwards, so the drive control sets the amount of distortion, not the number of simultaneous drums. Pad distortion, saturation and tube leave the bass (below about
120 Hz) clean. The detectors of the dynamics effects hold their peaks for 18 ms, otherwise they would follow the waveform of
the bass and distort it. The limiter's 5 ms look-ahead is the only latency and is constant.

## 4. Parameter priority

For every pad parameter, on every control tick:

1. base value (automation, MIDI CC, GUI, preset)
2. morph and velocity morph offsets
3. step lock: **replaces** the result so far for the hit that carries it
4. modulation matrix: **adds** to it, in the normalised range
5. global impact macro
6. clamp to the legal range

A step can carry nine named locks and four free locks for any pad parameter. Locks belong to the voice that was started by
the step, therefore two overlapping hits of one lane can have different locks without conflict.

## 5. Threads

| Owner | Data | Exchange |
|---|---|---|
| audio thread | voices, effects, sequencer state, transport | – |
| control threads | editable copy of the sequencer state | lock-free command queue to audio |
| any | parameter values | one atomic per parameter; presets use a sequence lock, so half a preset is never heard |
| audio -> any | meters, position | atomics |
| audio -> control | recorded steps, memory to delete | lock-free queue |

* `process()` never allocates, locks, waits or touches files. Memory that the audio thread no longer needs goes back through
  a queue and is deleted by the control thread.
* Control calls are serialised by a mutex the audio thread never sees.
* If audio is stopped and the queue overflows, the next control call sends the complete state.
* Denormals are flushed inside `process()`; the host's floating point mode is restored afterwards.
* A non-finite output would mute the block, reset the state and raise `telemetry().recoveredFaults`.
* Under sustained overload (above 85 %) the load guard reduces mode count and polyphony in three stages. It is off while
  bouncing.

## 6. Timing

Hits are computed from the musical position, not by counting steps. For each window of at most 32 samples the sequencer asks
which events lie in `[from, to)`. Neighbouring windows touch exactly, so nothing is lost or played twice.

* `TransportTracker` compares the host position with the expected one. Below 0.02 quarter notes the difference is absorbed
  (tempo ramps, rounding); above, it is a jump.
* Loop ends inside a block split the block at that sample.
* Swing, micro timing, groove and humanise move an event inside its step. Ratchets divide the rest of the step.
* Probability and randomness are hashes of lane, step count and pattern seed: a bounce sounds like the preview.
* After a jump, patterns align to song position 0. Pattern changes wait for the chosen boundary.

Control-rate work runs on a fixed 32-sample grid. The output is the same for every host buffer size, which a test verifies.

## 7. Milestones

Phases and their state are tracked in [DEVELOPMENT_STATUS.md](../DEVELOPMENT_STATUS.md).
