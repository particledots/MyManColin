// The engine's self-test. Every push runs it; any failure stops the build.

#include "colin/Engine.h"
#include "colin/Presets.h"
#include "colin010/Engine.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace colin;

static int checks = 0, failures = 0;
#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (! (cond)) {                                                    \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond);          \
            std::printf (__VA_ARGS__);                                     \
            std::printf ("\n");                                            \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

using Audio = std::vector<float>;

struct Rig
{
    Engine e;
    Params p;
    double rate;
    Audio l, r;
    explicit Rig (const Params& start = Params(), double sr = 48000.0) : p (start), rate (sr) { e.setParams (p); e.prepare (sr); }
    void run (int n, const float* side = nullptr, int block = 512)
    {
        const size_t at = l.size();
        l.resize (at + (size_t) n); r.resize (at + (size_t) n);
        for (int i = 0; i < n; i += block)
        {
            const int m = std::min (block, n - i);
            float* o[2] = { l.data() + at + (size_t) i, r.data() + at + (size_t) i };
            e.setParams (p);
            e.process (o, 2, m, side != nullptr ? side + i : nullptr);
        }
    }
    void seconds (double s) { run ((int) (s * rate)); }
};

// Nothing but Osc 1's sine, straight through an open filter.
static Params plain()
{
    Params p;
    p.wave = 0; p.xfade = 0; p.cross1 = p.lfo1 = p.rung1 = 0; p.cross2 = p.lfo2 = p.rung2 = 0; p.fold = p.overtones = 0;
    p.mix1 = 0.7f; p.mix2 = p.mixPulse = p.mixXor = p.mixNoise = 0;
    p.cut = 1; p.reso = 0; p.rungFilter = p.lfoFilter = 0; p.reverb = 0; p.grit = 0;
    return p;
}
static double rms (const Audio& a, size_t from = 0, size_t to = ~(size_t) 0)
{
    to = std::min (to, a.size());
    double s = 0;
    for (size_t i = from; i < to; ++i) s += (double) a[i] * a[i];
    return std::sqrt (s / (double) std::max<size_t> (1, to - from));
}
static double dB (double x) { return 20.0 * std::log10 (std::max (1.0e-9, x)); }
static double peakOf (const Audio& a, size_t from = 0) { double m = 0; for (size_t i = from; i < a.size(); ++i) m = std::max (m, (double) std::fabs (a[i])); return m; }
static bool finite (const Audio& a) { for (float x : a) if (! std::isfinite (x)) return false; return true; }
static double hzOf (const Audio& a, double rate, size_t from)
{
    double first = -1, last = -1; int n = 0;
    for (size_t i = from + 1; i < a.size(); ++i)
        if (a[i - 1] < 0 && a[i] >= 0)
        {
            const double t = (double) i - (double) a[i] / ((double) a[i] - a[i - 1]);
            if (first < 0) first = t; else ++n;
            last = t;
        }
    return n > 0 ? (double) n * rate / (last - first) : 0.0;
}
static double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }

// ------------------------------------------------------------------------------------------------ pitch and notes

static void testPitch()
{
    double worst = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (float note : { 24.0f, 45.0f, 60.0f, 81.0f, 105.0f })
        {
            Params p = plain(); p.pitch1 = note;
            Rig g (p, sr); g.seconds (2.0);
            worst = std::max (worst, std::fabs (cents (hzOf (g.l, sr, (size_t) (0.2 * sr)), 440.0 * std::pow (2.0, (note - 69.0) / 12.0))));
        }
    CHECK (worst < 0.5, "Osc 1 in tune: worst %.3f cents", worst);
    {
        Params p = plain(); p.mix1 = 0; p.mix2 = 0.7f; p.pitch2 = 57; p.fine2 = 0.5f;
        Rig g (p); g.seconds (2.0);
        const double c = cents (hzOf (g.l, 48000, 9600), 440.0 * std::pow (2.0, (57.5 - 69.0) / 12.0));
        CHECK (std::fabs (c) < 0.5, "Osc 2 and Fine: %.3f cents", c);
    }
    // Keys: C3 (60) plays the knob's pitch, other notes move it, the last note stays; without Keys nothing moves
    for (bool keys : { true, false })
    {
        Params p = plain(); p.pitch1 = 45; p.keys1 = keys;
        double want[] = { 45, 45, 52, 52 };
        Rig g (p);
        for (int step = 0; step < 4; ++step)
        {
            if (step == 1) g.e.noteOn (60);
            if (step == 2) g.e.noteOn (67);
            if (step == 3) { g.e.noteOff (67); g.e.noteOff (60); g.e.noteOn (67); g.e.noteOff (67); }
            const size_t at = g.l.size();
            g.seconds (1.0);
            Audio part (g.l.begin() + (long) at, g.l.end());
            const double c = cents (hzOf (part, 48000, 14400), 440.0 * std::pow (2.0, ((keys ? want[step] : 45.0) - 69.0) / 12.0));
            CHECK (std::fabs (c) < 0.6, "keys %d step %d: %.2f cents", keys, step, c);
        }
        g.e.pitchBend (2.0f);
        Rig b (p); b.e.pitchBend (2.0f); b.seconds (1.0);
        const double c = cents (hzOf (b.l, 48000, 14400), 110.0);
        CHECK (std::fabs (c - (keys ? 200.0 : 0.0)) < 1.0, "bend with keys %d: %.1f cents", keys, c);
    }
    // Notes mode: silent before the note, starts exactly at the note, and falls silent after it
    {
        Params p = plain(); p.play = PlayNotes; p.attack = 0; p.release = 0.2f;
        Rig g (p); g.run (4000);
        const int lat = g.e.latencySamples();
        CHECK (peakOf (g.l) < 1.0e-6, "Notes: silent without a note (%g)", peakOf (g.l));
        g.e.noteOn (60); g.run (4000);
        Audio before (g.l.begin(), g.l.begin() + 4000 + lat * 2 / 3 - 40);
        CHECK (peakOf (before) < 1.0e-3 && rms (g.l, 5000, 8000) > 0.02, "Notes: sounds from the note on (%g, %g)", peakOf (before), rms (g.l, 5000, 8000));
        g.e.noteOff (60); g.seconds (1.5);
        CHECK (rms (g.l, g.l.size() - 4800) < 1.0e-6, "Notes: silent after the release (%g)", rms (g.l, g.l.size() - 4800));
        g.e.noteOn (60); g.e.noteOn (64); g.e.noteOff (64); g.seconds (0.5);
        CHECK (rms (g.l, g.l.size() - 4800) > 0.02, "Notes: the note still held keeps sounding");
        g.e.allNotesOff(); g.seconds (1.5);
        CHECK (rms (g.l, g.l.size() - 4800) < 1.0e-6, "all notes off");
    }
    // Glide takes time, and arrives
    {
        Params p = plain(); p.keys1 = true; p.glide = 0.8f;
        Rig g (p); g.e.noteOn (48); g.seconds (0.5); g.e.noteOn (72);
        const size_t a = g.l.size(); g.seconds (0.05);
        Audio early (g.l.begin() + (long) a, g.l.end());
        g.seconds (4.0);
        const double e = hzOf (early, 48000, 200), end = hzOf (g.l, 48000, g.l.size() - 24000);
        CHECK (e < 160.0 && std::fabs (cents (end, 220.0)) < 1.0, "glide: %.1f Hz early, %.1f Hz at the end", e, end);
    }
    std::printf ("pitch: worst %.3f cents at 44.1 to 192 kHz\n", worst);
}

