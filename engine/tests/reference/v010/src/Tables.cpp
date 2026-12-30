#include "colin010/Tables.h"
#include "colin010/Maths.h"

#include <algorithm>

namespace colin010
{
const Tables& Tables::get() { static const Tables t; return t; }

const char* Tables::waveName (int wave)
{
    static const char* const names[kNumWaves] = { "Sine", "Triangle", "Organ", "Hollow", "Soft saw", "Saw", "Square", "Thin",
                                                  "Ah", "Oo", "Ee", "Glass", "Comb", "Rust", "Rasp", "Static" };
    return names[m::clampInt (wave, 0, kNumWaves - 1)];
}

namespace
{
    double bump (int h, double centre, double width) { const double u = ((double) h - centre) / width; return m::exp (-0.5 * u * u); }

    // +1 or -1, scattered (it keeps a wave with many harmonics from piling them all up in one spike)
    double scatter (unsigned h, unsigned seed)
    {
        unsigned x = h * 2654435761u + seed;
        x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16;
        return (x & 1u) != 0 ? 1.0 : -1.0;
    }

    // The strength of harmonic h of each wave: s = sine part, c = cosine part.
    void harmonic (int wave, int h, double& s, double& c)
    {
        const double n = (double) h;
        const bool odd = (h & 1) != 0;
        const unsigned u = (unsigned) h;
        s = c = 0.0;
        switch (wave)
        {
            case 0:  s = h == 1 ? 1.0 : 0.0; break;
            case 1:  s = odd ? (((h / 2) & 1) != 0 ? -1.0 : 1.0) / (n * n) : 0.0; break;
            case 2:  s = h == 1 ? 1.0 : h == 2 ? 0.5 : h == 4 ? 0.35 : h == 8 ? 0.25 : 0.0; break;
            case 3:  s = odd ? m::exp (-0.12 * n) / std::sqrt (n) : 0.0; break;
            case 4:  s = m::pow (n, -1.6); break;
            case 5:  s = 1.0 / n; break;
            case 6:  s = odd ? 1.0 / n : 0.0; break;
            case 7:  c = m::sin (m::kPi * n * 0.12) / n; break;
            case 8:  s = bump (h, 1, 1) + 0.9 * bump (h, 6, 1.6) + 0.5 * bump (h, 10, 1.8) + 0.15 * bump (h, 24, 3); break;
            case 9:  s = bump (h, 1, 1) + 0.8 * bump (h, 3, 1.1) + 0.12 * bump (h, 20, 3); break;
            case 10: s = bump (h, 1, 0.6) + 0.6 * bump (h, 2.5, 0.6) + 0.5 * bump (h, 18, 2) + 0.3 * bump (h, 26, 3); break;
            case 11: s = h == 1 ? 1.0 : h == 3 ? 0.7 : h == 7 ? 0.6 : h == 11 ? 0.5 : h == 17 ? 0.35 : h == 23 ? 0.25 : 0.0; break;
            case 12: s = (h % 5 == 1 || h % 5 == 4) ? m::exp (-0.02 * n) / std::sqrt (n) : 0.0; break;
            case 13: s = h < 120 ? scatter (u, 1u) * m::pow (n, -0.8) : 0.0; break;
            case 14: s = h < 64 ? (odd ? 1.0 : 0.2) * scatter (u, 7u) * m::pow (n, -0.7) : 0.0; break;
            default:
                if (h < 200)
                {
                    s = scatter (u, 3u) * (0.3 + (double) (((u * 40503u) >> 5) & 3u) / 3.0) / std::sqrt (n);
                    c = scatter (u, 5u) * (0.3 + (double) (((u * 30011u) >> 4) & 3u) / 3.0) / std::sqrt (n);
                }
                break;
        }
    }
}

Tables::Tables() : data ((size_t) (kNumWaves * kCopies) * (size_t) (kSize + 1), 0.0f)
{
    std::vector<double> sn ((size_t) kSize), v ((size_t) kSize);
    for (int i = 0; i < kSize; ++i) sn[(size_t) i] = m::sin (2.0 * m::kPi * (double) i / (double) kSize);

    for (int w = 0; w < kNumWaves; ++w)
    {
        std::fill (v.begin(), v.end(), 0.0);
        int h = 1;
        // From the copy with one harmonic up to the full one; every copy is stored on the way.
        for (int copy = kCopies - 1; copy >= 0; --copy)
        {
            const int top = std::min (kSize / 2 - 1, 1 << (kCopies - 1 - copy));
            for (; h <= top; ++h)
            {
                double s, c;
                harmonic (w, h, s, c);
                if (s == 0.0 && c == 0.0) continue;
                for (int i = 0; i < kSize; ++i)
                {
                    const int k = (h * i) & (kSize - 1);
                    v[(size_t) i] += s * sn[(size_t) k] + c * sn[(size_t) ((k + kSize / 4) & (kSize - 1))];
                }
            }
            float* d = data.data() + (size_t) (w * kCopies + copy) * (size_t) (kSize + 1);
            for (int i = 0; i < kSize; ++i) d[i] = (float) v[(size_t) i];
        }
        // All waves about equally loud; the spiky ones may stand a little taller.
        double peak = 1.0e-9, sum = 0.0;
        for (double x : v) { peak = std::max (peak, std::fabs (x)); sum += x * x; }
        const double scale = std::min (1.5 / peak, 0.62 / std::sqrt (sum / (double) kSize));
        for (int copy = 0; copy < kCopies; ++copy)
        {
            float* d = data.data() + (size_t) (w * kCopies + copy) * (size_t) (kSize + 1);
            for (int i = 0; i < kSize; ++i) d[i] = (float) ((double) d[i] * scale);
            d[kSize] = d[0];
        }
    }
}

Tables::Overtones Tables::overtones (float knob)
{
    Overtones o {};
    float sum = 1.0f;
    for (int h = 0; h < 5; ++h)
    {
        o.level[h] = m::clamp (knob * 5.0f - (float) h, 0.0f, 1.0f) * (0.75f - 0.09f * (float) h);
        sum += o.level[h] * 0.55f;
    }
    o.scale = 1.13f / sum;                                  // (the stored sine peaks at 0.877)
    return o;
}
} // namespace colin010
