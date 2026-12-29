// AHDSR envelope evaluated as a function of time, therefore independent of sample and control rate.
#pragma once

#include "Utilities/Math.h"
#include "titan/ParameterList.h"

namespace titan
{
class Envelope
{
public:
    void start()            { time = 0.0; releaseTime = -1.0; }
    void release()          { if (releaseTime < 0.0) { releaseLevel = last; releaseTime = 0.0; } }
    bool isReleasing() const { return releaseTime >= 0.0; }

    /** Current level. p points at the seven env:: parameters. */
    double value (const double* p)
    {
        if (releaseTime >= 0.0)
            return last = releaseLevel * (1.0 - curve (p, releaseTime / p[env::Release]));

        // The minimum attack means "immediately": a percussive hit must not lose its first samples.
        const double attack = p[env::Attack] <= 0.00011 ? 0.0 : p[env::Attack];
        double t = time;
        if (t < attack)
            return last = curve (p, t / attack);
        t -= attack + p[env::Hold];
        if (t <= 0.0)
            return last = 1.0;
        return last = 1.0 + (p[env::Sustain] - 1.0) * curve (p, t / p[env::Decay]);
    }

    void advance (double seconds)
    {
        time += seconds;
        if (releaseTime >= 0.0)
            releaseTime += seconds;
    }

    bool isFinished (const double* p) const
    {
        if (releaseTime >= 0.0)
            return releaseTime >= p[env::Release];
        return p[env::Sustain] <= 0.0 && time >= p[env::Attack] + p[env::Hold] + p[env::Decay];
    }

    /** Maps progress 0..1 to 0..1. */
    static double curve (const double* p, double x)
    {
        x = std::clamp (x, 0.0, 1.0);
        double k = 0.0;
        switch (static_cast<int> (p[env::Curve]))
        {
            case 0: return x;
            case 1: k = 5.0; break;                    // fast start, slow end
            case 2: k = -5.0; break;                   // slow start, fast end
            default: k = 9.0 * p[env::Shape]; break;   // user defined
        }
        if (std::abs (k) < 1e-3)
            return x;
        return (1.0 - std::exp (-k * x)) / (1.0 - std::exp (-k));
    }

private:
    double time = 0.0, releaseTime = -1.0, releaseLevel = 0.0, last = 0.0;
};
} // namespace titan