// ------------------------------------------------------------------------------------------------ rungler

static std::vector<int> stepsOf (const Engine& e, unsigned from)
{
    std::vector<int> v;
    for (unsigned n = from; n < e.stepCount(); ++n) v.push_back (e.stepAt (n));
    return v;
}
static bool repeats (const std::vector<int>& v, size_t period)
{
    if (v.size() < period * 2) return false;
    for (size_t i = 0; i + period < v.size(); ++i) if (v[i] != v[i + period]) return false;
    return true;
}

static void testRungler()
{
    // The clock is Osc 2, exactly
    {
        Params p; p.rung2 = p.cross2 = 0; p.pitch2 = 9.0f;             // 13.75 Hz
        Rig g (p); g.seconds (20);
        CHECK (std::abs ((int) g.e.stepCount() - 275) <= 1, "clock from Osc 2: %u steps in 20 s (275)", g.e.stepCount());
        p.clock = ClockLfo; p.lfoRate = 7.0f;
        Rig h (p); h.seconds (20);
        CHECK (std::abs ((int) h.e.stepCount() - 140) <= 1, "clock from the LFO: %u steps in 20 s (140)", h.e.stepCount());
    }
    // Every step follows from the one before: the three bits move up by one
    {
        Rig g; int wrong = 0, kinds = 0; bool seen[8] = {};
        unsigned done = 0; int before = -1;
        for (int i = 0; i < 400; ++i)
        {
            g.run (4800);
            for (int s : stepsOf (g.e, done)) { if (before >= 0 && ((before << 1) & 7) != (s & 6)) ++wrong; before = s; if (! seen[s]) { seen[s] = true; ++kinds; } }
            done = g.e.stepCount();
        }
        CHECK (wrong == 0 && kinds == 8 && done > 200, "%d of %u steps break the shift rule, %d of 8 steps used", wrong, done, kinds);
        CHECK (! repeats (stepsOf (g.e, done - 60), 8), "running: the pattern does not simply loop");
    }
    // Hold: a loop of eight, whatever the clock
    for (int clock : { ClockLfo, ClockOsc2 })
    {
        Params p; p.clock = clock; p.lfoRate = 9; p.pitch2 = 6;
        Rig g (p); g.seconds (4.4); g.p.hold = true; g.run (4800);
        const unsigned from = g.e.stepCount(); g.seconds (5);
        CHECK (repeats (stepsOf (g.e, from), 8), "Hold loops eight steps (clock %d)", clock);
        g.p.hold = false; g.seconds (6);
        CHECK (! repeats (stepsOf (g.e, g.e.stepCount() - 40), 8), "Hold off: it moves on (clock %d)", clock);
    }
    // Offset: at the ends the data never changes, so it loops (8 steps, or 16 with the second half upside down)
    for (float offset : { -1.0f, 1.0f })
    {
        Params p; p.offset = offset; p.clock = ClockLfo; p.lfoRate = 9;
        Rig g (p); g.seconds (7);
        const auto v = stepsOf (g.e, g.e.stepCount() - 60);
        CHECK (repeats (v, offset < 0 ? 8 : 16) && (offset < 0 || ! repeats (v, 8)), "Offset %.0f loops", offset);
    }
    std::printf ("rungler: clocks exact, shift rule kept, Hold loops 8, Offset ends loop 8 and 16\n");
}

