#include "colin010/Reverb.h"
#include "colin010/Maths.h"

#include <algorithm>

namespace colin010
{
void Reverb::Line::set (int longest)
{
    int s = 1;
    while (s < longest + 4) s <<= 1;
    b.assign ((size_t) s, 0.0f);
    mask = s - 1;
    w = 0;
}
void Reverb::Line::clear() { std::fill (b.begin(), b.end(), 0.0f); w = 0; }

float Reverb::loopGain (float knob)
{
    if (knob >= kEndless) return 1.0f;
    const float x = knob / kEndless;
    float g = 0.35f + 0.63f * std::sqrt (x);
    if (x > 0.9f) g += (1.0f - g) * (x - 0.9f) * 9.5f;        // the last stretch leads up to "for ever" without a jump
    return g;
}

float Reverb::seconds (float knob)
{
    if (knob >= kEndless) return -1.0f;
    // Each loop is about 0.358 s long and applies the gain twice.
    return (float) (0.358 * -6.907755 / (2.0 * m::log ((double) loopGain (knob))));
}

void Reverb::prepare (double rate)
{
    const double k = rate / 29761.0;                          // the paper's sample rate
    auto len = [k] (int n) { return std::max (2, (int) std::floor (n * k + 0.5)); };
    static constexpr int inN[4] = { 142, 107, 379, 277 }, ap1N[2] = { 672, 908 }, d1N[2] = { 4453, 4217 },
                         ap2N[2] = { 1800, 2656 }, d2N[2] = { 3720, 3163 },
                         tapN[14] = { 266, 2974, 1913, 1996, 1990, 187, 1066, 353, 3627, 1228, 2673, 2111, 335, 121 };
    swing = (float) (14.0 * k);
    for (int i = 0; i < 4; ++i) { nIn[i] = len (inN[i]); in[i].set (nIn[i]); }
    for (int i = 0; i < 2; ++i)
    {
        n1[i] = len (ap1N[i]);  ap1[i].set (n1[i] + (int) swing + 2);
        nd1[i] = len (d1N[i]);  d1[i].set (nd1[i]);
        n2[i] = len (ap2N[i]);  ap2[i].set (n2[i]);
        nd2[i] = len (d2N[i]);  d2[i].set (nd2[i]);
    }
    for (int i = 0; i < 14; ++i) tap[i] = len (tapN[i]);
    sweepStep = (float) (0.93 / rate);
    lowCoef = m::onePole (1.0 / (2.0 * m::kPi * 12.0), rate);
    inCoef = m::onePole (1.0 / (2.0 * m::kPi * 8000.0), rate);
    energyCoef = m::onePole (1.0, rate);
    reset();
}

void Reverb::reset()
{
    for (auto& l : in) l.clear();
    for (int i = 0; i < 2; ++i)
    {
        ap1[i].clear(); d1[i].clear(); ap2[i].clear(); d2[i].clear();
        damp[i] = low[i] = tail[i] = 0.0f;
    }
    sweep = inLow = energy = keep = 0.0f;
}

void Reverb::setDecay (float knob)
{
    const float g = loopGain (knob), g2 = g * g;
    dark = 0.36f * (1.0f - g);
    diffuse = m::clamp (g + 0.15f, 0.25f, 0.5f);
    feed = 0.9f * std::sqrt (std::max (0.012f, 1.0f - g2 * g2));
    gain = g;
    endless = knob >= kEndless;
    if (! endless) keep = 0.0f;
}

void Reverb::process (float x, float& left, float& right)
{
    inLow += inCoef * (x * feed - inLow);
    float y = inLow;
    y = in[0].allpass (y, nIn[0], 0.75f);
    y = in[1].allpass (y, nIn[1], 0.75f);
    y = in[2].allpass (y, nIn[2], 0.625f);
    y = in[3].allpass (y, nIn[3], 0.625f);

    sweep += sweepStep;
    if (sweep >= 1.0f) sweep -= 1.0f;
    float q = sweep + 0.25f;
    if (q >= 1.0f) q -= 1.0f;
    const float wave[2] = { 4.0f * std::fabs (sweep - 0.5f) - 1.0f, 4.0f * std::fabs (q - 0.5f) - 1.0f };

    // endless: remember the loudest the loops have been and give back what they lose (at most 1% a pass)
    energy += energyCoef * (tail[0] * tail[0] + tail[1] * tail[1] - energy);
    float pass = gain;
    if (endless)
    {
        keep = std::max (keep, energy);
        if (keep > 1.0e-9f) pass = 1.0f + 0.02f * std::min (0.5f, 1.0f - energy / keep);
    }

    const float into[2] = { y + tail[1], y + tail[0] };
    for (int i = 0; i < 2; ++i)
    {
        // the first all-pass wanders a little in length, so that nothing rings metallic
        const float z = ap1[i].between ((float) n1[i] - 1.0f + swing * wave[i]);
        const float v = m::limit (into[i], 0.6f, 0.9f) + 0.7f * z;
        ap1[i].push (v);
        const float a = d1[i].at (nd1[i] - 1);
        d1[i].push (z - 0.7f * v);
        damp[i] += (1.0f - dark) * (a - damp[i]);
        low[i] += lowCoef * (damp[i] - low[i]);
        const float u = ap2[i].allpass ((damp[i] - low[i]) * pass, n2[i], diffuse);
        tail[i] = pass * d2[i].at (nd2[i] - 1);
        d2[i].push (u);
    }
    left  = 0.6f * (d1[1].at (tap[0]) + d1[1].at (tap[1]) - ap2[1].at (tap[2]) + d2[1].at (tap[3])
                    - d1[0].at (tap[4]) - ap2[0].at (tap[5]) - d2[0].at (tap[6]));
    right = 0.6f * (d1[0].at (tap[7]) + d1[0].at (tap[8]) - ap2[0].at (tap[9]) + d2[0].at (tap[10])
                    - d1[1].at (tap[11]) - ap2[1].at (tap[12]) - d2[1].at (tap[13]));
}
} // namespace colin010
