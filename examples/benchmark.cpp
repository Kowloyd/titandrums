// CPU benchmark. "load" is processing time divided by real time on one core.
#include "titan/Engine.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <vector>

namespace
{
constexpr int blockSize = 128;

struct Result { double average = 0, worst = 0; int voices = 0; };

Result measure (double sampleRate, const std::function<void (titan::TitanEngine&)>& setup, int voices)
{
    titan::TitanEngine engine;
    engine.prepare ({ sampleRate, 16, 1, false });
    if (voices > 0)
        engine.parameters().set (titan::glob::Polyphony, voices);
    setup (engine);

    std::vector<float> left (blockSize), right (blockSize);
    float* channels[2] = { left.data(), right.data() };
    const titan::TitanAudioBuffer buffer { channels, 2, blockSize };
    std::vector<titan::TitanMidiEvent> hits;
    for (int i = 0; i < voices; ++i)
        hits.push_back (titan::TitanMidiEvent::noteOn (0, 36 + i % 11, 110));

    const int blocks = static_cast<int> (4.0 * sampleRate / blockSize), retrigger = static_cast<int> (0.5 * sampleRate / blockSize);
    std::vector<double> times;
    Result result;
    for (int b = -retrigger; b < blocks; ++b)          // the first half second warms up the caches
    {
        const bool strike = voices > 0 && (b + retrigger) % retrigger == 0;
        const auto start = std::chrono::steady_clock::now();
        engine.process (buffer, strike ? std::span<const titan::TitanMidiEvent> (hits) : std::span<const titan::TitanMidiEvent>());
        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
        if (b >= 0)
        {
            times.push_back (elapsed.count() * sampleRate / blockSize);
            result.voices = std::max (result.voices, engine.telemetry().activeVoices);
        }
    }
    for (const double t : times) result.average += t / static_cast<double> (times.size());
    std::sort (times.begin(), times.end());
    result.worst = times[times.size() * 99 / 100];
    return result;
}
} // namespace

int main()
{
    using namespace titan;
    const auto effectsOff = [] (TitanEngine& e) { for (int i = 0; i < fx::Count; ++i) e.parameters().set (glob::fxOn (i), 0); };
    const auto effectsOn  = [] (TitanEngine& e) { for (int i = 0; i < fx::Count; ++i) e.parameters().set (glob::fxOn (i), 1); };
    const auto fullEngines = [] (TitanEngine& e)
    {
        for (int p = 0; p < kNumPads; ++p)
        {
            const auto set = [&] (int parameter, double v) { e.parameters().set (padParameter (p, parameter), v); };
            set (pad::BodyModeCount, 32); set (pad::BodyLevel, 0.8); set (pad::ImpactLevel, 0.6); set (pad::SubLevel, 0.8);
            set (pad::SubHarmonics, 0.5); set (pad::SubDistortion, 0.5); set (pad::NoiseLevel, 0.5); set (pad::NoiseType, 4);
            set (pad::VoiceDrive, 0.5); set (pad::SubWidth, 0.5); set (pad::BodyResonance, 0.9);
        }
        for (int s = 0; s < 4; ++s)                      // continuous modulation of the most expensive targets
        {
            e.parameters().set (glob::matrixParam (s, matrix::Source), 5 + s);
            e.parameters().set (glob::matrixParam (s, matrix::Destination), 1 + s);
            e.parameters().set (glob::matrixParam (s, matrix::Depth), 0.1);
            e.parameters().set (glob::matrixParam (s, matrix::Polarity), 2);
        }
    };

    std::printf ("%-46s %8s %8s %7s\n", "", "average", "p99", "voices");
    for (const double rate : { 48000.0, 96000.0 })
    {
        const auto line = [rate] (const char* name, const std::function<void (TitanEngine&)>& setup, int voices)
        {
            const auto r = measure (rate, setup, voices);
            std::printf ("%3.0f kHz  %-37s %7.2f%% %7.2f%% %7d\n", rate / 1000, name, 100 * r.average, 100 * r.worst, r.voices);
        };
        line ("idle, default effects", [] (TitanEngine&) {}, 0);
        line ("1 voice, effects off", effectsOff, 1);
        line ("8 voices, effects off", effectsOff, 8);
        line ("16 voices, effects off", effectsOff, 16);
        line ("16 voices, all engines + modulation", [&] (TitanEngine& e) { effectsOff (e); fullEngines (e); }, 16);
        line ("16 voices, all engines, all ten effects", [&] (TitanEngine& e) { effectsOn (e); fullEngines (e); }, 16);
        line ("sequencer: Pursuit Engine preset", [] (TitanEngine& e) { e.loadPreset (makeFactoryPreset (33)); e.play(); }, 0);
        line ("sequencer: World Ender preset", [] (TitanEngine& e) { e.loadPreset (makeFactoryPreset (9)); e.play(); }, 0);
    }
    return 0;
}
