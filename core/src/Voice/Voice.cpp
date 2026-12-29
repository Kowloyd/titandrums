#include "Voice/Voice.h"

namespace titan
{
namespace
{
double driveGain (double amount) { return 1.0 + 24.0 * amount * amount; }

/** Output scale that keeps a hit of typical level (0.5) equally loud for every drive amount, so that
    distortion changes the colour and does not push the effects and the limiter. */
double driveMakeup (double amount) { return 0.5 / std::tanh (0.5 * driveGain (amount)); }

inline double saturate (double x, double amount, double makeup)
{
    return lerp (x, std::tanh (driveGain (amount) * x) * makeup, std::min (1.0, 4.0 * amount));
}

/** Distorts only what lies above the bass. A clipped fundamental sounds like a broken speaker, clipped
    overtones sound like an aggressive drum. low - high of a critically damped filter is an all-pass. */
inline double saturateAboveBass (Svf& split, const SvfCoefficients& crossover, double x, double amount, double makeup)
{
    const auto band = split.process (crossover, x);
    return lerp (x, band.low - saturate (band.high, amount, makeup), std::min (1.0, 8.0 * amount));
}
} // namespace

void Voice::prepare (double sampleRate)
{
    fs = sampleRate;
    body.prepare (fs);
    impact.prepare (fs);
    sub.prepare (fs);
    noise.prepare (fs);
    active = false;
}

void Voice::start (const VoiceTrigger& t, PerformanceState& state, std::uint64_t hitSeed)
{
    trigger = t;
    random.reseed (hitSeed);
    impactRandom.reseed (hitSeed + 1);
    noiseRandom.reseed (hitSeed + 2);
    swellRandom.reseed (hitSeed + 3);
    age = 0.0;
    fade = 1.0;
    fadeStep = 0.0;
    level = 1.0;
    quietTime = 0.0;
    chunkPeak = 0.0;
    countdown = 0;
    first = true;
    held = false;
    bodySwellState = 0.0;

    sources = {};
    sources.velocity = trigger.velocity;
    sources.random = random.bipolar();
    sources.sequencerPosition = trigger.sequencerPosition;
    sources.sequencerAccent = trigger.accent;
    sources.note = std::clamp (static_cast<int> (state.pad (trigger.pad)[pad::VoiceNote]), 0, 127);

    for (int i = 0; i < lfo::NumLfos; ++i)
    {
        const double* p = state.parameters + glob::lfoParam (i, 0);
        lfos[i].start (hitSeed + static_cast<std::uint64_t> (i), state.lfoCycles[static_cast<std::size_t> (i)], p[lfo::Retrigger] > 0.5);
        sources.lfoValue[i] = lfos[i].value (p, state.parameters + glob::lfoShape (i, 0));
    }
    for (auto& e : envelopes)
        e.start();
    for (int i = 0; i < 4; ++i)
        sources.envelope[i] = envelopes[i].value (state.pad (trigger.pad) + pad::envelope (i, 0));

    modulation.start (hitSeed);
    const double* base = state.pad (trigger.pad);
    modulation.evaluate (state, trigger.pad, trigger.hasLocks ? &trigger.locks : nullptr, base[pad::VoiceVelMorph], sources, 0.0, effective.data());

    // --- values fixed for the lifetime of the hit
    const double micro = effective[pad::VoiceHumanize], chance = effective[pad::VoiceRandomHit];
    const double sensitivity = effective[pad::VoiceVelSens];
    const double velocityGain = lerp (1.0, trigger.velocity * trigger.velocity, sensitivity);
    hitGain = velocityGain * (1.0 + (0.12 * micro + 0.35 * chance) * random.bipolar());
    hitForce = effective[pad::ImpactForce] * lerp (1.0, 0.35 + 0.65 * trigger.velocity, sensitivity)
             * (1.0 + (0.15 * micro + 0.5 * chance) * random.bipolar());
    hitPitch = trigger.pitchOffset + (0.15 * micro + 3.0 * chance) * random.bipolar();

    for (auto& f : filters)
        f.reset();
    for (auto& f : driveSplit)
        f.reset();
    driveCrossover.set (140.0, 0.0, fs);
    body.start (effective.data(), hitSeed);
    sub.start (effective.data(), state.subPhase[static_cast<std::size_t> (trigger.pad)]);
    noise.start (effective.data(), random);
    impact.stop();

    reversing = effective[pad::VoiceReverse] > 0.5;
    reverseLength = ! reversing ? 0.0
                  : effective[pad::VoiceReverseBeats] > 0.0 ? effective[pad::VoiceReverseBeats] * 60.0 / state.bpm
                  : effective[pad::VoiceReverseTime];
    if (! reversing)
        beginImpact();
    active = true;
}

void Voice::beginImpact()
{
    const double hardness = std::clamp (effective[pad::ImpactHardness] + 0.3 * effective[pad::VoiceRandomHit] * random.bipolar(), 0.0, 1.0);
    impact.start (effective.data(), hitForce, hardness, random);
}

void Voice::release()
{
    if (reversing)
        fadeOut();                          // the swell does not follow the amp envelope
    else
        envelopes[0].release();
}

void Voice::fadeOut()
{
    if (fadeStep <= 0.0)
        fadeStep = 1.0 / (0.004 * fs);
}

void Voice::controlTick (PerformanceState& state)
{
    constexpr double tickLength = kControlInterval;
    const double seconds = first ? 0.0 : tickLength / fs;

    // --- end of life
    if (! first)
    {
        level = chunkPeak;
        chunkPeak = 0.0;
        quietTime = level < 2.0e-5 && ! impact.isActive() && ! reversing ? quietTime + seconds : 0.0;
        if (quietTime > 0.08 || (! reversing && ! held && envelopes[0].isFinished (effective.data() + pad::envelope (0, 0))))
        {
            active = false;
            return;
        }
        age += seconds;
        for (int i = 0; i < lfo::NumLfos; ++i)
            lfos[i].advance (state.parameters + glob::lfoParam (i, 0), state.bpm, seconds);
    }

    // --- reverse swell ends: continue as a normal hit, or stop dead like a reversed recording
    if (reversing && age >= reverseLength)
    {
        reversing = false;
        if (effective[pad::VoiceReverseHit] > 0.5)
        {
            for (auto& e : envelopes)
                e.start();
            sub.start (effective.data(), 0.0);
            noise.start (effective.data(), random);
            beginImpact();
        }
        else
            fadeOut();
    }

    if (trigger.gateSeconds > 0.0 && age >= trigger.gateSeconds && ! reversing)
        envelopes[0].release();

    // --- modulation sources, then all effective parameters
    for (int i = 0; i < lfo::NumLfos; ++i)
        sources.lfoValue[i] = lfos[i].value (state.parameters + glob::lfoParam (i, 0), state.parameters + glob::lfoShape (i, 0));
    if (! first && ! isFading())            // a stolen voice keeps its sound while a new preset loads
        modulation.evaluate (state, trigger.pad, trigger.hasLocks ? &trigger.locks : nullptr,
                             state.pad (trigger.pad)[pad::VoiceVelMorph], sources, seconds, effective.data());
    const double* p = effective.data();

    const bool frozen = p[pad::VoiceFreeze] > 0.5 || state.global (glob::Freeze) > 0.5;
    const bool infinite = p[pad::VoiceInfinite] > 0.5;
    held = (frozen || infinite) && ! envelopes[0].isReleasing();

    // The ramps below aim at the end of this control interval, so envelopes are read one tick ahead.
    if (first)
        for (int i = 0; i < 4; ++i)
            sources.envelope[i] = envelopes[i].value (p + pad::envelope (i, 0));
    const double ampStart = reversing ? 0.0 : sources.envelope[0];
    if (! reversing && ! held)
        for (auto& e : envelopes)
            e.advance (tickLength / fs);
    for (int i = 0; i < 4; ++i)
        sources.envelope[i] = envelopes[i].value (p + pad::envelope (i, 0));

    double ampTarget = sources.envelope[0];
    if (reversing)
    {
        const double x = std::min (1.0, (age + tickLength / fs) / reverseLength);
        ampTarget = 0.5 * x * x * x;           // a swell leads to the impact, it must not outshine it
    }
    const double padLevel = p[pad::VoiceLevel] * hitGain * 0.5;   // headroom for simultaneous hits
    if (first)
        amp.value = ampStart * padLevel;
    amp.target (ampTarget * padLevel, false);

    // --- engines
    const double pitch = p[pad::VoicePitch] + p[pad::VoicePitchEnv] * sources.envelope[1] + hitPitch + state.pitchBend;
    const double ratio = semitones (pitch);
    const double decayScale = p[pad::VoiceDecay];
    body.update (p, ratio, decayScale, hitForce, frozen ? 2 : infinite ? 1 : 0, state.modeLimit);
    sub.update (p, ratio, decayScale, sources.envelope[1], held || reversing, kControlInterval);
    noise.update (p, ratio, decayScale, held || reversing, kControlInterval);

    // --- mixer
    bodyGain.target (p[pad::BodyLevel] * p[pad::BodyExcitation], first);
    impactGain.target (p[pad::ImpactLevel] * 0.65, first);
    subGain.target (p[pad::SubLevel] * hitForce * 1.3, first);
    noiseGain.target (p[pad::NoiseLevel] * hitForce * 1.2, first);
    const double angle = (p[pad::VoicePan] + 1.0) * 0.25 * kPi;
    panLeft.target (std::numbers::sqrt2 * std::cos (angle), first);
    panRight.target (std::numbers::sqrt2 * std::sin (angle), first);
    drive.target (p[pad::VoiceDrive], first);
    driveScale.target (driveMakeup (p[pad::VoiceDrive]), first);
    direct.target (p[pad::SendDirect], first);
    const int sends[4] = { pad::SendBody, pad::SendImpact, pad::SendSub, pad::SendNoise };
    for (int i = 0; i < 4; ++i)
        sendGain[i].target (p[sends[i]] * p[pad::SendMaster], first);

    const double cutoff = p[pad::VoiceCutoff] * std::exp2 (p[pad::VoiceFilterEnv] * sources.envelope[2]);
    filterCoefficients.set (std::min (cutoff, 21000.0), p[pad::VoiceReso], fs);
    first = false;
    countdown = kControlInterval;
}

void Voice::render (PerformanceState& state, VoiceBus& bus, int offset, int numSamples)
{
    while (numSamples > 0 && active)
    {
        if (countdown == 0)
        {
            controlTick (state);
            if (! active)
                return;
        }
        const int n = std::min (numSamples, countdown);

        double excitation[kControlInterval] {}, contact[kControlInterval];
        double bodyL[kControlInterval], bodyR[kControlInterval], subL[kControlInterval], subR[kControlInterval];
        double noiseL[kControlInterval], noiseR[kControlInterval];

        impact.render (excitation, contact, n, impactRandom);
        if (reversing)                      // the skin is kept singing by soft filtered noise while the swell rises
            for (int i = 0; i < n; ++i)
            {
                bodySwellState += 0.06 * (swellRandom.bipolar() - bodySwellState);
                excitation[i] += 0.09 * hitForce * bodySwellState;
            }
        body.render (excitation, bodyL, bodyR, n);
        sub.render (subL, subR, n);
        noise.render (noiseL, noiseR, n, noiseRandom);

        for (int i = 0; i < n; ++i)
        {
            const double gb = bodyGain.next(), gi = impactGain.next(), gs = subGain.next(), gn = noiseGain.next();
            const double b[2] = { bodyL[i] * gb, bodyR[i] * gb };
            const double c = contact[i] * gi;
            const double s[2] = { subL[i] * gs, subR[i] * gs };
            const double z[2] = { noiseL[i] * gn, noiseR[i] * gn };
            const double sb = sendGain[0].next(), si = sendGain[1].next(), ss = sendGain[2].next(), sn = sendGain[3].next();
            const double amount = drive.next(), makeup = driveScale.next();

            double gain = amp.next();
            if (fadeStep > 0.0)
            {
                fade -= fadeStep;
                if (fade <= 0.0)
                {
                    active = false;
                    break;
                }
                gain *= fade * fade * (3.0 - 2.0 * fade);
            }
            const double pan[2] = { panLeft.next() * gain, panRight.next() * gain };
            const double skip = direct.next();

            double out[2], send[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                // The sub engine has its own distortion control and stays out of this one.
                double dry = b[ch] + c + z[ch];
                double wet = b[ch] * sb + c * si + z[ch] * sn;
                if (amount > 1e-4)
                {
                    dry = saturateAboveBass (driveSplit[ch], driveCrossover, dry, amount, makeup);
                    wet = saturateAboveBass (driveSplit[2 + ch], driveCrossover, wet, amount, makeup);
                }
                dry += s[ch];
                wet += s[ch] * ss;
                out[ch] = filters[ch].process (filterCoefficients, dry).low * pan[ch];
                send[ch] = filters[2 + ch].process (filterCoefficients, wet).low * pan[ch];
            }
            const int at = offset + i;
            bus.left[at] += out[0] * (1.0 - skip);
            bus.right[at] += out[1] * (1.0 - skip);
            bus.directLeft[at] += out[0] * skip;
            bus.directRight[at] += out[1] * skip;
            bus.sendLeft[at] += send[0];
            bus.sendRight[at] += send[1];
            chunkPeak = std::max (chunkPeak, std::max (std::abs (out[0]), std::abs (out[1])));
        }
        countdown -= n;
        offset += n;
        numSamples -= n;
    }
}
} // namespace titan
