#include "colin010/Resampler.h"
#include "colin010/Maths.h"

#include <algorithm>

namespace colin010
{
namespace
{
    double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 64; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
            if (term < sum * 1.0e-12) break;
        }
        return sum;
    }
    constexpr double kAtten = 100.0;                        // dB
    double passEdge (double rate) { return std::min (20000.0, 0.45 * rate); }

    // Four running sums: the same result on every computer, and quick.
    float dot (const float* a, const float* b, int n)
    {
        float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
        int k = 0;
        for (; k + 3 < n; k += 4)
        {
            s0 += a[k] * b[k];         s1 += a[k + 1] * b[k + 1];
            s2 += a[k + 2] * b[k + 2]; s3 += a[k + 3] * b[k + 3];
        }
        for (; k < n; ++k) s0 += a[k] * b[k];
        return (s0 + s1) + (s2 + s3);
    }
}

int Lowpass::delayFor (double rate)
{
    const double pass = passEdge (rate), width = (rate - 2.0 * pass) / rate;      // as a fraction of the project rate
    const double length = (kAtten - 7.95) / (2.285 * 2.0 * m::kPi * width);       // in project samples
    return std::max (2, (int) std::ceil (0.5 * length));
}

void Lowpass::design (double rate, int factor)
{
    fac = factor;
    const int half = delayFor (rate) * fac, n = 2 * half + 1;
    const double cutoff = 0.5 / (double) fac;               // half the project rate, as a fraction of the oversampled rate
    const double beta = 0.1102 * (kAtten - 8.7), i0b = besselI0 (beta);
    std::vector<double> d ((size_t) n);
    double sum = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double x = (double) (i - half), r = x / (double) half;
        const double sinc = i == half ? 2.0 * cutoff : m::sin (2.0 * m::kPi * cutoff * x) / (m::kPi * x);
        d[(size_t) i] = sinc * besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0b;
        sum += d[(size_t) i];
    }
    t.resize ((size_t) n);
    for (int i = 0; i < n; ++i) t[(size_t) i] = (float) (d[(size_t) i] / sum);
}

void Down::prepare (const Lowpass& f) { h = f.taps(); fac = f.factor(); buf.assign (h.size() * 2, 0.0f); pos = 0; }
void Down::reset() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
float Down::process (const float* in)
{
    const int n = (int) h.size();
    for (int i = 0; i < fac; ++i)
    {
        pos = pos == 0 ? n - 1 : pos - 1;
        buf[(size_t) pos] = buf[(size_t) (pos + n)] = in[i];
    }
    return dot (h.data(), buf.data() + pos, n);
}

void Up::prepare (const Lowpass& f)
{
    fac = f.factor();
    const auto& t = f.taps();
    len = ((int) t.size() + fac - 1) / fac;
    h.assign ((size_t) (len * fac), 0.0f);
    for (int i = 0; i < (int) t.size(); ++i)
        h[(size_t) ((i % fac) * len + i / fac)] = t[(size_t) i] * (float) fac;
    buf.assign ((size_t) len * 2, 0.0f);
    pos = 0;
}
void Up::reset() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
void Up::process (float x, float* out)
{
    pos = pos == 0 ? len - 1 : pos - 1;
    buf[(size_t) pos] = buf[(size_t) (pos + len)] = x;
    for (int i = 0; i < fac; ++i)
        out[i] = dot (h.data() + (size_t) (i * len), buf.data() + pos, len);
}
} // namespace colin010