static void testLfoSync()
{
    // 1/8 notes at 100 bpm: 3.333 a second, and exactly on Logic's position at any block size and after a jump
    for (int block : { 64, 480, 1000 })
    {
        Params p; p.clock = ClockLfo; p.lfoSync = true; p.lfoLength = 11;
        Rig g (p);
        double q = 0; const double per = 100.0 / 60.0 / 48000.0;
        std::vector<double> at;
        for (int i = 0; i < 48000 * 12; i += block)
        {
            if (i == block * 3000 / block * 40) q += 16.0;
            const unsigned was = g.e.stepCount();
            g.e.setTransport (true, 100.0, q, 4.0);
            g.run (block, nullptr, block);
            if (g.e.stepCount() != was) at.push_back (q);
            q += per * block;
        }
        int off = 0;
        for (double x : at) { const double into = (std::ceil (x / 0.5 - 1.0e-6) * 0.5 - x) / per; if (into > block + 1) ++off; }
        CHECK (at.size() >= 38 && at.size() <= 42 && off == 0, "synced: %zu steps in 12 s (40), %d off the beat (block %d)", at.size(), off, block);
    }
    CHECK (std::fabs (Engine::lengthQuarters (3, 3.0) - 3.0) < 1e-9 && std::fabs (Engine::lengthQuarters (0, 4.0) - 32.0) < 1e-9, "bars follow the time signature");
    // every shape stays within -1..1 and moves the pitch
    for (int w = 0; w < kNumLfoWaves; ++w)
    {
        Params p; p.lfoWave = w; p.lfoRate = 3;
        Rig g (p); float lo = 9, hi = -9;
        for (int i = 0; i < 600; ++i) { g.run (240); lo = std::min (lo, g.e.lfoValue()); hi = std::max (hi, g.e.lfoValue()); }
        CHECK (lo < -0.6f && hi > 0.6f && lo >= -1.01f && hi <= 1.01f, "LFO shape %d: %.2f .. %.2f", w, lo, hi);
    }
    std::printf ("lfo: synced steps on the beat, also after a jump; 7 shapes in range\n");
}

// ------------------------------------------------------------------------------------------------ same again

static Params randomParams (std::mt19937& g, bool anyQuality = true)
{
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    auto pick = [&] (int n) { return std::min (n - 1, (int) (u (g) * (float) n)); };
    Params p;
    p.pitch1 = kPitchLow + u (g) * (kPitchHigh - kPitchLow); p.pitch2 = kPitchLow + u (g) * (kPitchHigh - kPitchLow);
    p.fine1 = 2 * u (g) - 1; p.fine2 = 2 * u (g) - 1; p.keys1 = u (g) > 0.5f; p.keys2 = u (g) > 0.5f;
    p.wave = pick (16); p.xfade = u (g); p.cross1 = u (g); p.lfo1 = u (g); p.rung1 = u (g);
    p.fold = u (g); p.overtones = u (g); p.cross2 = u (g); p.lfo2 = u (g); p.rung2 = u (g);
    p.offset = 2 * u (g) - 1; p.hold = u (g) > 0.7f; p.clock = pick (2);
    p.lfoRate = 0.01f * std::pow (5000.0f, u (g)); p.lfoWave = pick (kNumLfoWaves); p.lfoSync = u (g) > 0.5f; p.lfoLength = pick (kNumLengths);
    p.mix1 = u (g); p.mix2 = u (g); p.mixPulse = u (g); p.mixXor = u (g); p.mixNoise = u (g);
    p.cut = u (g); p.reso = u (g); p.rungFilter = u (g); p.lfoFilter = u (g);
    p.play = u (g) > 0.8f ? 1 : 0; p.glide = u (g); p.attack = u (g) * 0.6f; p.release = u (g);
    p.jack = pick (kNumJacks); p.scGain = 48 * u (g) - 24;
    p.decay = u (g) > 0.6f ? 1.0f : u (g); p.reverb = u (g); p.grit = u (g); p.level = u (g);
    p.quality = anyQuality ? pick (3) : 1;
    return p;
}

static void testRepeatable()
{
    std::mt19937 g (11);
    int different = 0, afterRestart = 0;
    const Audio side = [] { Audio s (96000); for (size_t i = 0; i < s.size(); ++i) s[i] = 0.7f * (float) std::sin (0.013 * (double) i); return s; }();
    for (int i = 0; i < 24; ++i)
    {
        const Params p = randomParams (g);
        Rig a (p, i % 3 == 0 ? 44100.0 : 48000.0), b (p, a.rate), c (p, a.rate);
        for (Rig* r : { &a, &b }) r->e.noteOn (57);
        a.run (96000, side.data(), 512);
        b.run (96000, side.data(), 1 + i * 37);
        if (a.l != b.l || a.r != b.r) ++different;
        // the same after all sorts of other things, once restarted
        c.p = randomParams (g); c.seconds (0.7); c.p = p; c.e.setParams (p); c.e.noteOn (57); c.e.restart (false);
        c.l.clear(); c.r.clear();
        c.run (96000, side.data(), 256);
        a.e.reset(); a.e.setParams (p); a.e.noteOn (57); a.e.restart (false); a.l.clear(); a.r.clear();
        a.run (96000, side.data(), 512);
        if (a.l != c.l || a.r != c.r) ++afterRestart;
    }
    CHECK (different == 0, "%d of 24 settings change with the block size", different);
    CHECK (afterRestart == 0, "%d of 24 settings are not the same after a restart", afterRestart);
    std::printf ("same again: 24 random settings bit for bit, at any block size and after a restart\n");
}

// The sound of a fixed performance as one number. The workflow compares it between Intel and Apple Silicon.
static void printFingerprint()
{
    std::mt19937 g (2026);
    std::uint64_t h = 1469598103934665603ull;
    for (int i = 0; i < 12; ++i)
    {
        Rig a (i == 0 ? Params() : randomParams (g));
        a.e.noteOn (55);
        a.seconds (5);
        for (const Audio* x : { &a.l, &a.r }) for (float v : *x) { std::uint32_t b; std::memcpy (&b, &v, 4); h = (h ^ b) * 1099511628211ull; }
    }
    std::printf ("fingerprint %016llx\n", (unsigned long long) h);
}

