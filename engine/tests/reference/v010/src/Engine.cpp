#include "colin010/Engine.h"

#include <algorithm>

namespace colin010
{
namespace
{
    constexpr float kMixScale = 0.45f;
    constexpr float kOutScale = 0.24f;                       // the first-load sound at Level 0 dB sits near -20 LUFS
    constexpr float kSings = 0.9f;                           // Reso where the filter starts to sing
    constexpr float kTopHz = 16000.0f, kLowHz = 0.01f;
    inline float square (float x) { return x * x; }
    inline int whichFor (int f) { return f == 2 ? 0 : (f == 4 ? 1 : 2); }
}

Engine::Engine() : tables (Tables::get())
{
    for (auto& h : history) h.store (0, std::memory_order_relaxed);
}

double Engine::lengthQuarters (int length, double perBar)
{
    const auto& l = kLengths[m::clampInt (length, 0, kNumLengths - 1)];
    return l.bars > 0.0 ? l.bars * perBar : l.quarters;
}

void Engine::targets (float* t) const
{
    const Params& p = params;
    t[kPitch1] = p.pitch1; t[kFine1] = p.fine1; t[kXfade] = p.xfade; t[kCross1] = p.cross1; t[kLfo1] = p.lfo1; t[kRung1] = p.rung1;
    t[kPitch2] = p.pitch2; t[kFine2] = p.fine2; t[kFold] = p.fold; t[kOver] = p.overtones; t[kCross2] = p.cross2;
    t[kLfo2] = p.lfo2; t[kRung2] = p.rung2; t[kOffset] = p.offset;
    t[kMix1] = p.mix1; t[kPulse] = p.mixPulse; t[kXor] = p.mixXor; t[kNoise] = p.mixNoise; t[kMix2] = p.mix2;
    t[kCut] = p.cut; t[kReso] = p.reso; t[kRungF] = p.rungFilter; t[kLfoF] = p.lfoFilter;
    t[kScGain] = m::exp2 (p.scGain * 0.166096405f);
    t[kDecay] = p.decay; t[kReverb] = p.reverb; t[kGrit] = p.grit; t[kLevel] = levelGain (p.level); t[kBend] = bend;
    t[kKeys1] = p.keys1 ? 1.0f : 0.0f; t[kKeys2] = p.keys2 ? 1.0f : 0.0f;
}

void Engine::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    delay = Lowpass::delayFor (sr);
    for (int i = 0; i < 3; ++i)
    {
        lowpass[i].design (sr, 2 << i);
        downVoice[i].prepare (lowpass[i]);
        for (int c = 0; c < 2; ++c) { upGrit[i][c].prepare (lowpass[i]); downGrit[i][c].prepare (lowpass[i]); }
    }
    knobCoef = m::onePole (0.015, sr);
    waveStep = (float) (1.0 / (0.006 * sr));
    qStep = (float) (1.0 / (0.004 * sr));
    fadeStep = (float) (1.0 / (0.002 * sr));
    ghostCoef = 1.0f - m::onePole (0.002, sr);
    dcCoef = 1.0f - m::onePole (1.0 / (2.0 * m::kPi * 8.0), sr);
    reverb.prepare (sr);
    reset();
}

void Engine::setFactor (int f)
{
    factor = f;
    which = whichFor (f);
    osRate = sr * (double) f;
    lfoCoef = m::onePole (0.0015, osRate);
    rungCoef = m::onePole (0.00025, osRate);
    downVoice[which].reset();
    for (int c = 0; c < 2; ++c) { upGrit[which][c].reset(); downGrit[which][c].reset(); }
}

