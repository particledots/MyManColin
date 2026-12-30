// My Man Colin engine: the low-pass filter, in the manner of the MS-20's early filter. Header only, original code.
//
// Two one-pole stages (12 dB per octave) with the resonance fed back into the first stage's capacitor, and the feedback
// itself bends and clips, which is what makes that filter scream instead of whistle. The equations of one sample are
// solved together (trapezoidal rule, two Newton steps), so nothing is late in the loop and it stays in tune when it
// sings. The clipping also keeps it bounded, however high the resonance.

#pragma once
#include "Maths.h"

namespace colin010
{
    struct Filter
    {
        float s1 = 0.0f, s2 = 0.0f, y = 0.0f;
        void reset() { s1 = s2 = y = 0.0f; }

        // g = tan (pi x cutoff / rate); k = resonance, sings from 2
        float process (float x, float g, float k)
        {
            const float a = 1.0f + g, G = g / a, b = s2 + G * (s1 + g * x);
            float v = y;
            for (int i = 0; i < 2; ++i)
                v -= (v * a - b - G * k * 0.5f * m::bend (2.0f * v)) / (a - G * k * m::bendSlope (2.0f * v));
            y = v;
            const float fb = k * 0.5f * m::bend (2.0f * v);
            const float v1 = (s1 + g * x + fb) / a;
            s1 = 2.0f * (v1 - fb) - s1;
            s2 = 2.0f * v - s2;
            return v;
        }
    };
} // namespace colin010
