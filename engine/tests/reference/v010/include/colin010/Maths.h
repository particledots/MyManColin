// My Man Colin engine: the maths. Header only, original code.
//
// The voice is chaotic: a difference in the last digit of one number can grow into a different pattern. The maths
// functions that come with each Mac differ in exactly that last digit, so the engine never calls them. Everything here
// is made from + - * / and square roots, which every processor computes identically, and the engine is compiled with
// "-ffp-contract=off" for the same reason.

#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

namespace colin010
{
namespace m
{
    constexpr double kPi = 3.14159265358979323846;

    inline float clamp (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
    inline int clampInt (int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }

    // ---- slow and exact, for set-up only
    inline double exp (double x)
    {
        const double k = std::floor (x / 0.69314718055994530942 + 0.5);
        const double r = x - k * 0.69314718055994530942;
        double sum = 1.0, term = 1.0;
        for (int i = 1; i < 22; ++i) { term *= r / (double) i; sum += term; }
        return std::ldexp (sum, (int) k);
    }
    inline double log (double x)
    {
        int e = 0;
        double f = std::frexp (x, &e);                           // 0.5 <= f < 1
        if (f < 0.70710678118654752440) { f *= 2.0; --e; }
        const double z = (f - 1.0) / (f + 1.0), z2 = z * z;
        double sum = 0.0, p = z;
        for (int i = 1; i < 44; i += 2) { sum += p / (double) i; p *= z2; }
        return 2.0 * sum + (double) e * 0.69314718055994530942;
    }
    inline double pow (double x, double y) { return exp (y * log (x)); }
    inline double sin (double x)
    {
        x -= 2.0 * kPi * std::floor (x / (2.0 * kPi) + 0.5);     // -pi .. pi
        if (x > 0.5 * kPi) x = kPi - x;
        if (x < -0.5 * kPi) x = -kPi - x;
        const double x2 = x * x;
        double sum = x, term = x;
        for (int i = 1; i < 13; ++i) { term *= -x2 / (double) ((2 * i) * (2 * i + 1)); sum += term; }
        return sum;
    }
    // How far a one-pole filter moves per step to settle with this time constant.
    inline float onePole (double seconds, double rate) { return (float) (1.0 - exp (-1.0 / (seconds * rate))); }

    // ---- fast, for every sample
    // 2 to the power x, within 0.01 cent.
    inline float exp2 (float x)
    {
        x = clamp (x, -40.0f, 40.0f);
        const float fl = std::floor (x), r = x - fl;
        const float p = 1.0f + r * (0.69314718f + r * (0.24022651f + r * (0.05550411f + r * (0.00961813f + r * 0.00150407f))));
        const std::uint32_t bits = (std::uint32_t) ((int) fl + 127) << 23;
        float s;
        std::memcpy (&s, &bits, 4);
        return p * s;
    }
    // Bends like tanh, reaches +-1 exactly at +-3 and stays there.
    inline float bend (float x)
    {
        if (x > 3.0f) return 1.0f;
        if (x < -3.0f) return -1.0f;
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
    inline float bendSlope (float x)
    {
        const float x2 = x * x;
        if (x2 > 9.0f) return 0.0f;
        const float q = (9.0f - x2) / (3.0f + x2);
        return q * q * (1.0f / 9.0f);
    }
    // tan, for 0 .. 0.8
    inline float tan (float w) { const float w2 = w * w; return w * (15.0f - w2) / (15.0f - 6.0f * w2); }

    // Untouched below 'knee', bends smoothly towards 'top' and never goes above it. (Also stops anything not a number.)
    inline float limit (float x, float knee, float top)
    {
        const float a = std::fabs (x), room = top - knee;
        if (a <= knee) return x;
        if (! (a < 1.0e9f)) return 0.0f;
        const float y = knee + room * bend ((a - knee) / room);
        return x < 0.0f ? -y : y;
    }

    struct Random                          // xorshift: the same numbers on every computer
    {
        std::uint32_t s;
        explicit Random (std::uint32_t seed) : s (seed) {}
        float both() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 8388608.0f) - 1.0f; }     // -1 .. <1
    };
} // namespace m
} // namespace colin010
