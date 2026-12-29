// Offline renderer: shows the complete use of the core without any framework.
//
//   titan_render list                                  factory presets
//   titan_render export <directory>                    writes all factory presets as JSON
//   titan_render pads <preset> <out.wav>               all 16 drums, one after the other
//   titan_render play <preset> <seconds> <out.wav>     the sequencer (add "song" for the arrangement)
// <preset> is a factory number (1..40) or a preset file.
#include "titan/Engine.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int blockSize = 256;

void writeWav (const std::string& path, const std::vector<float>& interleaved)
{
    std::ofstream file (path, std::ios::binary);
    const auto put = [&file] (std::uint32_t value, int bytes) { for (int i = 0; i < bytes; ++i) file.put (static_cast<char> (value >> (8 * i))); };
    const auto dataSize = static_cast<std::uint32_t> (interleaved.size() * 3);
    file << "RIFF"; put (36 + dataSize, 4); file << "WAVEfmt ";
    put (16, 4); put (1, 2); put (2, 2);
    put (static_cast<std::uint32_t> (sampleRate), 4); put (static_cast<std::uint32_t> (sampleRate) * 6, 4); put (6, 2); put (24, 2);
    file << "data"; put (dataSize, 4);
    for (const float x : interleaved)
        put (static_cast<std::uint32_t> (static_cast<std::int32_t> (x * 8388607.0f)), 3);
    if (! file)
    {
        std::cerr << "Cannot write " << path << "\n";
        std::exit (1);
    }
}

titan::TitanPreset openPreset (const std::string& argument)
{
    if (const int number = std::atoi (argument.c_str()); number > 0)
        return titan::makeFactoryPreset (number - 1);
    std::ifstream file (argument, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    titan::TitanPreset preset;
    std::string error;
    if (! titan::TitanPreset::fromJson (text.str(), preset, &error))
    {
        std::cerr << argument << ": " << error << "\n";
        std::exit (1);
    }
    return preset;
}

/** Renders `seconds` of audio; notes are given as (time, pad). */
std::vector<float> render (titan::TitanEngine& engine, double seconds, const std::vector<std::pair<double, int>>& notes)
{
    std::vector<float> left (blockSize), right (blockSize), result;
    float* channels[2] = { left.data(), right.data() };
    std::size_t next = 0;
    const auto total = static_cast<long long> (seconds * sampleRate);
    for (long long start = 0; start < total; start += blockSize)
    {
        std::vector<titan::TitanMidiEvent> midi;
        for (; next < notes.size() && notes[next].first * sampleRate < static_cast<double> (start + blockSize); ++next)
            midi.push_back (titan::TitanMidiEvent::noteOn (static_cast<int> (notes[next].first * sampleRate - static_cast<double> (start)), 36 + notes[next].second, 118));
        engine.process (titan::TitanAudioBuffer { channels, 2, blockSize }, midi);
        for (std::size_t i = 0; i < blockSize; ++i)
        {
            result.push_back (left[i]);
            result.push_back (right[i]);
        }
    }
    return result;
}
} // namespace

int main (int argc, char** argv)
{
    const std::string command = argc > 1 ? argv[1] : "";
    if (command == "list")
    {
        for (int i = 0; i < titan::numFactoryPresets(); ++i)
        {
            const auto p = titan::makeFactoryPreset (i);
            std::printf ("%2d  %-20s %-18s %s\n", i + 1, p.name.c_str(), p.category.c_str(), p.description.c_str());
        }
        return 0;
    }
    if (command == "export" && argc == 3)
    {
        titan::PresetLibrary library (argv[2]);
        for (int i = 0; i < titan::numFactoryPresets(); ++i)
        {
            std::string error;
            if (! library.save (titan::makeFactoryPreset (i), &error)) { std::cerr << error << "\n"; return 1; }
        }
        return 0;
    }

    const bool pads = command == "pads" && argc == 4, play = command == "play" && (argc == 5 || argc == 6);
    if (! pads && ! play)
    {
        std::cerr << "usage: titan_render list | export <dir> | pads <preset> <out.wav> | play <preset> <seconds> <out.wav> [song]\n";
        return 2;
    }

    titan::TitanEngine engine;
    engine.prepare ({ sampleRate, 16, 1, false });
    engine.loadPreset (openPreset (argv[2]));
    std::vector<float> audio;
    if (pads)
    {
        std::vector<std::pair<double, int>> notes;
        for (int i = 0; i < titan::kNumPads; ++i)
            notes.emplace_back (0.1 + 2.5 * i, i);
        audio = render (engine, 2.5 * titan::kNumPads + 2.0, notes);
    }
    else
    {
        if (argc == 6)
            engine.parameters().set (titan::glob::SeqMode, 2);
        engine.play();
        audio = render (engine, std::atof (argv[3]), {});
    }
    writeWav (argv[argc == 6 ? 4 : argc - 1], audio);
    std::printf ("recovered faults: %u\n", engine.telemetry().recoveredFaults);
    return 0;
}