// ------------------------------------------------------------------------------------------------ loudness and safety

static void testLoudness()
{
    double level[3];
    for (int q = 0; q < 3; ++q) { Params p; p.quality = q; Rig g (p); g.seconds (20); level[q] = dB (rms (g.l, 48000)); CHECK (peakOf (g.l) < 0.708, "first load stays below the limiter (%g)", peakOf (g.l)); }
    CHECK (level[1] > -26 && level[1] < -17, "first load, no notes: %.1f dB", level[1]);
    CHECK (std::fabs (level[0] - level[1]) < 1.0 && std::fabs (level[2] - level[1]) < 1.0, "the same loudness at 2x, 4x, 8x: %.1f %.1f %.1f", level[0], level[1], level[2]);
    std::printf ("first load (no notes played): %.1f dB RMS at 4x, %.1f at 2x, %.1f at 8x\n", level[1], level[0], level[2]);
    // the 16 waves are about equally loud, and noise does not depend on Quality
    double lo = 99, hi = -99;
    for (int w = 0; w < kNumWaves; ++w) { Params p = plain(); p.wave = w; Rig g (p); g.seconds (1); const double v = dB (rms (g.l, 9600)); lo = std::min (lo, v); hi = std::max (hi, v); }
    CHECK (hi - lo < 9.0, "the waves lie within %.1f dB", hi - lo);
    double n[3];
    for (int q = 0; q < 3; ++q) { Params p = plain(); p.mix1 = 0; p.mixNoise = 1; p.quality = q; Rig g (p); g.seconds (2); n[q] = dB (rms (g.l, 9600)); }
    CHECK (std::fabs (n[0] - n[2]) < 0.5, "noise level at 2x and 8x: %.1f %.1f", n[0], n[2]);
}

static void testSafety()
{
    // everything at full, for a minute, at every Quality, with a full-scale side chain
    double top = 0;
    const Audio side = [] { Audio s (48000); std::mt19937 g (3); std::uniform_real_distribution<float> u (-1, 1); for (float& x : s) x = u (g); return s; }();
    for (int q = 0; q < 3; ++q)
        for (int jack = 0; jack < kNumJacks; ++jack)
        {
            Params p; p.quality = q; p.jack = jack; p.scGain = 24;
            p.mix1 = p.mix2 = p.mixPulse = p.mixXor = p.mixNoise = 1; p.cut = 0.8f; p.reso = 1; p.decay = 1; p.reverb = 0.5f; p.grit = 1; p.level = 1;
            p.cross1 = p.cross2 = p.rung1 = p.rung2 = p.fold = p.overtones = 1;
            Rig g (p);
            for (int s = 0; s < 8; ++s) g.run (48000, side.data());
            CHECK (finite (g.l) && finite (g.r), "everything at full stays a number (%d, %d)", q, jack);
            top = std::max ({ top, peakOf (g.l), peakOf (g.r) });
        }
    CHECK (top <= Engine::kCeiling + 1.0e-6, "never above the last limiter: %.4f", top);

    // wild automation of everything, at seven sample rates
    std::mt19937 g (77);
    double most = 0;
    for (double sr : { 22050.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        Rig a (Params(), sr);
        for (int i = 0; i < 160; ++i)
        {
            a.p = randomParams (g);
            if (i % 5 == 0) a.e.noteOn (30 + i % 60);
            if (i % 7 == 0) a.e.allNotesOff();
            if (i % 23 == 0) a.e.restart (i % 2 == 0);
            a.run (1 + (int) (g() % 3000), i % 2 ? side.data() : nullptr);
        }
        CHECK (finite (a.l) && finite (a.r), "wild automation at %.0f Hz stays a number", sr);
        most = std::max ({ most, peakOf (a.l), peakOf (a.r) });
    }
    CHECK (most <= Engine::kCeiling + 1.0e-6, "wild automation: never above %.4f", most);
    std::printf ("safety: highest sample %.4f with everything at full, %.4f in wild automation (limit %.3f)\n", top, most, (double) Engine::kCeiling);

    // it never falls silent by itself, and leaves no offset
    int silent = 0; double offset = 0;
    for (int i = 0; i < 30; ++i)
    {
        Params p = randomParams (g, false); p.play = 0; p.level = 0.5f; p.jack = 0; p.mix1 = std::max (0.3f, p.mix1); p.cut = std::max (0.4f, p.cut);
        p.pitch1 = m::clamp (p.pitch1, 30, 90); p.cross1 *= 0.5f; p.rung1 *= 0.5f;
        Rig a (p); a.seconds (4);
        if (rms (a.l, 96000) < 0.002) ++silent;
        double mean = 0; for (size_t k = 96000; k < a.l.size(); ++k) mean += a.l[k];
        offset = std::max (offset, std::fabs (mean / (double) (a.l.size() - 96000)));
    }
    CHECK (silent == 0, "%d of 30 random drones are silent", silent);
    CHECK (offset < 0.01, "offset %.4f", offset);
}

static void testReverb()
{
    auto tail = [] (float decay, int seconds)
    {
        Params p = plain(); p.wave = 5; p.reverb = 1; p.decay = decay;
        Rig g (p); g.seconds (6); g.p.mix1 = 0; g.seconds (seconds);
        std::vector<double> v;
        for (int s = 6; s < 6 + seconds; ++s) v.push_back (dB (rms (g.l, (size_t) s * 48000, (size_t) (s + 1) * 48000)));
        return v;
    };
    const auto s = tail (0.2f, 12), l = tail (0.8f, 12), e = tail (1.0f, 300);
    CHECK (s[8] < -75 && l[8] > s[8] + 20 && l[8] < l[1] - 5, "short and long tails: %.0f, %.0f dB after 8 s", s[8], l[8]);
    double lo = 0, hi = -200;
    for (size_t i = 20; i < e.size(); ++i) { lo = std::min (lo, e[i]); hi = std::max (hi, e[i]); }
    CHECK (hi - lo < 4.0 && lo > -45 && hi < -12, "endless: between %.1f and %.1f dB for five minutes", lo, hi);
    float before = 0;
    for (int i = 0; i < 96; ++i) { const float x = Reverb::seconds ((float) i * 0.01f); CHECK (x > before, "Decay rises all the way (%d)", i); before = x; }
    CHECK (Reverb::seconds (0.96f) < 0, "the top is for ever");
    std::printf ("reverb: endless holds between %.1f and %.1f dB for five minutes\n", lo, hi);
}

// ------------------------------------------------------------------------------------------------ side chain

static void testSideChain()
{
    Audio side (96000);
    for (size_t i = 0; i < side.size(); ++i) side[i] = 0.8f * (float) std::sin (2.0 * 3.14159265 * 7.0 * (double) i / 48000.0) + 0.05f * (float) std::sin (0.2 * (double) i);
    Params p; p.jack = JackOff;
    Rig none (p), ignored (p);
    none.run (96000); ignored.run (96000, side.data());
    CHECK (none.l == ignored.l, "plugged into nothing, the side chain is ignored");
    for (int j = 1; j < kNumJacks; ++j)
    {
        p.jack = j;
        Rig a (p), b (p);
        a.run (96000); b.run (96000, side.data());
        double d = 0; for (size_t i = 24000; i < a.l.size(); ++i) d += std::fabs (a.l[i] - b.l[i]);
        CHECK (d / 72000.0 > 0.003, "side chain into jack %d changes the sound (%g)", j, d / 72000.0);
        if (j == JackClock) CHECK (std::abs ((int) b.e.stepCount() - 14) <= 1, "clocked by the side chain: %u steps in 2 s (14)", b.e.stepCount());
        CHECK (b.e.takeSidechainPeak() > 0.5f, "its lamp");
    }
    std::printf ("side chain: all 7 jacks work, Off ignores it\n");
}

// ------------------------------------------------------------------------------------------------ clean

// Energy that belongs to no harmonic of the note, in dB below the whole (Goertzel over the harmonics).
static double dirt (Params p, double hz, double sr)
{
    Rig g (p, sr); g.seconds (0.3); g.l.clear(); g.r.clear();
    const int n = (int) sr; g.run (n);
    Audio x = g.l; double total = 0, gain = 0;
    std::vector<double> w ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double a = 2.0 * 3.14159265358979 * (i + 0.5) / n;
        w[(size_t) i] = 0.35875 - 0.48829 * std::cos (a) + 0.14128 * std::cos (2 * a) - 0.01168 * std::cos (3 * a);
        gain += w[(size_t) i] * w[(size_t) i];
    }
    std::vector<double> y ((size_t) n);
    for (int i = 0; i < n; ++i) { y[(size_t) i] = x[(size_t) i] * w[(size_t) i]; total += y[(size_t) i] * y[(size_t) i]; }
    for (int h = 1; h * hz < 0.5 * sr - 10; ++h)
        for (int off = -4; off <= 4; ++off)
        {
            const double f = std::floor (h * hz * n / sr + 0.5) + off, c = 2 * std::cos (2 * 3.14159265358979 * f / n);
            double a = 0, b = 0;
            for (int i = 0; i < n; ++i) { const double t = y[(size_t) i] + c * a - b; b = a; a = t; }
            total -= 2.0 * (a * a + b * b - c * a * b) / n;
        }
    return 10.0 * std::log10 (std::max (1.0e-12, total) / (gain * 0.01));
}

