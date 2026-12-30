// My Man Colin engine: the 16 waves of Osc 1 and the sum of sines of Osc 2. Original waves, computed once.
//
// Each wave is a list of harmonics. It is stored eleven times, each copy with half the harmonics of the one before, so
// that a high note uses a copy without harmonics that would fold back into the audible range.

#pragma once
#include "Params.h"
#include <cmath>
#include <vector>

namespace colin010
{
    class Tables
    {
    public:
        static constexpr int kSize = 2048, kCopies = 11;
        static const Tables& get();
        static const char* waveName (int wave);

        // phase 0 <= p < 1
        float read (int wave, int copy, float p) const
        {
            const float x = p * (float) kSize;
            const int i = (int) x & (kSize - 1);
            const float f = x - std::floor (x);
            const float* d = data.data() + ((size_t) (wave * kCopies + copy)) * (size_t) (kSize + 1);
            return d[i] + f * (d[i + 1] - d[i]);
        }
        float sine (float p) const { return read (0, 0, p); }

        // Which copy to use when the phase moves this much per sample.
        static int copyFor (float inc)
        {
            const float most = 0.45f / inc;
            int c = 0;
            for (float h = 1024.0f; h > most && c < kCopies - 1; h *= 0.5f) ++c;
            return c;
        }
        float wave1 (int wave, float xfade, int copy, float p) const
        {
            const float a = read (wave, copy, p);
            return xfade > 0.0f ? a + xfade * (read ((wave + 1) & (kNumWaves - 1), copy, p) - a) : a;
        }

        // Osc 2: a sine with the 2nd to 6th harmonic added one after another by Overtones, at a steady peak level.
        struct Overtones { float level[5], scale; };
        static Overtones overtones (float knob);
        float wave2 (const Overtones& o, float p) const
        {
            float s = sine (p);
            for (int h = 0; h < 5; ++h)
                if (o.level[h] > 0.0f)
                {
                    float q = p * (float) (h + 2);
                    q -= std::floor (q);
                    s += o.level[h] * sine (q);
                }
            return s * o.scale;
        }
        static float foldGain (float knob) { return 1.0f + 9.0f * knob * knob; }

    private:
        Tables();
        std::vector<float> data;
    };
} // namespace colin010
