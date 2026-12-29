#include "Test.h"

#include "Modulation/Lfo.h"
#include "Modulation/Modulation.h"

using namespace titan;

namespace
{
struct Fixture
{
    std::vector<double> values;
    PerformanceState state;
    VoiceSources sources;
    std::vector<double> effective = std::vector<double> (pad::Count);

    Fixture()
    {
        for (const auto& p : ParameterRegistry::get().all()) values.push_back (p.defaultValue);
        values[glob::MatrixSmooth] = 0;
        state.parameters = values.data();
        sources.velocity = 0.6;                 // neutral point of the velocity morph
    }
    void route (int slot, int source, int destination, double depth, int polarity)
    {
        values[static_cast<std::size_t> (glob::matrixParam (slot, matrix::Source))] = source;
        values[static_cast<std::size_t> (glob::matrixParam (slot, matrix::Destination))] = destination;
        values[static_cast<std::size_t> (glob::matrixParam (slot, matrix::Depth))] = depth;
        values[static_cast<std::size_t> (glob::matrixParam (slot, matrix::Polarity))] = polarity;
    }
    double operator() (int parameter, const Step* locks = nullptr, int padIndex = 0)
    {
        VoiceModulation m;
        m.start (1);
        m.evaluate (state, padIndex, locks, 0.0, sources, 0.0, effective.data());
        return effective[static_cast<std::size_t> (parameter)];
    }
};
} // namespace

TEST ("dsp", "LFO waveforms, sync and fade-in")
{
    double custom[lfo::CustomPoints] {};
    custom[0] = 1.0;
    CHECK_NEAR (lfoShapeValue (0, 0.25, 1, custom), 1.0, 1e-9);
    CHECK_NEAR (lfoShapeValue (1, 0.75, 1, custom), -1.0, 1e-9);
    CHECK_NEAR (lfoShapeValue (2, 0.999, 1, custom), 1.0, 0.01);
    CHECK_NEAR (lfoShapeValue (3, 0.0, 1, custom), 1.0, 1e-9);
    CHECK_NEAR (lfoShapeValue (4, 0.6, 1, custom), -1.0, 1e-9);
    CHECK (lfoShapeValue (5, 3.1, 1, custom) == lfoShapeValue (5, 3.9, 1, custom));
    CHECK (lfoShapeValue (5, 3.1, 1, custom) != lfoShapeValue (5, 4.1, 1, custom));
    CHECK_NEAR (lfoShapeValue (6, 4.99999, 1, custom), lfoShapeValue (6, 5.0, 1, custom), 1e-3);
    CHECK_NEAR (std::remainder (lfoShapeValue (7, 2.5, 1, custom) * 3.0, 1.0), 0.0, 1e-9);
    CHECK_NEAR (lfoShapeValue (8, 0.0, 1, custom), 1.0, 1e-9);

    double p[lfo::Count] = { 0, 2.0, 1, 4, 0, 1, 0, 1, 1.0 };     // synced to quarter notes, one second fade
    CHECK_NEAR (LfoVoice::cyclesPerSecond (p, 90.0), 1.5, 1e-9);
    LfoVoice voice;
    voice.start (1, 0.0, true);
    voice.cycles = 0.25;
    CHECK_NEAR (voice.value (p, custom), 0.0, 1e-9);
    voice.age = 0.5;
    CHECK_NEAR (voice.value (p, custom), 0.5, 1e-9);
}