static void testAliasing()
{
    const char* names[3] = { "2x", "4x", "8x" };
    double last = 0;
    for (int q = 0; q < 3; ++q)
    {
        Params saw = plain(); saw.wave = 5; saw.quality = q; saw.pitch1 = 69.0f + 12.0f * (float) std::log2 (2637.0 / 440.0);
        Params fold = plain(); fold.mix1 = 0; fold.mix2 = 0.7f; fold.fold = 0.6f; fold.overtones = 0.5f; fold.quality = q; fold.pitch2 = 69.0f + 12.0f * (float) std::log2 (1319.0 / 440.0);
        Params grit = plain(); grit.grit = 0.7f; grit.quality = q; grit.pitch1 = saw.pitch1;
        const double a = dirt (saw, 2637, 48000), b = dirt (fold, 1319, 48000), c = dirt (grit, 2637, 48000);
        std::printf ("aliasing at %s: saw %.0f dB, fold %.0f dB, grit %.0f dB\n", names[q], a, b, c);
        if (q == 1) CHECK (a < -55 && b < -45 && c < -45, "clean at 4x: %.0f %.0f %.0f", a, b, c);
        last = b;
    }
    CHECK (last < -50, "cleaner still at 8x");
}

// The largest bend in the waveform (second difference): a click stands far above it.
static double sharpest (const Audio& a, size_t from) { double m = 0; for (size_t i = from + 2; i < a.size(); ++i) m = std::max (m, (double) std::fabs (a[i] - 2 * a[i - 1] + a[i - 2])); return m; }

