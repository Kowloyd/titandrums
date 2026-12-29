#include "Test.h"

#include "Utilities/Math.h"
#include "Utilities/Realtime.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <new>
#include <thread>
#if defined(_WIN32)
    #include <malloc.h>
#endif

using namespace titan;

// ---------------------------------------------------------------- allocation detector
//
// Replaces the global allocator of the test program. While a thread is marked as realtime,
// every allocation and every release is counted.

namespace
{
thread_local bool isRealtimeThread = false;
std::atomic<int> violations { 0 };
struct RealtimeScope { RealtimeScope() { isRealtimeThread = true; } ~RealtimeScope() { isRealtimeThread = false; } };

void* allocate (std::size_t size, std::size_t alignment)
{
    if (isRealtimeThread) violations.fetch_add (1);
    size = (std::max<std::size_t> (size, 1) + alignment - 1) / alignment * alignment;
#if defined(_WIN32)
    void* p = _aligned_malloc (size, alignment);
#else
    void* p = alignment <= alignof (std::max_align_t) ? std::malloc (size) : std::aligned_alloc (alignment, size);
#endif
    if (p == nullptr) throw std::bad_alloc();
    return p;
}
void release (void* p) noexcept
{
    if (isRealtimeThread && p != nullptr) violations.fetch_add (1);
#if defined(_WIN32)
    _aligned_free (p);
#else
    std::free (p);
#endif
}
} // namespace

#if ! TITAN_USES_SANITIZER // sanitizers bring their own allocator
void* operator new (std::size_t n) { return allocate (n, alignof (std::max_align_t)); }
void* operator new[] (std::size_t n) { return allocate (n, alignof (std::max_align_t)); }
void* operator new (std::size_t n, std::align_val_t a) { return allocate (n, static_cast<std::size_t> (a)); }
void* operator new[] (std::size_t n, std::align_val_t a) { return allocate (n, static_cast<std::size_t> (a)); }
void operator delete (void* p) noexcept { release (p); }
void operator delete[] (void* p) noexcept { release (p); }
void operator delete (void* p, std::size_t) noexcept { release (p); }
void operator delete[] (void* p, std::size_t) noexcept { release (p); }
void operator delete (void* p, std::align_val_t) noexcept { release (p); }
void operator delete[] (void* p, std::align_val_t) noexcept { release (p); }
void operator delete (void* p, std::size_t, std::align_val_t) noexcept { release (p); }
void operator delete[] (void* p, std::size_t, std::align_val_t) noexcept { release (p); }
#endif

TEST ("realtime", "the audio callback never allocates or frees memory")
{
    {
        const RealtimeScope scope;                // proves that the detector itself works
        ::operator delete (::operator new (8));
    }
#if ! TITAN_USES_SANITIZER
    CHECK (violations.exchange (0) == 2);
#endif

    TitanEngine e;
    e.prepare ({ 48000, 16, 1, true });
    std::vector<float> l (512), r (512);
    float* channels[2] = { l.data(), r.data() };
    std::vector<TitanMidiEvent> midi;
    midi.reserve (64);
    for (int i = 0; i < fx::Count; ++i) e.parameters().set (glob::fxOn (i), 1);

    for (int block = 0; block < 3000; ++block)
    {
        midi.clear();
        if (block % 7 == 0) for (int k = 0; k < 16; ++k) midi.push_back (TitanMidiEvent::noteOn (k * 30, 36 + (block + k) % 16, 40 + k * 5));
        if (block % 50 == 0) midi.push_back (TitanMidiEvent::noteOn (500, block / 50 % 20, 100));
        if (block % 50 == 25) midi.push_back (TitanMidiEvent::noteOff (500, 17));
        if (block % 3 == 0) midi.push_back (TitanMidiEvent::controlChange (510, block % 128, block % 127));
        // control thread work between the blocks, including everything that hands over memory
        if (block % 200 == 100) e.loadPreset (makeFactoryPreset (block / 200));
        if (block % 90 == 0) e.setPattern (block % 16, Pattern {});
        if (block % 60 == 0) { e.play(); e.triggerFill(); }
        if (block % 400 == 0) { e.parameters().set (glob::SeqRecord, 1); e.learnController (glob::MorphX); }
        const RealtimeScope scope;
        e.process (TitanAudioBuffer { channels, 2, 512 }, midi);
        if (block % 1000 == 999) e.reset();
    }
    CHECK (violations.load() == 0);
    CHECK (e.telemetry().recoveredFaults == 0);
}

