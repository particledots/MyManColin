// My Man Colin engine: the factory presets (Logic's own preset list and the panel's Preset menu). Header only, no plugin code.
//
// Entry 0 is Init, the first-load sound. Every other preset starts from Init and changes what it needs, so a preset sets all
// controls, also the side chain's. The only two it never touches are Restart with Play and Quality: how the plugin runs, not
// how it sounds. The order is fixed from 0.2.0, because the chosen entry is saved with the project: new ones only at the END.
//
// In tune: a rungler depth of 0.48305 makes every step a whole tone, 0.59161 a minor third, 0.76376 a fourth. The eight steps
// lie evenly round the knob's pitch, so the pitch is set half a step between two notes.
// Loops: Offset at the left end makes a loop of 8 steps, at the right end one of 16 (see the README).
//
// Level matched: each Level makes the preset as loud as Init (BS.1770 loudness over 40 s; the engine test measures all of them).

#pragma once
#include "Params.h"

namespace colin
{
namespace presets
{
    enum PlayedBy { PlayedByItself = 0, PlayedByNotes, PlayedBySideChain };
    struct Info
    {
        const char* name;
        const char* with;          // the other particledots plugin it is made for, or ""
        int playedBy;
        float level;               // the Level knob
    };

    inline constexpr Info kInfo[] = {
        { "Init", "", PlayedByItself, 0.5f },
        { "Long Breath", "", PlayedByItself, 0.5771f },
        { "Under the Ice", "", PlayedByItself, 0.5114f },
        { "Substation", "", PlayedByItself, 0.5412f },
        { "Loose Wiring", "", PlayedByItself, 0.5092f },
        { "Eight-Step Rut", "", PlayedByItself, 0.5358f },
        { "Long Way Round", "", PlayedByItself, 0.5196f },
        { "Rut for Two", "", PlayedByItself, 0.5832f },
        { "Wearing Thin", "", PlayedByItself, 0.4620f },
        { "Stuck in the Mud", "", PlayedByItself, 0.4857f },
        { "Aviary", "", PlayedByItself, 0.4930f },
        { "Sixteen Lies", "", PlayedByItself, 0.4791f },
        { "Slow Procession", "", PlayedByItself, 0.5118f },
        { "Bad Cello", "", PlayedByNotes, 0.4707f },
        { "Cracked Music Box", "", PlayedByNotes, 0.5850f },
        { "Between Stations", "", PlayedByItself, 0.4653f },
        { "Everything at Once", "", PlayedByItself, 0.4927f },
        { "Bongo Clock", "Furious Bongos", PlayedBySideChain, 0.4936f },
        { "Two Registers", "8-Bit Cyfucked", PlayedByNotes, 0.5177f },
        { "Two Broken Rooms", "Betongeist", PlayedByItself, 0.6619f },
        { "Backwards Choir", "Anamnesis", PlayedByItself, 0.6479f },
    };
    inline constexpr int kNumPresets = (int) (sizeof (kInfo) / sizeof (kInfo[0]));

