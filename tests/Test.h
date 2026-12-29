// A tiny test harness, so that the core and its tests need nothing but a C++20 compiler.
#pragma once

#include "titan/Engine.h"

#include <cmath>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace test
{
struct Case { std::string group, name; std::function<void()> run; };
std::vector<Case>& registry();
void fail (const char* file, int line, const std::string& message);

struct Registrar { Registrar (const char* g, const char* n, std::function<void()> f) { registry().push_back ({ g, n, std::move (f) }); } };

#define TEST_JOIN2(a, b) a##b
#define TEST_JOIN(a, b) TEST_JOIN2 (a, b)
#define TEST(group, name) \
    static void TEST_JOIN (testFunction, __LINE__)(); \
    static const test::Registrar TEST_JOIN (testRegistrar, __LINE__) (group, name, TEST_JOIN (testFunction, __LINE__)); \
    static void TEST_JOIN (testFunction, __LINE__)()

#define CHECK(condition) do { if (! (condition)) test::fail (__FILE__, __LINE__, #condition); } while (false)
#define CHECK_NEAR(actual, expected, tolerance) do { const double a_ = (actual), e_ = (expected); \
    if (! (std::abs (a_ - e_) <= (tolerance))) test::fail (__FILE__, __LINE__, std::string (#actual) + " = " + std::to_string (a_) + ", expected " + std::to_string (e_)); } while (false)

// ---------------------------------------------------------------- shared helpers

/** Drives an engine with a chosen block size and collects the output. */
class Player
{
public:
    explicit Player (double sampleRate = 48000.0, int blockSize = 256) : fs (sampleRate), block (blockSize) { engine.prepare ({ sampleRate, 16, 1, false }); }

    void add (titan::TitanMidiEvent e, long long time) { e.sampleOffset = 0; events.push_back ({ time, e }); }
    void note (int pad, int velocity, long long time) { add (titan::TitanMidiEvent::noteOn (0, 36 + pad, velocity), time); }

    void run (double seconds) { runSamples (static_cast<long long> (seconds * fs)); }
    void runSamples (long long count)
    {
        std::vector<double> l (static_cast<std::size_t> (block)), r (l.size());
        double* channels[2] = { l.data(), r.data() };
        while (count > 0)
        {
            const int n = static_cast<int> (std::min<long long> (block, count));
            std::vector<titan::TitanMidiEvent> midi;
            for (const auto& [time, e] : events)
                if (time >= position && time < position + n)
                {
                    midi.push_back (e);
                    midi.back().sampleOffset = static_cast<int> (time - position);
                }
            if (transportHook) transportHook (transport, position);
            engine.process (titan::TitanAudioBufferDouble { channels, 2, n }, midi, transport);
            left.insert (left.end(), l.begin(), l.begin() + n);
            right.insert (right.end(), r.begin(), r.begin() + n);
            position += n;
            count -= n;
        }
    }

    double peak (double from = 0.0, double to = 1e9) const
    {
        double p = 0.0;
        for (auto i = static_cast<std::size_t> (from * fs); i < std::min (left.size(), static_cast<std::size_t> (std::min (to, 1e6) * fs)); ++i)
            p = std::max ({ p, std::abs (left[i]), std::abs (right[i]) });
        return p;
    }

    titan::TitanEngine engine;
    titan::TitanTransportState transport;
    std::function<void (titan::TitanTransportState&, long long)> transportHook;
    std::vector<double> left, right;
    double fs;
    int block;
    long long position = 0;

private:
    std::vector<std::pair<long long, titan::TitanMidiEvent>> events;
};

/** Amplitude of one frequency (Goertzel), 1.0 for a full-scale sine. */
double toneLevel (const std::vector<double>& x, double frequency, double fs, std::size_t from = 0, std::size_t count = 0);
double rms (const std::vector<double>& x, std::size_t from = 0, std::size_t count = 0);
/** Energy-weighted mean frequency estimated from sample differences. */
double brightness (const std::vector<double>& x, double fs);
} // namespace test
