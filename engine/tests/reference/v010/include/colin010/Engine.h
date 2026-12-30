// My Man Colin engine: one voice that never has to be asked to play. Plain C++17, no plugin code.
//
// The plugin wrapper hands it the settings (Params), the notes, Logic's tempo and position and the side chain, and asks
// for audio. From the oscillators to the filter everything runs at 2x, 4x (default) or 8x the project's sample rate.
//
// One oversampled sample:
//   1. The LFO.
//   2. Osc 1 (wavetable) and Osc 2 (wavefolder). Each one's pitch is moved by the other's last sample, the LFO and the
//      rungler, all in octaves, as control voltages do.
//   3. The rungler: when the clock (Osc 2 or the LFO) starts a new cycle, eight one-bit stages move up by one. The new
//      bit is "Osc 1 is in the first part of its cycle", exclusive-or the bit that has reached the 8th stage. The last
//      three stages, read as a number, are one of eight steps. Hold lets the 8th stage straight back in: a loop of eight.
//   4. The mixer: both oscillators, the pulse (is Osc 1 above Osc 2?), the XOR bit, noise. Then the filter.
// Then, at the project's rate: the amp (Notes mode), the reverb, the grit (oversampled again), the level, the limiter.
//
// The same settings from the same starting point (reset or restart) give the same samples, whatever the block sizes.

#pragma once
#include "Filter.h"
#include "Maths.h"
#include "Params.h"
#include "Resampler.h"
#include "Reverb.h"
#include "Shapes.h"
#include "Tables.h"

#include <array>
#include <atomic>
#include <cstdint>

namespace colin010
{
    class Engine
    {
    public:
        static constexpr int kMaxFactor = 8;
        static constexpr float kCeiling = 0.977f;        // the last limiter: never above -0.2 dB ...
        static constexpr float kKnee = 0.708f;           // ... and untouched below -3 dB

        // How far each source moves a pitch or the filter at full (octaves; the depth knobs are squared).
        static constexpr float kCrossOctaves = 4.0f, kLfoOctaves = 2.0f, kRungOctaves = 2.5f;
        static constexpr float kLfoFilterOctaves = 4.0f, kRungFilterOctaves = 3.0f, kCvFilterOctaves = 3.0f;

        Engine();
        void prepare (double sampleRate);
        void reset();                                    // to the starting point, silent
        // To the starting point while playing. smooth: let the last sample die away over a few milliseconds instead of
        // cutting it (for listening; a bounce does without, so that it depends on nothing that went before).
        void restart (bool smooth);

        // Audio thread only (the wrapper calls these from its processBlock, in time order).
        void setParams (const Params& p) { params = p; }
        void noteOn (int note);
        void noteOff (int note);
        void allNotesOff();
        void pitchBend (float semitones) { bend = semitones; }
        // Logic's tempo and position at the start of the next process call. quartersPerBar: 4 for 4/4.
        void setTransport (bool playing, double bpm, double quarters, double quartersPerBar);
        // sidechain: mono, or nullptr for none
        void process (float* const* out, int numChannels, int numSamples, const float* sidechain = nullptr);

        int latencySamples() const { return 3 * delay; }     // the same at every Quality
        static int factorFor (int quality) { return quality == 0 ? 2 : (quality == 2 ? 8 : 4); }
        static float cutoffHz (float knob) { return 20.0f * m::exp2 (9.8f * knob); }
        static float knobTime (float knob) { return 0.001f * m::exp2 (13.2877f * knob); }        // 1 ms .. 10 s
        static float glideTime (float knob) { return 0.002f * m::exp2 (9.9658f * knob); }        // 2 ms .. 2 s
        static double lengthQuarters (int length, double quartersPerBar);

        // For the panel (any thread).
        static constexpr int kHistory = 64;
        unsigned stepCount() const { return steps.load (std::memory_order_acquire); }           // steps since the start
        int stepAt (unsigned n) const { return history[n % kHistory].load (std::memory_order_relaxed); }   // 0..7
        int bits() const { return shownBits.load (std::memory_order_relaxed); }                 // bit 0 = 1st stage
        float lfoValue() const { return shownLfo.load (std::memory_order_relaxed); }
        float takeOutputPeak() { return outPeak.exchange (0.0f, std::memory_order_relaxed); }
        float takeSidechainPeak() { return scPeak.exchange (0.0f, std::memory_order_relaxed); }

    private:
        struct Smooth
        {
            float v = 0.0f;
            float next (float target, float coef)
            {
                v += coef * (target - v);
                if (std::fabs (target - v) < 1.0e-6f) v = target;
                return v;
            }
        };
        enum Knob { kPitch1, kFine1, kXfade, kCross1, kLfo1, kRung1, kPitch2, kFine2, kFold, kOver, kCross2, kLfo2, kRung2,
                    kOffset, kMix1, kPulse, kXor, kNoise, kMix2, kCut, kReso, kRungF, kLfoF, kScGain, kDecay, kReverb,
                    kGrit, kLevel, kBend, kKeys1, kKeys2, kNumKnobs };
        void targets (float* t) const;
        void start();                                    // the state at the starting point
        void setFactor (int f);
        float lfoShape (int wave, float p) const;
        void newStep (bool data);

        Params params;
        double sr = 48000.0, osRate = 192000.0;
        int factor = 4, delay = 20;
        const Tables& tables;

        Smooth k[kNumKnobs], plugged[kNumJacks];
        float knobCoef = 0.0f;

        // oscillators
        double phase1 = 0.0, phase2 = 0.0;
        float last1 = 0.0f, last2 = 0.0f;
        int waveNow = 0, waveBefore = 0;
        float waveFade = 1.0f, waveStep = 0.01f;
        Folder folder;
        BlepOut pulseBlep, xorBlep;
        float pulseLevel = 1.0f, pulseDiff = 0.0f, xorLevel = 1.0f;
        m::Random noise { 1 };
        float noiseNow = 0.0f;
        // LFO
        double lfoPhase = 0.0, lfoStep = 0.0;
        float lfoSmooth = 0.0f, lfoCoef = 1.0f, lfoHeld = 0.0f, lfoNext = 0.0f;
        m::Random lfoRandom { 1 };
        double tempo = 120.0, barQuarters = 4.0;
        // rungler
        unsigned reg = 0;
        float rung = 0.0f, rungSmooth = 0.0f, rungCoef = 1.0f;
        // side chain
        float sc[4] = {};
        bool scHigh = false;
        // filter, amp, reverb, output
        Filter filter;
        float dcIn = 0.0f, dcOut = 0.0f, dcCoef = 0.999f;
        float gate = 0.0f;
        Reverb reverb;
        float shownDecay = -1.0f;
        float gDcIn[2] = {}, gDcOut[2] = {};
        float lastOut[2] = {}, ghost[2] = {}, ghostCoef = 0.99f, fadeIn = 0.0f, fadeStep = 0.01f;
        float qGain = 1.0f, qStep = 0.01f;
        int qHold = 0;
        Lowpass lowpass[3];
        Down downVoice[3], downGrit[3][2];
        Up upGrit[3][2];
        int which = 1;
        // notes
        int stack[128] = {}, stackSize = 0, note = kKnobNote;
        double glideAt = kKnobNote;
        bool played = false, held = false;
        float bend = 0.0f;

        std::array<std::atomic<int>, kHistory> history;
        std::atomic<unsigned> steps { 0 };
        std::atomic<int> shownBits { 0 };
        std::atomic<float> shownLfo { 0.0f }, outPeak { 0.0f }, scPeak { 0.0f };
    };
} // namespace colin010