    // Restart with Play and Quality come from "keep".
    inline Params get (int index, const Params& keep = Params())
    {
        Params p;
        auto osc1 = [&p] (float pitch, int wave, float xfade, float cross, float fromLfo, float rung)
            { p.pitch1 = pitch; p.wave = wave; p.xfade = xfade; p.cross1 = cross; p.lfo1 = fromLfo; p.rung1 = rung; };
        auto osc2 = [&p] (float pitch, float fold, float overtones, float cross, float fromLfo, float rung)
            { p.pitch2 = pitch; p.fold = fold; p.overtones = overtones; p.cross2 = cross; p.lfo2 = fromLfo; p.rung2 = rung; };
        auto mix = [&p] (float one, float pulse, float x, float noise, float two)
            { p.mix1 = one; p.mixPulse = pulse; p.mixXor = x; p.mixNoise = noise; p.mix2 = two; };
        auto filt = [&p] (float cut, float reso, float rung, float fromLfo)
            { p.cut = cut; p.reso = reso; p.rungFilter = rung; p.lfoFilter = fromLfo; };
        auto lfo = [&p] (float hz, int wave) { p.lfoRate = hz; p.lfoWave = wave; p.lfoSync = false; };
        auto sync = [&p] (int length, int wave) { p.lfoLength = length; p.lfoWave = wave; p.lfoSync = true; };     // length: into kLengths
        auto out = [&p] (float decay, float reverb, float grit) { p.decay = decay; p.reverb = reverb; p.grit = grit; };

        switch (index)
        {
            case 1:   // Long Breath: a low A and E, the filter opening and closing every 20 seconds
                osc1 (33, 3, 0.3f, 0, 0, 0); osc2 (40, 0.30f, 0.45f, 0.06f, 0, 0); p.fine2 = 0.03f;
                mix (0.7f, 0.18f, 0, 0.05f, 0.6f); filt (0.56f, 0.38f, 0, 0.65f); lfo (0.05f, LfoSine);
                out (0.8f, 0.5f, 0.1f);
                break;
            case 2:   // Under the Ice: high glassy tones in a very long reverb
                osc1 (57, 11, 0.0f, 0, 0.07f, 0); osc2 (64, 0, 0.25f, 0, 0.09f, 0); p.fine2 = -0.04f;
                mix (0.4f, 0, 0, 0.10f, 0.4f); filt (0.55f, 0.62f, 0, 0.5f); lfo (0.11f, LfoRandomSlopes);
                out (0.90f, 0.72f, 0.05f);
                break;
            case 3:   // Substation: a heavy electric hum
                osc1 (24, 5, 0.4f, 0.05f, 0, 0); osc2 (36, 0.55f, 0.2f, 0.12f, 0.05f, 0); p.fine1 = 0.05f;
                mix (0.55f, 0.45f, 0, 0.05f, 0.5f); filt (0.62f, 0.35f, 0, 0.4f); lfo (0.13f, LfoTri);
                out (0.6f, 0.25f, 0.6f);
                break;
            case 4:   // Loose Wiring: the wild one: it never settles
                osc1 (50, 5, 0.2f, 0.25f, 0.2f, 0.62f); osc2 (-12, 0.5f, 0.4f, 0.3f, 0.35f, 0.6f);
                mix (0.4f, 0.35f, 0.25f, 0, 0.2f); filt (0.66f, 0.74f, 0.72f, 0.35f); lfo (0.17f, LfoRandomSlopes);
                out (0.5f, 0.22f, 0.25f);
                break;
            case 5:   // Eight-Step Rut: the same eight notes round and round, in fourths
                osc1 (50.5f, 2, 0.3f, 0, 0, 0.76376f); osc2 (-14, 0.3f, 0.2f, 0, 0, 0); p.offset = -1;
                mix (0.8f, 0.1f, 0, 0, 0.0f); filt (0.68f, 0.5f, 0.6f, 0.45f); lfo (0.07f, LfoTri);
                out (0.66f, 0.35f, 0.1f);
                break;
            case 6:   // Long Way Round: a loop of sixteen 1/16 notes in whole tones: one bar
                osc1 (58, 2, 0.55f, 0, 0, 0.48305f); osc2 (33, 0.35f, 0.4f, 0, 0, 0); p.offset = 1; p.clock = ClockLfo;
                sync (14, LfoRampDown); mix (0.7f, 0.1f, 0, 0, 0.35f); filt (0.56f, 0.58f, 0.55f, 0.6f);
                out (0.62f, 0.3f, 0.12f);
                break;
            case 7:   // Rut for Two: eight 1/8 notes, one bar: Osc 1 in fourths, Osc 2 in whole tones
                osc1 (62.5f, 9, 0.35f, 0, 0, 0.76376f); osc2 (46, 0.32f, 0.4f, 0, 0, 0.48305f); p.offset = -1;
                p.clock = ClockLfo; sync (11, LfoTri); mix (0.55f, 0, 0, 0.02f, 0.6f); filt (0.7f, 0.4f, 0.4f, 0.3f);
                out (0.6f, 0.3f, 0.08f);
                break;
            case 8:   // Wearing Thin: a loop of eight that now and then changes a note
                osc1 (57.5f, 4, 0.45f, 0, 0, 0.59161f); osc2 (-8, 0.3f, 0.2f, 0, 0, 0); p.offset = -0.88f;
                mix (0.8f, 0.15f, 0, 0.02f, 0); filt (0.62f, 0.55f, 0.65f, 0.4f); lfo (0.05f, LfoSine);
                out (0.82f, 0.48f, 0.1f);
                break;
            case 9:   // Stuck in the Mud: a low, gritty loop of sixteen that limps
                osc1 (38.5f, 5, 0.35f, 0, 0, 0.59161f); osc2 (-19, 0.3f, 0.2f, 0, 0, 0.45f); p.offset = 1;
                mix (0.7f, 0.35f, 0, 0.03f, 0); filt (0.54f, 0.66f, 0.7f, 0.3f); lfo (0.09f, LfoTri);
                out (0.42f, 0.15f, 0.55f);
                break;
            case 10:   // Aviary: high chirps and swoops
                osc1 (93, 0, 0.4f, 0.35f, 0.45f, 0.75f); osc2 (-2, 0.3f, 0, 0.55f, 0.8f, 0.7f);
                mix (0.7f, 0.0f, 0, 0.02f, 0); filt (0.85f, 0.3f, 0.3f, 0); lfo (0.35f, LfoRandomSteps);
                out (0.7f, 0.42f, 0);
                break;
            case 11:   // Sixteen Lies: a new step on every 1/16
                osc1 (45, 5, 0.6f, 0, 0, 0.48305f); osc2 (33, 0.45f, 0.3f, 0.1f, 0, 0); p.clock = ClockLfo;
                sync (14, LfoRampDown); mix (0.6f, 0.3f, 0, 0.05f, 0.35f); filt (0.52f, 0.72f, 0.85f, 0.45f);
                out (0.45f, 0.18f, 0.3f);
                break;
            case 12:   // Slow Procession: one step on every beat, in whole tones
                osc1 (46, 9, 0.4f, 0, 0, 0.48305f); osc2 (34, 0.3f, 0.35f, 0.0f, 0, 0.48305f); p.clock = ClockLfo;
                sync (8, LfoRampDown); mix (0.7f, 0.0f, 0, 0.06f, 0.45f); filt (0.6f, 0.45f, 0.5f, 0.4f);
                out (0.86f, 0.55f, 0.15f);
                break;
            case 13:   // Bad Cello: slow attack, glide, vibrato
                osc1 (48, 4, 0.5f, 0.0f, 0.09f, 0); osc2 (48, 0.35f, 0.4f, 0.16f, 0.09f, 0); p.fine2 = 0.05f;
                p.keys1 = p.keys2 = true; p.play = PlayNotes; p.glide = 0.62f; p.attack = 0.55f; p.release = 0.66f;
                lfo (5.2f, LfoSine); mix (0.6f, 0.15f, 0, 0.05f, 0.5f); filt (0.68f, 0.4f, 0.2f, 0.1f);
                out (0.55f, 0.28f, 0.35f);
                break;
            case 14:   // Cracked Music Box: short glassy notes, the filter in triplets
                osc1 (72, 11, 0.0f, 0.0f, 0.0f, 0); osc2 (60, 0.12f, 0.3f, 0.0f, 0, 0); p.keys1 = p.keys2 = true;
                p.play = PlayNotes; p.attack = 0.05f; p.release = 0.70f; p.clock = ClockLfo; sync (12, LfoRandomSteps);
                mix (0.35f, 0, 0.0f, 0.0f, 0.6f); filt (0.62f, 0.55f, 0.6f, 0.2f); out (0.70f, 0.38f, 0.08f);
                break;
            case 15:   // Between Stations: static, and a filter that whistles
                osc1 (64, 15, 0.3f, 0.3f, 0.4f, 0.5f); osc2 (19, 0.6f, 0.2f, 0.2f, 0.3f, 0.5f);
                mix (0.12f, 0, 0.3f, 0.85f, 0.1f); filt (0.6f, 0.88f, 0.62f, 0.55f); lfo (0.23f, LfoRandomSlopes);
                out (0.6f, 0.3f, 0.3f);
                break;
            case 16:   // Everything at Once: both oscillators fighting
                osc1 (38, 13, 0.5f, 0.8f, 0.5f, 0.8f); osc2 (5, 0.9f, 0.8f, 0.6f, 0.5f, 0.8f);
                mix (0.7f, 0.6f, 0.5f, 0.12f, 0.7f); filt (0.66f, 0.78f, 0.8f, 0.6f); lfo (0.6f, LfoRandomSteps);
                out (0.7f, 0.3f, 0.75f);
                break;
            case 17:   // Bongo Clock: the bongos' hits step the rungler (side chain; its preset Rolling Sevens)
                osc1 (52.5f, 3, 0.4f, 0.0f, 0, 0.59161f); osc2 (33, 0.4f, 0.3f, 0.1f, 0, 0); p.jack = JackClock;
                p.scGain = 2; mix (0.7f, 0.15f, 0, 0, 0.4f); filt (0.62f, 0.62f, 0.7f, 0.2f); lfo (0.1f, LfoRandomSlopes);
                out (0.6f, 0.3f, 0.15f);
                break;
            case 18:   // Two Registers: the other shift register plays it (MIDI FX slot; its preset Solo Line)
                osc1 (60, 4, 0.3f, 0, 0, 0); osc2 (48, 0.4f, 0.3f, 0.05f, 0, 0); p.keys1 = p.keys2 = true;
                p.glide = 0.45f; p.clock = ClockLfo; sync (14, LfoRandomSteps); mix (0.55f, 0.15f, 0, 0.02f, 0.55f);
                filt (0.56f, 0.65f, 0.75f, 0.15f); out (0.6f, 0.25f, 0.2f);
                break;
            case 19:   // Two Broken Rooms: chopped left and right (Audio FX slot; its preset Taking Turns, Out 4 dB lower)
                osc1 (47, 6, 0.3f, 0.0f, 0, 0.76376f); osc2 (-20, 0.4f, 0.3f, 0.1f, 0.3f, 0.3f);
                mix (0.7f, 0.2f, 0.1f, 0, 0); filt (0.66f, 0.4f, 0.5f, 0.2f); lfo (0.09f, LfoRandomSlopes);
                out (0.3f, 0, 0.1f);
                break;
            case 20:   // Backwards Choir: answered backwards (Audio FX slot; Repeats 55%, Size Sync 1/2D, Bank A, Modifier 1, reverse 1x)
                osc1 (58, 8, 0.4f, 0, 0, 0.48305f); osc2 (46, 0.2f, 0.3f, 0, 0, 0.48305f); p.clock = ClockLfo;
                sync (8, LfoTri); p.offset = -0.35f; mix (0.75f, 0, 0, 0.03f, 0.25f); filt (0.66f, 0.45f, 0.45f, 0.3f);
                out (0.5f, 0.2f, 0.05f);
                break;
            default: break;
        }
        if (index > 0 && index < kNumPresets) p.level = kInfo[index].level;
        p.restart = keep.restart;
        p.quality = keep.quality;
        return p;
    }
} // namespace presets
} // namespace colin
