# Core API

Include `titan/Engine.h`, link `titan::core`. Everything is in namespace `titan`.

| Type | Header | Purpose |
|---|---|---|
| `TitanEngine` | Engine.h | the instrument |
| `TitanConfig` | Types.h | sample rate, voice limit, random seed, load guard |
| `TitanAudioBuffer`, `TitanAudioBufferDouble` | Types.h | non-owning view of planar output channels |
| `TitanMidiEvent`, `TitanParameterEvent` | Types.h | events with a sample offset, sorted by offset |
| `TitanTransportState` | Types.h | host position, tempo, loop, time signature |
| `TitanParameter`, `ParameterRegistry` | Parameters.h | definitions, ranges, text conversion |
| `TitanParameterState` | Parameters.h | thread-safe values |
| `TitanSequencerState`, `Pattern`, `Lane`, `Step` | Sequence.h | sequencer content and generators |
| `TitanPreset`, `PresetLibrary` | Preset.h | complete state, JSON, files |
| `TitanTelemetry` | Engine.h | meters and position for a GUI |

## Life cycle

```
TitanEngine -> prepare(config) -> process() ... -> prepare(other config) or shutdown()
```

`prepare()` allocates and must not run at the same time as `process()`. The block size may change freely; it is not part of
the configuration. Before `prepare()` and after `shutdown()` the engine outputs silence.

## Who may call what

| Thread | Functions |
|---|---|
| audio | `process`, `reset` |
| any | `parameters().set/get`, `telemetry`, `mapController`, `learnController` |
| not audio | everything else |

## Parameters

```cpp
const auto& registry = titan::ParameterRegistry::get();
int index = titan::padParameter (2, titan::pad::BodyTension);  // or registry.find ("pad03.body.tension")
engine.parameters().set (index, 0.6);                          // in the unit of the parameter
engine.parameters().setNormalised (index, 0.6);                // 0..1, for hosts and knobs
registry[index].toText (0.6);
```

Store IDs, never indices. New parameters are added in `ParameterList.h`; enum, registry, presets and automation follow.
There are 2343 parameters: 407 global ones and 121 for each of the 16 pads. 1671 are flagged for host automation.

## Sequencer

```cpp
titan::Pattern p;
titan::generateCinematic (p, titan::CinematicAlgorithm::TrailerBuild, { .intensity = 0.9, .seed = 7 });
p.lanes[0].steps[4].setLock (titan::StepLock::Pitch, -5.0);
engine.setPattern (0, p);
engine.play();             // internal transport; with a host transport the host decides
```

## Preset files

UTF-8 JSON, extension `.titan.json`:

```json
{ "format": "titan-drums-preset", "version": 1, "name": "...", "category": "...",
  "parameters": { "fx.reverb.size": 0.6 }, "midiControllers": { "74": "morph.x" }, "sequencer": { } }
```

Missing parameters take their defaults, unknown ones are ignored, all values are clamped. Older versions are migrated step by
step (`Preset.cpp`, section "migration"), newer ones are refused with a message.

## A new adapter (CLAP, AAX, own application)

1. Convert incoming events to `TitanMidiEvent` and `TitanParameterEvent`.
2. Fill `TitanTransportState`; leave the `has...` flags false for anything the host does not tell.
3. Call `process()`, report `latencySamples()`, store `capturePreset().toJson()` as the state.

`adapters/juce/PluginProcessor.cpp` does exactly this in under 200 lines.
