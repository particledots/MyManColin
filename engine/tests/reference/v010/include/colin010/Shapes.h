// My Man Colin engine: band-limited jumps and the wavefolder. Header only.
// BlepOut and the folder are copied from TESALATOR (which has them from COMPLICATOR); own code of particledots.

#pragma once
#include <cmath>

namespace colin010
{
    // Every sharp jump is smoothed over the two samples around it (2-point polyBLEP), which removes most of the harsh
    // aliasing; the oversampling removes the rest. The output runs one oversampled sample late.
    // d = how long ago the jump happened, as a fraction of one sample: 0 <= d < 1.
    struct BlepOut
    {
        float hold = 0.0f, pendPrev = 0.0f, pendCur = 0.0f;
        void reset (float v) { hold = v; pendPrev = pendCur = 0.0f; }
        void step (float h, float d)
        {
            const float e = 1.0f - d;
            pendPrev += 0.5f * h * d * d;
            pendCur  -= 0.5f * h * e * e;
        }
        float push (float naive)
        {
            const float out = hold + pendPrev;
            hold = naive + pendCur;
            pendPrev = pendCur = 0.0f;
            return out;
        }
    };

    // Triangle fold: x while |x| <= 1, then mirrored back at +-1, again at +-3, and so on.
    struct Folder
    {
        double xp = 0.0, Fp = 0.0;
        static double f (double x)
        {
            double u = x + 1.0;
            u -= 4.0 * std::floor (u * 0.25);
            const double v = u - 1.0;
            return v <= 1.0 ? v : 2.0 - v;
        }
        static double F (double x)
        {
            double u = x + 1.0;
            u -= 4.0 * std::floor (u * 0.25);
            const double v = u - 1.0;
            return v <= 1.0 ? 0.5 * v * v : 0.5 + 2.0 * (v - 1.0) - 0.5 * (v * v - 1.0);
        }
        void reset() { xp = 0.0; Fp = F (0.0); }
        // The average of the fold between the previous and the current input (first-order antiderivative anti-aliasing).
        float next (double x)
        {
            const double Fx = F (x), dx = x - xp;
            const double y = std::fabs (dx) < 1.0e-6 ? f (0.5 * (x + xp)) : (Fx - Fp) / dx;
            xp = x; Fp = Fx;
            return (float) y;
        }
    };
} // namespace colin010
