# TITAN DRUMS

Fully synthesised cinematic percussion instrument with a 16 × 64 sequencer.
The sound engine is a standalone C++20 library without any dependency. JUCE is only an adapter around it.

![Sequencer page](docs/images/sequencer.png)

```
core/            the instrument: synthesis, voices, modulation, sequencer, effects, presets (no JUCE, no OS code)
adapters/juce/   VST3 / AU / Standalone wrapper and the plugin window
gui/             pages, controls and theme (JUCE graphics, independent of the plugin wrapper)
tests/           79 automated tests for the core
examples/        offline WAV renderer, CPU benchmark
assets/presets/  the 40 factory presets as JSON
docs/            architecture, API and MIDI reference
```

What is finished and what is not: [DEVELOPMENT_STATUS.md](DEVELOPMENT_STATUS.md).

## Build the core

Needs CMake 3.22 and a C++20 compiler. Nothing is downloaded.

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
```

Try it:

```sh
build/release/examples/titan_render list
build/release/examples/titan_render play 9 20 colossus.wav
build/release/examples/titan_benchmark
```

## Build the plugin

```sh
cmake --preset plugin
cmake --build --preset plugin
```

JUCE 8.0.12 is downloaded, or taken from `-DTITAN_JUCE_PATH=/path/to/JUCE`. Results are in
`build/plugin/adapters/juce/TitanDrums_artefacts/Release`. Copy them to:

| System  | VST3 | AU |
|---------|------|----|
| macOS   | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/Components` |
| Windows | `C:\Program Files\Common Files\VST3` | – |
| Linux   | `~/.vst3` | – |

* macOS universal binary: add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`.
* Linux packages: `libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libgl1-mesa-dev`.
* No compiler at hand: every push to `main` builds the Windows version on GitHub (Actions > windows). The finished run offers
  `TITAN-DRUMS-Windows-x64` as a download. macOS and Linux are built by "other platforms", started by hand. The binaries are
  not code-signed.

## Use the core in another program

```cmake
add_subdirectory(TITAN-DRUMS/core)
target_link_libraries(my_app PRIVATE titan::core)
```

```cpp
#include "titan/Engine.h"

titan::TitanEngine engine;
engine.prepare ({ .sampleRate = 48000.0 });
engine.loadPreset (titan::makeFactoryPreset (0));

// audio callback
const titan::TitanMidiEvent midi[] = { titan::TitanMidiEvent::noteOn (0, 36, 110) };
engine.process (titan::TitanAudioBuffer { channels, 2, numFrames }, midi, transport);
```

More in [docs/API.md](docs/API.md).

## Licences

See [LICENSE](LICENSE). A distributed plugin also has to follow the terms of JUCE (AGPLv3 or a commercial JUCE licence).
