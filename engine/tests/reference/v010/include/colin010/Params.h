// My Man Colin engine: every setting the engine reads. Plain values, no plugin code.
//
// The list matches the plugin's 44 controls, which are fixed from the first build (0.1.0) so that saved projects never
// change. The order of every menu below is part of that list: new entries could only ever be added at the end.

#pragma once

namespace colin010
{
    constexpr int kNumWaves = 16;
    enum LfoWave { LfoSine = 0, LfoTri, LfoRampUp, LfoRampDown, LfoSquare, LfoRandomSteps, LfoRandomSlopes, kNumLfoWaves };
    enum ClockFrom { ClockLfo = 0, ClockOsc2 = 1 };
    enum PlayMode { PlayDrone = 0, PlayNotes = 1 };
    // Which "jack" the side chain is plugged into.
    enum Jack { JackOff = 0, JackOsc1Cv, JackOsc2Cv, JackData, JackClock, JackFilterIn, JackFilterCv, JackReverbIn, kNumJacks };

    // The LFO's length when it is synced, in quarter notes; the first four are whole bars (0 = see bars).
    struct Length { const char* name; double bars, quarters; };
    constexpr int kNumLengths = 17;
    constexpr Length kLengths[kNumLengths] = {
        { "8 bars", 8, 0 }, { "4 bars", 4, 0 }, { "2 bars", 2, 0 }, { "1 bar", 1, 0 },
        { "1/2 dot", 0, 3.0 }, { "1/2", 0, 2.0 }, { "1/2 trip", 0, 4.0 / 3.0 },
        { "1/4 dot", 0, 1.5 }, { "1/4", 0, 1.0 }, { "1/4 trip", 0, 2.0 / 3.0 },
        { "1/8 dot", 0, 0.75 }, { "1/8", 0, 0.5 }, { "1/8 trip", 0, 1.0 / 3.0 },
        { "1/16 dot", 0, 0.375 }, { "1/16", 0, 0.25 }, { "1/16 trip", 0, 0.5 / 3.0 }, { "1/32", 0, 0.125 } };

    constexpr float kPitchLow = -48.0f, kPitchHigh = 120.0f;      // MIDI notes: 0.51 Hz .. 8372 Hz
    constexpr int kKnobNote = 60;                                 // Logic's C3 plays the pitch the knob shows

    struct Params
    {
        // Osc 1, the wavetable
        float pitch1 = 45.0f;         // MIDI note number
        float fine1 = 0.0f;           // semitones, -1..+1
        bool keys1 = false;           // follows the notes played
        int wave = 3;                 // 0..15
        float xfade = 0.35f;          // towards the next wave
        float cross1 = 0.2f;          // from Osc 2
        float lfo1 = 0.0f;
        float rung1 = 0.45f;
        // Osc 2, the wavefolder
        float pitch2 = -4.0f;
        float fine2 = 0.0f;
        bool keys2 = false;
        float fold = 0.4f;
        float overtones = 0.3f;
        float cross2 = 0.15f;         // from Osc 1
        float lfo2 = 0.0f;
        float rung2 = 0.42f;
        // Rungler
        float offset = 0.0f;          // -1..+1: how much of Osc 1's cycle counts as a 1 (none .. half .. all)
        bool hold = false;
        int clock = ClockOsc2;
        // LFO
        float lfoRate = 0.4f;         // Hz
        int lfoWave = LfoRandomSlopes;
        bool lfoSync = false;
        int lfoLength = 11;           // index into kLengths
        // Mixer
        float mix1 = 0.75f, mixPulse = 0.2f, mixXor = 0.0f, mixNoise = 0.06f, mix2 = 0.45f;
        // Filter
        float cut = 0.55f;            // 20 Hz .. 17.8 kHz
        float reso = 0.45f;
        float rungFilter = 0.4f;
        float lfoFilter = 0.3f;
        // Play
        int play = PlayDrone;
        float glide = 0.0f, attack = 0.1f, release = 0.6f;
        // Side chain
        int jack = JackOff;
        float scGain = 0.0f;          // dB, -24..+24
        // Reverb and output
        float decay = 0.55f, reverb = 0.35f, grit = 0.15f, level = 0.5f;
        bool restart = true;          // start from the same place whenever Logic starts playing (done by the wrapper)
        int quality = 1;              // 0 = 2x, 1 = 4x, 2 = 8x oversampling
    };

    // What the knobs mean, shared by the engine and the panel's value texts.
    inline float levelGain (float knob) { return 4.0f * knob * knob; }                 // 0.5 = 0 dB, full = +12 dB
} // namespace colin010