static void testClicks()
{
    struct Move { const char* name; std::function<void (Params&, bool)> set; };
    const std::vector<Move> moves = {
        { "wave", [] (Params& p, bool b) { p.wave = b ? 9 : 0; } }, { "xfade", [] (Params& p, bool b) { p.xfade = b ? 1.0f : 0.0f; } },
        { "level 1", [] (Params& p, bool b) { p.mix1 = b ? 0.0f : 0.7f; } }, { "osc 2 level", [] (Params& p, bool b) { p.mix2 = b ? 0.7f : 0.0f; } },
        { "cut", [] (Params& p, bool b) { p.cut = b ? 0.3f : 1.0f; } }, { "reso", [] (Params& p, bool b) { p.reso = b ? 0.8f : 0.0f; } },
        { "reverb", [] (Params& p, bool b) { p.reverb = b ? 1.0f : 0.0f; } }, { "decay", [] (Params& p, bool b) { p.reverb = 0.5f; p.decay = b ? 1.0f : 0.1f; } },
        { "grit", [] (Params& p, bool b) { p.grit = b ? 0.25f : 0.0f; } }, { "level", [] (Params& p, bool b) { p.level = b ? 0.0f : 0.5f; } },
        { "quality", [] (Params& p, bool b) { p.quality = b ? 2 : 0; } }, { "play mode", [] (Params& p, bool b) { p.play = b ? 1 : 0; p.attack = 0.2f; } },
        { "filter jack", [] (Params& p, bool b) { p.jack = b ? JackFilterIn : JackOff; } }, { "reverb jack", [] (Params& p, bool b) { p.jack = b ? JackReverbIn : JackOff; } } };
    double worst = 0; const char* which = "";
    for (const auto& mv : moves)
    {
        Params p = plain(); p.pitch1 = 57; p.pitch2 = 64; p.wave = 0;
        double steady = 0;
        for (bool b : { false, true }) { Params s = p; mv.set (s, b); Rig g (s); g.seconds (2); steady = std::max (steady, sharpest (g.l, 48000)); }
        mv.set (p, false);
        Rig g (p); g.seconds (1);
        for (int i = 0; i < 30; ++i) { mv.set (g.p, i % 2 == 0); g.run (3001); }
        const double s = sharpest (g.l, 40000), over = s / std::max (steady, 1.0e-4);
        if (over > worst) { worst = over; which = mv.name; }
        CHECK (s < 4.0 * steady + 0.0025, "%s thrown to and fro: sharpest %.5f, steady %.5f", mv.name, s, steady);
    }
    // restart while playing: the old sound dies away instead of being cut
    Params p = plain(); p.pitch1 = 45;
    Rig g (p); g.seconds (1); const double steady = sharpest (g.l, 20000);
    for (int i = 0; i < 12; ++i) { g.e.restart (true); g.run (7013); }
    CHECK (sharpest (g.l, 40000) < 4.0 * steady + 0.004, "restart: sharpest %.5f, steady %.5f", sharpest (g.l, 40000), steady);
    std::printf ("clicks: 14 knobs and switches thrown while playing, worst %.1f times the steady sound (%s)\n", worst, which);
}

// ------------------------------------------------------------------------------------------------ the old sound

// One performance with controls, notes, transport and side chain all moving, on either engine: the one of today or the frozen copy
// of 0.1.0 (engine/tests/reference/v010, never edited).
template <class E, class P>
static Audio perform (unsigned seed, double sr)
{
    static_assert (sizeof (P) == sizeof (Params), "the settings are those of 0.1.0");
    auto take = [] (const Params& p) { P q; std::memcpy (static_cast<void*> (&q), &p, sizeof (P)); return q; };
    std::mt19937 g (seed);
    auto e = std::make_unique<E>();
    Params p = seed % 10 == 0 ? Params() : randomParams (g);
    e->setParams (take (p)); e->prepare (sr);
    Audio out, l (3000), r (3000), side (3000);
    double quarters = 0; bool playing = false;
    for (int i = 0; i < 60; ++i)
    {
        if (g() % 6 == 0) p = randomParams (g);
        if (g() % 4 == 0) { playing = ! playing; if (playing) e->restart (g() % 2 == 0); }
        if (g() % 3 == 0) e->noteOn (30 + (int) (g() % 60));
        if (g() % 5 == 0) e->noteOff (30 + (int) (g() % 60));
        if (g() % 9 == 0) e->allNotesOff();
        if (g() % 7 == 0) e->pitchBend (-2.0f + (float) (g() % 400) * 0.01f);
        const int n = 1 + (int) (g() % 3000);
        for (int k = 0; k < n; ++k) side[(size_t) k] = (float) (g() % 2000) * 0.001f - 1.0f;
        e->setParams (take (p));
        e->setTransport (playing, 97.0, quarters, 4.0);
        float* o[2] = { l.data(), r.data() };
        e->process (o, 2, n, i % 3 != 0 ? side.data() : nullptr);
        if (playing) quarters += n * 97.0 / 60.0 / sr;
        out.insert (out.end(), l.begin(), l.begin() + n);
        out.insert (out.end(), r.begin(), r.begin() + n);
    }
    return out;
}

static void testOldSound()
{
    constexpr int kRuns = 90;
    int different = 0, quiet = 0; size_t samples = 0;
    for (unsigned i = 0; i < kRuns; ++i)
    {
        const double sr = i % 3 == 0 ? 44100.0 : (i % 3 == 1 ? 48000.0 : 96000.0);
        const Audio a = perform<Engine, Params> (i, sr), b = perform<colin010::Engine, colin010::Params> (i, sr);
        samples += a.size();
        if (a.size() != b.size() || std::memcmp (a.data(), b.data(), a.size() * sizeof (float)) != 0) ++different;
        if (peakOf (a) < 1.0e-4) ++quiet;
    }
    CHECK (different == 0, "%d of %d performances differ from 0.1.0", different, kRuns);
    CHECK (quiet < kRuns / 5, "%d performances are silent", quiet);
    std::printf ("old sound: %d performances (%.1f million samples) on the frozen 0.1.0 engine: %d differ\n", kRuns, (double) samples * 1.0e-6, different);
}