TEST ("realtime", "control threads and the audio thread run concurrently")
{
    // Run with -DTITAN_SANITIZER=thread to turn this into a data race detector.
    TitanEngine e;
    e.prepare ({ 48000, 16, 1, false });
    std::atomic<bool> running { true };
    std::atomic<int> blocks { 0 }, bad { 0 };

    std::thread audio ([&]
    {
        std::vector<float> l (128), r (128);
        float* channels[2] = { l.data(), r.data() };
        const TitanMidiEvent midi[] = { TitanMidiEvent::noteOn (3, 36, 100), TitanMidiEvent::noteOn (60, 42, 100), TitanMidiEvent::controlChange (70, 1, 64) };
        while (running)
        {
            e.process (TitanAudioBuffer { channels, 2, 128 }, blocks % 20 == 0 ? std::span<const TitanMidiEvent> (midi) : std::span<const TitanMidiEvent>());
            for (const float x : l) if (! std::isfinite (x) || std::abs (x) > 1.0f) ++bad;
            ++blocks;
        }
    });
    std::thread editor ([&]
    {
        Random random (5);
        for (int i = 0; i < 4000; ++i)
        {
            e.parameters().setNormalised (static_cast<int> (random.uniform() * kNumParameters), random.uniform());
            Step s;
            s.enabled = true;
            e.setStep (i % 16, i % 16, i % 64, s);
            if (i % 40 == 0) e.selectPattern (i / 40 % 16);
            if (i % 97 == 0) e.triggerPad (i % 16, 0.8f);
            if (i % 50 == 0) std::this_thread::sleep_for (std::chrono::milliseconds (1));
        }
    });
    std::thread presets ([&]
    {
        for (int i = 0; i < 25; ++i)
        {
            e.loadPreset (makeFactoryPreset (i));
            e.play();
            const auto copy = e.capturePreset();
            CHECK (copy.parameters.size() == static_cast<std::size_t> (kNumParameters));
            (void) e.telemetry();
            std::this_thread::sleep_for (std::chrono::milliseconds (4));
        }
    });
    editor.join();
    presets.join();
    running = false;
    audio.join();
    CHECK (blocks > 10);
    CHECK (bad == 0);
    CHECK (e.telemetry().recoveredFaults == 0);
}

TEST ("realtime", "edits are not lost when audio is stopped for a long time")
{
    TitanEngine e;
    e.prepare ({ 48000, 16, 1, false });
    Step s;
    s.enabled = true;
    for (int i = 0; i < 5000; ++i)
        e.setStep (0, 0, i % 64, s);
    CHECK (e.telemetry().droppedCommands > 0);                    // the queue overflowed ...
    std::vector<float> l (512), r (512);
    float* channels[2] = { l.data(), r.data() };
    e.process (TitanAudioBuffer { channels, 2, 512 }, {});
    e.setStep (0, 1, 0, s);                                       // ... and the next edit repairs everything
    e.play();
    for (int i = 0; i < 40; ++i) e.process (TitanAudioBuffer { channels, 2, 512 }, {});
    CHECK (e.telemetry().activeVoices >= 2);
}

TEST ("realtime", "random extreme settings: no NaN, no infinity, never above full scale")
{
    Random random (77);
    for (int round = 0; round < 60; ++round)
    {
        test::Player p (round % 2 ? 44100.0 : 96000.0, 333);
        const auto& registry = ParameterRegistry::get();
        for (int i = 0; i < kNumParameters; ++i)
        {
            const double u = random.uniform();
            p.engine.parameters().set (i, u < 0.15 ? registry[i].minimum : u > 0.85 ? registry[i].maximum : registry[i].fromNormalised (random.uniform()));
        }
        p.engine.parameters().set (glob::MidiChannel, 0);
        p.engine.play();
        for (int k = 0; k < 40; ++k) p.engine.triggerPad (k % 16, 1.0f);
        p.run (0.7);
        for (int i = 0; i < 200; ++i) p.engine.parameters().setNormalised (static_cast<int> (random.uniform() * kNumParameters), random.uniform());
        p.run (0.3);
        CHECK (p.peak() <= 1.0);
        CHECK (p.engine.telemetry().recoveredFaults == 0);
    }
}

