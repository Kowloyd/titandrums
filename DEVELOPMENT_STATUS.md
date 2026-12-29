# Development status

Version 0.1.0, 29 December 2026

## Phases

| Phase | State | Notes |
|---|---|---|
| 1 Architecture | done | `docs/ARCHITECTURE.md`, `docs/API.md`, CMake project |
| 2 Audio core | done | buffers, sample rates, parameters, MIDI, voices |
| 3 Synthesis | done | body, impact, sub, noise, four envelopes |
| 4 Advanced synthesis | done | morph, matrix, LFOs, multi-strike, reverse, freeze, infinite decay |
| 5 Sequencer | done | 16 × 64, locks, generators, rolls, fills, chain, song, scenes |
| 6 Effects | done | ten effects, free order, parallel path, sends |
| 7 Presets | done | JSON, migration, library, 40 factory presets |
| 8 GUI | **in progress** | MAIN, BODY, IMPACT, SUB, NOISE, SEQUENCER and PRESETS work. MOTION, MATRIX, ARRANGER and FX are missing |
| 9 Integration | mostly done | Windows: VST3 and Standalone built and checked. Linux: VST3 built and checked. macOS and AU never built |
| 10 Testing | partly done | core tests complete; no test in a real DAW, no listening test |
| 11 Release | not started | needs signed builds and an installer |

## What was actually run

On Linux x64:

* GCC 13, clean Release build without warnings: 79 of 79 tests pass. Clang 18 compiles the core without warnings.
* Address and undefined behaviour sanitizer (GCC): all 79 tests, no report.
* Thread sanitizer (GCC): the 6 realtime tests, including concurrent editing, preset loading and audio. No report.
* Allocation detector: 3000 blocks with notes, patterns, rolls, preset changes: no allocation or release in `process()`.
* VST3 built with JUCE 8.0.12, loaded by `titan_plugin_host_test`: scan, instantiation, sound, host sync, latency and
  session recall pass.
* `titan_editor_test` operates the real editor with synthetic mouse events (steps, locks, lanes, all generators,
  undo, engine controls, saving, renaming, searching and deleting presets, session recall): passes.
  Opening popup menus and typing on a keyboard are not covered, because the test opens no window.

On Windows x64 (GitHub runner, Visual Studio 2026, MSVC 19.52):

* All 79 core tests pass. VST3 and Standalone build.
* `titan_plugin_host_test` loads the finished VST3 and `titan_editor_test` operates the editor: both pass.
* The Standalone was built but not started. MSVC 19.52 crashes on one loop of `BodyEngine.cpp`; the code avoids it.

## CPU

One core of a shared cloud machine, 128-sample blocks, Release build without `-march=native`. Average load; short peaks were
up to twice as high and vary with other users of the machine. Measure again on the target computer with `titan_benchmark`.

| Case | 48 kHz | 96 kHz |
|---|---|---|
| idle, default effects | 1 % | 2 % |
| 1 voice | 1 % | 2 % |
| 8 voices | 6–7 % | 12 % |
| 16 voices | 12–14 % | 23–33 % |
| 16 voices, 32 modes, all engines, constant modulation | 30–38 % | 56–74 % |
| the same with all ten effects | 33–36 % | 63–67 % |

The heaviest case at 96 kHz and above leaves little headroom. The load guard then lowers mode count and polyphony.

## Known limits

* Parameters without a control in the editor are reachable through host automation, presets or the API. The arranger, matrix,
  envelopes, LFOs and effects have no graphical editor yet. The four free locks per step have none either.
* User presets are stored in the documents folder under `TITAN DRUMS/Presets`.
* Presets were balanced with measurements (level, spectrum, decay), not by ear. Expect to adjust them.
* DC tolerance in the preset test is -54 dBFS over a few seconds of audio.
* Apple Clang has not compiled this code yet, and the workflow for macOS and Linux has not run.
* Not tested in Logic Pro, REAPER, Cubase, Studio One, Ableton Live or Bitwig Studio.

## Next steps

1. Run the workflow "other platforms" on GitHub, fix what the macOS compiler reports.
2. Load the plugin in the DAWs above; validate the AU with `auval`.
3. Listen through all presets and correct them.
4. Phase 8: the remaining four pages. All functions they need exist in the core API.