// ------------------------------------------------------------------------------------------------ presets

// Loudness as in ITU-R BS.1770 (LUFS): two filters, blocks of 0.4 s, quiet blocks left out.
static double loudness (const Audio& l, const Audio& r, double sr)
{
    struct Biquad { double b0, b1, b2, a1, a2; };
    const double pi = 3.14159265358979323846;
    auto shelf = [&] { const double K = std::tan (pi * 1681.974450955533 / sr), Q = 0.7071752369554196, Vh = std::pow (10.0, 3.999843853973347 / 20.0), Vb = std::pow (Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
        return Biquad { (Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0 }; }();
    auto high = [&] { const double K = std::tan (pi * 38.13547087602444 / sr), Q = 0.5003270373238773, a0 = 1 + K / Q + K * K;
        return Biquad { 1, -2, 1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0 }; }();
    const size_t hop = (size_t) (0.1 * sr);
    std::vector<double> parts (l.size() / hop, 0.0);
    for (const Audio* x : { &l, &r })
    {
        double s[4] = {};
        for (size_t i = 0; i < parts.size() * hop; ++i)
        {
            double v = (*x)[i], y = shelf.b0 * v + s[0];
            s[0] = shelf.b1 * v - shelf.a1 * y + s[1]; s[1] = shelf.b2 * v - shelf.a2 * y;
            v = y; y = high.b0 * v + s[2];
            s[2] = high.b1 * v - high.a1 * y + s[3]; s[3] = high.b2 * v - high.a2 * y;
            parts[i / hop] += y * y / (double) hop;
        }
    }
    auto lufs = [] (double p) { return -0.691 + 10.0 * std::log10 (p + 1.0e-12); };
    std::vector<double> blocks;
    for (size_t i = 0; i + 4 <= parts.size(); ++i) blocks.push_back (0.25 * (parts[i] + parts[i + 1] + parts[i + 2] + parts[i + 3]));
    auto mean = [&] (double above) { double a = 0; int n = 0; for (double b : blocks) if (lufs (b) > above) { a += b; ++n; } return n > 0 ? a / n : 0.0; };
    return lufs (mean (lufs (mean (-70.0)) - 10.0));
}

struct Heard { Audio l, r; std::vector<int> steps; double lufs = 0; };

// A preset played the way it is meant to be: by itself, by a slow line of notes, or with hits in the side chain. Tempo 100.
static Heard hear (int index, double seconds, double sr = 48000.0, int quality = 1)
{
    Params keep; keep.quality = quality;
    const Params p = presets::get (index, keep);
    const int how = presets::kInfo[index].playedBy;
    Rig g (p, sr);
    Heard h;
    static const int line[] = { 60, 63, 67, 65, 62, 58, 60, 55 };
    const int block = 64, total = (int) (seconds * sr);
    Audio side ((size_t) block);
    int beat = -1;
    for (int at = 0; at + block <= total; at += block)
    {
        const double quarters = at * 100.0 / 60.0 / sr;
        g.e.setTransport (true, 100.0, quarters, 4.0);
        if (how == presets::PlayedByNotes && (int) (quarters / 2) != beat)
        {
            const int before = beat; beat = (int) (quarters / 2);
            g.e.noteOn (line[beat % 8]);
            if (before >= 0) g.e.noteOff (line[before % 8]);
        }
        for (int i = 0; i < block; ++i)          // a drum of 90 Hz, six hits a second
        {
            const double t = std::fmod ((at + i) / sr, 1.0 / 6.0);
            side[(size_t) i] = 0.6f * (float) (std::exp (-t * 30.0) * std::sin (2.0 * 3.14159265 * 90.0 * t));
        }
        const unsigned was = g.e.stepCount();
        g.run (block, how == presets::PlayedBySideChain ? side.data() : nullptr, block);
        for (unsigned n = was; n < g.e.stepCount(); ++n) h.steps.push_back (g.e.stepAt (n));
    }
    h.l.swap (g.l); h.r.swap (g.r);
    h.lufs = loudness (h.l, h.r, sr);
    return h;
}

static void testPresets()
{
    using namespace presets;
    CHECK (kNumPresets == 21, "%d presets", kNumPresets);
    const Params init, zero = get (0);
    CHECK (std::memcmp (&init.pitch1, &zero.pitch1, sizeof (float) * 2) == 0 && init.wave == zero.wave && init.level == zero.level && init.decay == zero.decay, "the first is the first-load sound");
    const double want = hear (0, 40).lufs;
    double worst = 0, worstElsewhere = 0, top = 0; const char* which = "";
    int others = 0;
    for (int i = 0; i < kNumPresets; ++i)
    {
        const Info& info = kInfo[i];
        for (int j = 0; j < i; ++j) CHECK (std::string (info.name) != kInfo[j].name, "two presets called %s", info.name);
        if (info.with[0] != 0) ++others;
        Params keep; keep.restart = false; keep.quality = 2;
        const Params p = get (i, keep);
        CHECK (! p.restart && p.quality == 2, "%s leaves Restart with Play and Quality alone", info.name);
        CHECK (p.keys1 == (info.playedBy == PlayedByNotes) && (p.jack == JackClock) == (info.playedBy == PlayedBySideChain) && (p.jack == JackOff || p.jack == JackClock), "%s: what plays it", info.name);

        const Heard h = hear (i, 40);
        CHECK (finite (h.l) && finite (h.r), "%s stays a number", info.name);
        const double off = std::fabs (h.lufs - want), peak = std::max (peakOf (h.l), peakOf (h.r));
        if (off > worst) { worst = off; which = info.name; }
        top = std::max (top, peak);
        CHECK (off < 1.0, "%s: %.1f LUFS, Init %.1f", info.name, h.lufs, want);
        CHECK (peak < 0.708, "%s stays below the last limiter (%.2f)", info.name, peak);
        bool moves = false; for (int s : h.steps) moves = moves || s != h.steps.front();
        CHECK (h.steps.size() > 40 && moves, "%s: the rungler runs (%d steps)", info.name, (int) h.steps.size());
        // the same sound again, whatever was played before
        const Heard again = hear (i, 3);
        CHECK (std::equal (again.l.begin(), again.l.end(), h.l.begin()), "%s is the same again", info.name);
        // at another sample rate and Quality
        for (const auto& [sr, q] : { std::pair<double, int> { 44100.0, 2 }, { 96000.0, 0 } })
        {
            const double d = std::fabs (hear (i, 20, sr, q).lufs - hear (i, 20).lufs);
            worstElsewhere = std::max (worstElsewhere, d);
            CHECK (d < 1.5, "%s at %.0f Hz, Quality %d: %.1f dB off", info.name, sr, q, d);
        }
        // the loops go round exactly
        const int round = p.offset <= -1.0f ? 8 : (p.offset >= 1.0f ? 16 : 0);
        if (round > 0)
        {
            int wrong = 0;
            for (size_t k = (size_t) round; k < h.steps.size(); ++k) if (h.steps[k] != h.steps[k - (size_t) round]) ++wrong;
            CHECK (wrong == 0, "%s: a loop of %d steps (%d wrong)", info.name, round, wrong);
        }
        if (std::string (info.name) == "Wearing Thin")
        {
            int changed = 0;
            for (size_t k = 8; k < h.steps.size(); ++k) if (h.steps[k] != h.steps[k - 8]) ++changed;
            CHECK (changed > 0 && changed < (int) h.steps.size() / 2, "%s: %d of %d steps differ from the round before", info.name, changed, (int) h.steps.size());
        }
        if (info.playedBy == PlayedByNotes && p.play == PlayNotes)
        {
            Rig g (p); g.seconds (1);
            CHECK (peakOf (g.l) < 1.0e-3, "%s waits for a note", info.name);
        }
    }
    CHECK (others >= 4, "%d presets for other plugins", others);
    // from one to the next while playing: no louder than either, no click far above the sharpest of the presets
    double steady = 0;
    for (int i = 0; i < kNumPresets; ++i) { Rig g (get (i)); g.e.noteOn (60); g.seconds (1.5); steady = std::max (steady, sharpest (g.l, 0)); }
    Rig g (get (0)); g.e.noteOn (60); g.seconds (1);
    for (int i = 0; i < 3 * kNumPresets; ++i) { g.p = get ((i * 8) % kNumPresets); g.e.setParams (g.p); g.e.restart (true); g.run (9001); }
    CHECK (sharpest (g.l, 0) < 1.5 * steady + 0.02 && peakOf (g.l) < 0.75, "changing presets: sharpest %.3f (steady %.3f), peak %.2f", sharpest (g.l, 0), steady, peakOf (g.l));
    std::printf ("presets: %d, loudness within %.2f dB of Init (%s), within %.2f dB of that at other rates and Qualities, highest peak %.2f; the loops repeat exactly\n",
                 kNumPresets, worst, which, worstElsewhere, top);
}

// ------------------------------------------------------------------------------------------------ CPU

static double cpu (const Params& p)
{
    Rig g (p);
    std::vector<float> l (512), r (512), s (512, 0.3f);
    float* o[2] = { l.data(), r.data() };
    for (int i = 0; i < 50; ++i) g.e.process (o, 2, 512, s.data());
    double best = 1.0e9;
    for (int k = 0; k < 3; ++k)                       // the best of three: other work on the machine must not fail a build
    {
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 280; ++i) { g.e.setParams (p); g.e.process (o, 2, 512, s.data()); }
        best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (280.0 * 512.0 / 48000.0) * 100.0);
    }
    return best;
}