void Engine::start()
{
    setFactor (factorFor (params.quality));
    float t[kNumKnobs];
    targets (t);
    for (int i = 0; i < kNumKnobs; ++i) k[i].v = t[i];
    for (int i = 0; i < kNumJacks; ++i) plugged[i].v = i == params.jack && i != JackOff ? 1.0f : 0.0f;
    phase1 = 0.0; phase2 = 0.37;
    last1 = last2 = 0.0f;
    waveNow = waveBefore = m::clampInt (params.wave, 0, kNumWaves - 1);
    waveFade = 1.0f;
    folder.reset();
    pulseLevel = xorLevel = 1.0f; pulseDiff = 0.0f;
    pulseBlep.reset (1.0f); xorBlep.reset (1.0f);
    noise.s = 0x9E3779B9u; noiseNow = 0.0f;
    lfoRandom.s = 0x2545F491u;
    lfoPhase = 0.0; lfoSmooth = 0.0f;
    lfoHeld = 0.0f; lfoNext = lfoRandom.both();
    reg = 0xB1u;
    rung = rungSmooth = (float) ((reg >> 5) & 7u) / 3.5f - 1.0f;
    for (float& s : sc) s = 0.0f;
    scHigh = false;
    filter.reset();
    dcIn = dcOut = 0.0f;
    gate = params.play == PlayDrone ? 1.0f : 0.0f;
    if (! held) { note = kKnobNote; played = false; }           // nothing is left over from earlier notes
    glideAt = (double) note;
    reverb.reset();
    shownDecay = -1.0f;
    for (int c = 0; c < 2; ++c) gDcIn[c] = gDcOut[c] = 0.0f;
    fadeIn = 0.0f;
    qGain = 1.0f; qHold = 0;
    steps.store (0, std::memory_order_release);
    shownBits.store ((int) reg, std::memory_order_relaxed);
}

void Engine::reset()
{
    stackSize = 0; held = false; played = false; note = kKnobNote;
    start();
    for (int c = 0; c < 2; ++c) lastOut[c] = ghost[c] = 0.0f;
}

void Engine::restart (bool smooth)
{
    start();
    for (int c = 0; c < 2; ++c) ghost[c] = smooth ? lastOut[c] : 0.0f;
}

// ------------------------------------------------------------------------------------------------ notes

void Engine::noteOn (int n)
{
    n = m::clampInt (n, 0, 127);
    int w = 0;
    for (int i = 0; i < stackSize; ++i) if (stack[i] != n) stack[w++] = stack[i];
    stackSize = w;
    stack[stackSize++] = n;
    note = n;
    held = true;
    if (! played) { glideAt = (double) n; played = true; }       // the first note does not slide
}

void Engine::noteOff (int n)
{
    int w = 0;
    for (int i = 0; i < stackSize; ++i) if (stack[i] != n) stack[w++] = stack[i];
    stackSize = w;
    held = stackSize > 0;
    if (held) note = stack[stackSize - 1];                        // back to the note still held; the last one stays
}

void Engine::allNotesOff() { stackSize = 0; held = false; }

// ------------------------------------------------------------------------------------------------ LFO

void Engine::setTransport (bool playing, double bpm, double quarters, double perBar)
{
    if (bpm > 1.0 && bpm < 2000.0) tempo = bpm;
    if (perBar > 0.0) barQuarters = perBar;
    if (! params.lfoSync || ! playing) return;
    // Synced and playing: the LFO is where Logic's position says. It normally is already; it is only moved when Logic
    // has jumped (a cycle, a new place) or the tempo has changed, so block sizes make no difference.
    const double cycles = quarters / lengthQuarters (params.lfoLength, barQuarters);
    const double want = cycles - std::floor (cycles);
    double off = want - lfoPhase;
    off -= std::floor (off + 0.5);
    if (std::fabs (off) > 1.0e-3) lfoPhase = want;
}

float Engine::lfoShape (int wave, float p) const
{
    switch (wave)
    {
        case LfoSine:         return 1.14f * tables.sine (p);
        case LfoTri:          return 4.0f * std::fabs (p - 0.5f) - 1.0f;
        case LfoRampUp:       return 2.0f * p - 1.0f;
        case LfoRampDown:     return 1.0f - 2.0f * p;
        case LfoSquare:       return p < 0.5f ? 1.0f : -1.0f;
        case LfoRandomSteps:  return lfoHeld;
        default:              return lfoHeld + (lfoNext - lfoHeld) * p * p * (3.0f - 2.0f * p);
    }
}

// ------------------------------------------------------------------------------------------------ rungler