TEST ("realtime", "denormals: decaying tails cost no extra CPU")
{
    test::Player p (48000.0, 512);
    p.engine.parameters().set (glob::RevDecay, 0.2);
    const auto time = [&p] (double seconds)
    {
        const auto start = std::chrono::steady_clock::now();
        p.run (seconds);
        return std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
    };
    p.note (0, 127, 0);
    p.run (12.0);
    const double silent = time (5.0);                             // the filters are now deep in the denormal range
    test::Player fresh (48000.0, 512);
    const auto start = std::chrono::steady_clock::now();
    fresh.run (5.0);                                              // same work on exact zeros
    const double zeros = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
    CHECK (silent < 2.5 * zeros + 0.02);

#if TITAN_X86 || defined(__aarch64__)
    volatile double tiny = 1e-310;
    { const ScopedDenormalGuard guard; volatile double y = tiny * 0.5; CHECK (y == 0.0); }
    volatile double z = tiny * 0.5;
    CHECK (z != 0.0);                                             // the host's floating point mode is restored
#endif
}

TEST ("realtime", "no clicks: voice stealing, preset change, parameter jumps and mode changes stay continuous")
{
    const auto largestJump = [] (const std::function<void (test::Player&)>& action)
    {
        test::Player p;
        for (int e = 0; e < fx::Count; ++e) p.engine.parameters().set (glob::fxOn (e), 0);
        // one long pure low sound: anything faster than its slope is a click
        const auto set = [&p] (int parameter, double v) { p.engine.parameters().set (padParameter (9, parameter), v); };
        set (pad::BodyLevel, 0); set (pad::ImpactLevel, 0); set (pad::NoiseLevel, 0);
        set (pad::SubWave, 0); set (pad::SubDive, 0); set (pad::SubPunch, 0); set (pad::SubDecay, 12); set (pad::SubDrop, 0); set (pad::SubFrequency, 40);
        set (pad::SubHarmonics, 0);
        p.note (9, 127, 0);
        p.run (0.5);
        action (p);
        p.run (0.5);
        double jump = 0.0;
        for (std::size_t i = 21000; i < p.left.size(); ++i)       // second difference: insensitive to the sine itself
            jump = std::max (jump, std::abs (p.left[i] - 2 * p.left[i - 1] + p.left[i - 2]));
        return jump;
    };
    const double calm = largestJump ([] (test::Player&) {});
    CHECK (calm < 0.0005);
    CHECK (largestJump ([] (test::Player& p) { p.engine.loadPreset (makeFactoryPreset (3)); }) < 0.004);
    CHECK (largestJump ([] (test::Player& p) { p.engine.allSoundOff(); }) < 0.004);
    CHECK (largestJump ([] (test::Player& p) { p.engine.parameters().set (glob::MasterGain, -30); }) < 0.002);
    CHECK (largestJump ([] (test::Player& p) { p.engine.parameters().set (padParameter (9, pad::VoicePan), 1.0); }) < 0.004);
    CHECK (largestJump ([] (test::Player& p) { p.engine.parameters().set (padParameter (9, pad::VoicePitch), 7.0); }) < 0.002);
    CHECK (largestJump ([] (test::Player& p)
    {
        for (int k = 0; k < kNumPads; ++k)                        // silent hits that steal the sounding voice
            if (k != 9) p.engine.parameters().set (padParameter (k, pad::VoiceLevel), 0);
        p.engine.parameters().set (glob::Polyphony, 1);
        p.note (0, 127, p.position + 500);
    }) < 0.004);
}
