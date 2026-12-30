// My Man Colin engine: the reverb. Own code for the "plate" that Jon Dattorro published in full (Effect Design, Part 1:
// Reverberator and Other Filters, J. Audio Eng. Soc. 45/9, 1997): four diffusers into two long loops that feed each
// other, with the paper's delay lengths and output taps.
//
// Mine: a limiter in each loop, darkening that fades out as the decay gets long, less going in the longer the decay is
// (so endless does not mean endlessly louder), and at the top a level keeper that gives back the little that the loops still
// lose: it then really rings for ever, at the level it had.

#pragma once
#include <vector>

namespace colin010
{
    class Reverb
    {
    public:
        void prepare (double sampleRate);
        void reset();
        void setDecay (float knob);                           // 0..1; endless from kEndless up
        void process (float in, float& left, float& right);

        static constexpr float kEndless = 0.96f;
        static float loopGain (float knob);
        static float seconds (float knob);                    // about how long to fall by 60 dB; < 0 = for ever

    private:
        struct Line
        {
            std::vector<float> b;
            int w = 0, mask = 0;
            void set (int longest);
            void clear();
            void push (float x) { w = (w + 1) & mask; b[(size_t) w] = x; }
            float at (int n) const { return b[(size_t) ((w - n) & mask)]; }
            float between (float n) const { const int i = (int) n; const float a = at (i); return a + (n - (float) i) * (at (i + 1) - a); }
            // Schroeder all-pass, n samples long
            float allpass (float x, int n, float g)
            {
                const float z = at (n - 1), v = x - g * z;
                push (v);
                return z + g * v;
            }
        };
        Line in[4], ap1[2], d1[2], ap2[2], d2[2];
        int nIn[4] = {}, n1[2] = {}, nd1[2] = {}, n2[2] = {}, nd2[2] = {}, tap[14] = {};
        float swing = 0.0f, sweep = 0.0f, sweepStep = 0.0f, lowCoef = 0.0f, inCoef = 0.65f;
        float inLow = 0.0f, damp[2] = {}, low[2] = {}, tail[2] = {};
        bool endless = false;
        float energy = 0.0f, keep = 0.0f, energyCoef = 0.0f;
        float gain = 0.5f, dark = 0.1f, feed = 0.3f, diffuse = 0.5f;
    };
} // namespace colin010