TEST ("dsp", "matrix: polarities, scaling, pad filter, every destination and source")
{
    Fixture f;
    f.sources.velocity = 0.8;
    f.route (0, 9, 2, 0.5, 0);
    CHECK_NEAR (f (pad::BodyTension), 0.45 + 0.4, 1e-9);
    f.route (0, 9, 2, 0.5, 1);
    CHECK_NEAR (f (pad::BodyTension), 0.45 - 0.4, 1e-9);
    f.route (0, 9, 2, 0.5, 2);
    CHECK_NEAR (f (pad::BodyTension), 0.45 + 0.3, 1e-9);
    f.values[static_cast<std::size_t> (glob::matrixParam (0, matrix::SourceScale))] = 0.5;
    f.values[static_cast<std::size_t> (glob::matrixParam (0, matrix::DestScale))] = 0.5;
    CHECK_NEAR (f (pad::BodyTension), 0.45 + 0.075, 1e-9);
    f.values[static_cast<std::size_t> (glob::matrixParam (0, matrix::Pad))] = 3;
    CHECK_NEAR (f (pad::BodyTension, nullptr, 0), 0.45, 1e-9);
    CHECK_NEAR (f (pad::BodyTension, nullptr, 2), 0.45 + 0.075, 1e-9);

    for (int d = 1; d < kNumDestinations; ++d)
    {
        Fixture g;
        const int target = padParameterForDestination (d);
        const double before = g (target);
        g.sources.lfoValue[0] = 1.0;
        g.route (5, 5, d, before > 0.5 * padRange (target).maximum ? -0.2 : 0.2, 2);
        CHECK (std::abs (g (target) - before) > 1e-4);
    }
    for (int s = 1; s <= 17; ++s)
    {
        Fixture g;
        g.sources = { { 1, 1, 1, 1 }, { 1, 1, 1, 1 }, 0.6, 1.0, 1.0, 1.0, 0, 0, 36 };
        g.state.aftertouch = g.state.modWheel = 1.0;
        g.state.controllers.fill (1.0);
        g.values[glob::MorphX] = g.values[glob::MorphY] = 1.0;
        g.route (0, s, 2, 0.3, 0);
        CHECK (g (pad::BodyTension) > 0.6);
    }
}

TEST ("dsp", "documented order: lock replaces base and morph, matrix adds to the lock")
{
    Fixture f;
    f.values[glob::MorphAmount] = 1.0;
    f.values[glob::MorphX] = 1.0;
    f.values[glob::MorphY] = 1.0;
    CHECK_NEAR (f (pad::BodyResonance), 0.5 + 0.15, 1e-9);         // morph (Destruction)
    Step step;
    step.setLock (StepLock::BodyResonance, 0.2);
    CHECK_NEAR (f (pad::BodyResonance, &step), 0.2, 1e-6);         // lock wins
    f.route (0, 9, 4, 0.5, 0);
    CHECK_NEAR (f (pad::BodyResonance, &step), 0.2 + 0.3, 1e-6);   // velocity 0.6 * 0.5 on top
    f.route (0, 9, 4, 1.0, 0);
    f.sources.velocity = 1.0;
    CHECK (f (pad::BodyResonance, &step) <= 1.0);                  // always clamped

    Step generic;
    generic.genericLocks[0] = { pad::BodyModel, 2.0f };
    CHECK (f (pad::BodyModel, &generic) == 2.0);
    Step noMorph;
    noMorph.setLock (StepLock::Morph, 0.0);
    f.values[glob::MorphAmount] = 1.0;
    CHECK_NEAR (f (pad::BodyMaterial, &noMorph), 0.1, 1e-9);
}

TEST ("dsp", "morph interpolates continuously between the four identities")
{
    Fixture f;
    f.values[glob::MorphAmount] = 1.0;
    double previous = -1.0;
    for (double x = 0.0; x <= 1.0001; x += 0.02)
    {
        f.values[glob::MorphX] = x;
        const double v = f (pad::BodyResonance);
        if (previous >= 0.0) CHECK (std::abs (v - previous) < 0.01);
        previous = v;
    }
    f.values[glob::MorphX] = 0.5;
    f.values[glob::MorphY] = 0.5;
    CHECK_NEAR (f (pad::BodyResonance), 0.5 + (-0.05 + 0.20 + 0.10 + 0.15) / 4.0, 1e-9);
}