static void testCpu()
{
    Params busy;
    busy.cross1 = busy.cross2 = busy.lfo1 = busy.lfo2 = busy.rung1 = busy.rung2 = 0.6f; busy.fold = 0.8f; busy.overtones = 1; busy.xfade = 0.5f;
    busy.mix1 = busy.mix2 = busy.mixPulse = busy.mixXor = busy.mixNoise = 0.6f; busy.reso = 0.9f; busy.rungFilter = busy.lfoFilter = 0.6f;
    busy.reverb = 0.5f; busy.decay = 1; busy.grit = 0.6f; busy.jack = JackFilterCv; busy.pitch2 = 60;
    const double limit[3] = { 8.0, 13.0, 24.0 };
    for (int q = 0; q < 3; ++q)
    {
        busy.quality = q; Params first; first.quality = q;
        const double b = cpu (busy), f = cpu (first);
        std::printf ("cpu at %dx (%% of one core, 48 kHz): heaviest %.1f (limit %.0f), first load %.1f\n", Engine::factorFor (q), b, limit[q], f);
        CHECK (b < limit[q], "CPU at %dx: %.1f%% (limit %.0f%%)", Engine::factorFor (q), b, limit[q]);
    }
}

int main (int argc, char** argv)
{
    if (argc > 1 && std::string (argv[1]) == "--fingerprint") { printFingerprint(); return 0; }
    testPitch();
    testRungler();
    testLfoSync();
    testRepeatable();
    testLoudness();
    testSafety();
    testReverb();
    testSideChain();
    testAliasing();
    testClicks();
    testOldSound();
    testPresets();
    testCpu();
    printFingerprint();
    std::printf ("engine tests: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