void Engine::newStep (bool data)
{
    const bool last = (reg >> 7) & 1u;
    const bool in = params.hold ? last : (data != last);
    reg = ((reg << 1) | (in ? 1u : 0u)) & 255u;
    const int step = (int) ((reg >> 5) & 7u);
    rung = (float) step * (1.0f / 3.5f) - 1.0f;
    const unsigned n = steps.load (std::memory_order_relaxed);
    history[n % kHistory].store (step, std::memory_order_relaxed);
    steps.store (n + 1, std::memory_order_release);
}

// ------------------------------------------------------------------------------------------------ audio

void Engine::process (float* const* out, int numChannels, int numSamples, const float* sidechain)
{
    float t[kNumKnobs];
    targets (t);

    const int wantFactor = factorFor (params.quality);
    const bool notes = params.play == PlayNotes;
    const float attack = m::onePole ((double) knobTime (params.attack) * 0.35, sr);
    const float release = m::onePole ((double) knobTime (params.release) * 0.25, sr);
    const double glide = params.glide > 0.0f ? (double) m::onePole ((double) glideTime (params.glide) * 0.2, sr) : 1.0;
    const double lfoHz = params.lfoSync ? tempo / 60.0 / lengthQuarters (params.lfoLength, barQuarters) : (double) params.lfoRate;
    const int wantWave = m::clampInt (params.wave, 0, kNumWaves - 1);
    float peak = 0.0f, scTop = 0.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        for (int i = 0; i < kNumKnobs; ++i) k[i].next (t[i], knobCoef);
        for (int i = 1; i < kNumJacks; ++i) plugged[i].next (i == params.jack ? 1.0f : 0.0f, knobCoef * 2.5f);
        if (waveFade < 1.0f) waveFade = std::min (1.0f, waveFade + waveStep);
        else if (wantWave != waveNow) { waveBefore = waveNow; waveNow = wantWave; waveFade = 0.0f; }

        // notes
        glideAt += glide * ((double) note - glideAt);
        if (std::fabs ((double) note - glideAt) < 1.0e-4) glideAt = (double) note;
        const float keys = (float) glideAt - (float) kKnobNote + k[kBend].v;

        // the side chain, as a voltage of about -1..+1
        sc[0] = sc[1]; sc[1] = sc[2]; sc[2] = sc[3];
        const float scNow = sidechain != nullptr ? sidechain[n] * k[kScGain].v : 0.0f;
        sc[3] = m::limit (scNow, 1.5f, 3.0f);
        scTop = std::max (scTop, std::fabs (sc[3]));
        const float c0 = sc[1], c1 = 0.5f * (sc[2] - sc[0]), c2 = sc[0] - 2.5f * sc[1] + 2.0f * sc[2] - 0.5f * sc[3],
                    c3 = 0.5f * (sc[3] - sc[0]) + 1.5f * (sc[1] - sc[2]);

        // everything that is the same for all oversampled samples of this one
        const float base1 = (k[kPitch1].v + k[kFine1].v + keys * k[kKeys1].v - 69.0f) * (1.0f / 12.0f);
        const float base2 = (k[kPitch2].v + k[kFine2].v + keys * k[kKeys2].v - 69.0f) * (1.0f / 12.0f);
        const float cross1 = kCrossOctaves * square (k[kCross1].v), cross2 = kCrossOctaves * square (k[kCross2].v);
        const float lfo1 = kLfoOctaves * square (k[kLfo1].v), lfo2 = kLfoOctaves * square (k[kLfo2].v);
        const float rung1 = kRungOctaves * square (k[kRung1].v), rung2 = kRungOctaves * square (k[kRung2].v);
        const float lfoF = kLfoFilterOctaves * square (k[kLfoF].v), rungF = kRungFilterOctaves * square (k[kRungF].v);
        const float foldGain = Tables::foldGain (k[kFold].v);
        const auto over = Tables::overtones (k[kOver].v);
        const float share = 0.5f + 0.5f * k[kOffset].v;
        const float cut = cutoffHz (k[kCut].v), reso = (2.0f / kSings) * k[kReso].v;
        const float cv1 = plugged[JackOsc1Cv].v, cv2 = plugged[JackOsc2Cv].v, cvF = kCvFilterOctaves * plugged[JackFilterCv].v;
        const float inF = plugged[JackFilterIn].v;
        const bool scData = plugged[JackData].v > 0.5f, scClock = plugged[JackClock].v > 0.5f;
        const float noiseBefore = noiseNow;
        noiseNow = noise.both();
        const float per = 1.0f / (float) factor;
        const double lfoInc = std::min (0.45, lfoHz / osRate);

        float buf[kMaxFactor];
        for (int i = 0; i < factor; ++i)
        {
            const float at = (float) (i + 1) * per;
            const float jack = c0 + at * (c1 + at * (c2 + at * c3));

            // 1. LFO
            bool lfoTick = false;
            float lfoLate = 0.0f;
            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0)
            {
                lfoPhase -= 1.0;
                lfoTick = true;
                lfoLate = (float) (lfoPhase / lfoInc);
                lfoHeld = lfoNext;
                lfoNext = lfoRandom.both();
            }
            lfoSmooth += lfoCoef * (lfoShape (params.lfoWave, (float) lfoPhase) - lfoSmooth);

            // 2. oscillators
            const float from2 = last2 + cv1 * (jack - last2), from1 = last1 + cv2 * (jack - last1);
            const float hz1 = m::clamp (440.0f * m::exp2 (base1 + cross1 * from2 + lfo1 * lfoSmooth + rung1 * rungSmooth), kLowHz, kTopHz);
            const float hz2 = m::clamp (440.0f * m::exp2 (base2 + cross2 * from1 + lfo2 * lfoSmooth + rung2 * rungSmooth), kLowHz, kTopHz);
            const double inc1 = (double) hz1 / osRate, inc2 = (double) hz2 / osRate;
            phase1 += inc1;
            if (phase1 >= 1.0) phase1 -= 1.0;
            phase2 += inc2;
            const bool tick2 = phase2 >= 1.0;
            if (tick2) phase2 -= 1.0;
            const float p1 = std::min (0.99999994f, (float) phase1), p2 = std::min (0.99999994f, (float) phase2);
            const int copy = Tables::copyFor ((float) inc1);
            float o1 = tables.wave1 (waveNow, k[kXfade].v, copy, p1);
            if (waveFade < 1.0f)
            {
                const float w = tables.wave1 (waveBefore, k[kXfade].v, copy, p1);
                o1 = w + waveFade * (o1 - w);
            }
            const float o2 = folder.next ((double) (foldGain * tables.wave2 (over, p2)));
            last1 = o1; last2 = o2;

            // 3. rungler
            const bool data = scData ? jack > 1.5f * (1.0f - 2.0f * share) + 1.0e-4f : p1 < share;
            bool jackTick = false;
            if (scHigh) { if (jack < 0.05f) scHigh = false; }
            else if (jack > 0.2f) { scHigh = true; jackTick = true; }
            const bool tick = scClock ? jackTick : (params.clock == ClockLfo ? lfoTick : tick2);
            if (tick) newStep (data);
            rungSmooth += rungCoef * (rung - rungSmooth);
            const float x = data != (((reg >> 7) & 1u) != 0) ? 1.0f : -1.0f;
            if (x != xorLevel)
            {
                const float late = ! tick || scClock ? 0.5f : (params.clock == ClockLfo ? lfoLate : (float) (phase2 / inc2));
                xorBlep.step (x - xorLevel, m::clamp (late, 0.0f, 0.999f));
                xorLevel = x;
            }
            const float xorOut = xorBlep.push (x);

            // the pulse: Osc 1 compared with Osc 2
            const float diff = o1 - o2, pw = diff >= 0.0f ? 1.0f : -1.0f;
            if (pw != pulseLevel)
            {
                const float late = std::fabs (diff) / (std::fabs (diff) + std::fabs (pulseDiff) + 1.0e-9f);
                pulseBlep.step (pw - pulseLevel, m::clamp (late, 0.0f, 0.999f));
                pulseLevel = pw;
            }
            pulseDiff = diff;
            const float pulseOut = pulseBlep.push (pw);

            // 4. mixer and filter (a trace of noise, about -100 dB, so that the filter can always start to sing)
            const float hiss = noiseBefore + at * (noiseNow - noiseBefore);
            float mix = kMixScale * (o1 * k[kMix1].v + o2 * k[kMix2].v + 0.7f * pulseOut * k[kPulse].v + 0.6f * xorOut * k[kXor].v
                                     + 0.8f * hiss * k[kNoise].v);
            mix += inF * (0.7f * jack - mix) + 1.0e-5f * hiss;
            const float fc = m::clamp (cut * m::exp2 (lfoF * lfoSmooth + rungF * rungSmooth + cvF * jack), 16.0f, 18000.0f);
            buf[i] = filter.process (mix, m::tan ((float) m::kPi * fc / (float) osRate), reso);
        }

        float y = downVoice[which].process (buf);
        dcOut = y - dcIn + dcCoef * dcOut;
        dcIn = y;
        y = dcOut;

        // the amp: open in Drone; in Notes it follows the keys
        const float want = ! notes || held ? 1.0f : 0.0f;
        gate += (want > gate ? (notes ? attack : 4.0f * knobCoef) : release) * (want - gate);
        if (std::fabs (want - gate) < 1.0e-5f) gate = want;
        y *= gate;

        // reverb: an equal-power blend
        if (k[kDecay].v != shownDecay) { shownDecay = k[kDecay].v; reverb.setDecay (shownDecay); }
        float wetL, wetR;
        reverb.process (y + 0.7f * plugged[JackReverbIn].v * sc[1], wetL, wetR);
        const float quarter = 0.25f * k[kReverb].v;
        const float dry = 1.14018f * tables.sine (0.25f + quarter), wet = 1.71f * tables.sine (quarter);
        float s[2] = { y * dry + wetL * wet, y * dry + wetR * wet };

        // grit: pushed up to 30 dB into a lopsided bend, with most of the extra loudness taken off again
        const float g = k[kGrit].v, blend = std::min (1.0f, 8.0f * g);
        const float drive = 1.2f * m::exp2 (4.98289f * g), lean = 0.12f * g, rest = m::bend (lean), back = 0.8f * m::exp2 (-1.26233f * g);
        for (int c = 0; c < 2; ++c)
        {
            float o[kMaxFactor];
            upGrit[which][c].process (s[c], o);
            if (blend > 0.0f)
                for (int i = 0; i < factor; ++i)
                    o[i] += blend * (back * (m::bend (drive * o[i] + lean) - rest) - o[i]);
            const float d = downGrit[which][c].process (o);
            gDcOut[c] = d - gDcIn[c] + dcCoef * gDcOut[c];
            gDcIn[c] = d;
        }

        // Quality changes: fade out, change, let the new filters fill, fade in
        if (qHold > 0) --qHold;
        else if (factor != wantFactor)
        {
            qGain -= qStep;
            if (qGain <= 0.0f) { qGain = 0.0f; setFactor (wantFactor); qHold = 4 * delay; }
        }
        else if (qGain < 1.0f) qGain = std::min (1.0f, qGain + qStep);

        if (fadeIn < 1.0f) fadeIn = std::min (1.0f, fadeIn + fadeStep);
        const float gain = kOutScale * k[kLevel].v * qGain * fadeIn;
        for (int c = 0; c < 2; ++c)
        {
            ghost[c] *= ghostCoef;
            if (std::fabs (ghost[c]) < 1.0e-6f) ghost[c] = 0.0f;
            lastOut[c] = m::limit (gDcOut[c] * gain + ghost[c], kKnee, kCeiling);
            peak = std::max (peak, std::fabs (lastOut[c]));
        }
        if (numChannels > 1) { out[0][n] = lastOut[0]; out[1][n] = lastOut[1]; }
        else out[0][n] = 0.5f * (lastOut[0] + lastOut[1]);
    }

    shownBits.store ((int) reg, std::memory_order_relaxed);
    shownLfo.store (lfoSmooth, std::memory_order_relaxed);
    if (peak > outPeak.load (std::memory_order_relaxed)) outPeak.store (peak, std::memory_order_relaxed);
    if (scTop > scPeak.load (std::memory_order_relaxed)) scPeak.store (scTop, std::memory_order_relaxed);
}
} // namespace colin010
