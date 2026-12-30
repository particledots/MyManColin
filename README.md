# My Man Colin

An original AU instrument for Logic Pro (also built as VST3) that drones by itself: two digital oscillators that bend each
other, a rungler that turns them into patterns nobody planned, a screaming low-pass filter, a reverb that can ring for ever,
and grit. Inspired by the Maneco Labs Grone Manecolin, which was itself inspired by Rob Hordijk's Benjolin. It is not a copy,
contains no Maneco Labs code, name or artwork, and is not affiliated with Maneco Labs. The module's two-page quick guide was
used only to understand what the controls do.

In Logic: **AU Instruments > particledots > My Man Colin** (on a Software Instrument track). It sounds as soon as it is loaded.

Status: **0.2.0 (20 presets), milestone 2 of 2: finished. Tested in Logic on 2026-12-29: works** (on one Mac; the quick check on the other
Mac is not reported yet). 0.1.0 (milestone 1) was tested in Logic on both Macs on 2026-12-29: works.

## Installing

Download the `MyManColin-macOS` package, unzip it and double-click `Install-Unofficial-Plugin.command` (it asks for your Mac
password once and installs the AU). `INSTALL.txt` in the package has the manual steps too. Universal binary (Apple Silicon and
Intel), macOS 11 or newer, ad-hoc signed.

## What it does

```
        ┌────────── each bends the other ──────────┐
      OSC 1 (wavetable)                    OSC 2 (wavefolder)
        │ data                          clock │ (or the LFO)
        └──────►  RUNGLER: 8 stages  ◄────────┘
                  the last 3 = 8 steps ──► both pitches, the filter

OSC 1 + OSC 2 + PULSE + XOR + NOISE ─► FILTER ─► (NOTES) ─► REVERB ─► GRIT ─► LEVEL ─► limiter
```

**The rungler** is the heart of it. Each time the clock starts a new cycle, eight one-bit stages move up by one. The new bit is
"Osc 1 is in the first part of its cycle", exclusive-or the bit that has reached the 8th stage. The last three stages, read as a
number, are one of eight steps, and the steps move both oscillators and the filter. As the oscillators are what fills it, it
feeds on itself.

| Control | What it does |
|---|---|
| **Osc 1, Osc 2**: Pitch, Fine | 0.5 Hz to 8.4 kHz. Below about 16 Hz an oscillator is a rhythm: Osc 2 then clocks the rungler step by step. |
| Keys | On: the notes move this oscillator's pitch; C3 plays the pitch the knob shows, and the last note stays. Off: only the knob. |
| Wave, X-fade (Osc 1) | One of 16 waves, blended towards the next one. |
| Fold, Overtones (Osc 2) | A sine folded over itself up to ten times over; Overtones adds the 2nd to the 6th harmonic, one after another. |
| Osc 2 / Osc 1 | How much the other oscillator bends this one (up to 4 octaves). |
| LFO, Rungler | How much the LFO (2 octaves) and the rungler (2.5 octaves) move the pitch. |
| **Rungler**: Offset | How often Osc 1 feeds in a 1. In the middle: half the time, the wildest. At the left end the pattern settles into a loop of 8 steps, at the right end into one of 16. |
| Hold | Keeps the eight stages going round: the last eight steps repeat until you let go. |
| Clock | Osc 2 or the LFO. |
| **LFO**: Rate, Wave | 0.01 to 50 Hz; sine, triangle, ramp up, ramp down, square, random steps, random slopes. |
| Sync, Length | The LFO follows Logic's tempo and bar, 8 bars to 1/32. With Clock on LFO the rungler then steps in time. |
| **Mixer** | Osc 1, Osc 2, Pulse (is Osc 1 above Osc 2?), XOR (the data against the 8th stage), Noise. |
| **Filter**: Cut, Reso | Low-pass, 12 dB per octave, 20 Hz to 18 kHz. It sings by itself above about 90% Reso. |
| Rungler, LFO | How much they move the filter (3 and 4 octaves). |
| **Play** | **Drone**: always sounding. **Notes**: only while a key is held, with Attack and Release; the reverb rings on. |
| Glide | How long the pitch takes from note to note (only with Keys on). |
| **Side chain** | Plugs Logic's side chain into one "jack": Osc 1 CV or Osc 2 CV (in place of the other oscillator), Data, Clock, Filter in (in place of the mixer), Filter CV, Reverb in. Gain -24 to +24 dB. |
| **Reverb**: Decay, Reverb | Decay from about 1 second to a minute and more; from 96% up it rings for ever. Reverb blends it in. |
| **Output**: Grit, Level | Saturation, up to 30 dB of push. Level 0 dB in the middle, +12 dB at full. The last limiter is always on: untouched below -3 dB, never above -0.2 dB. |
| Restart with Play | Whenever Logic starts playing, everything starts from the same place: the same bars bounce the same. It also ends whatever the reverb was still ringing. Off: it just goes on. |
| Quality | Oversampling 2x / 4x (first load) / 8x heavy. |
| Preset | Init and 20 presets (below), also in Logic's own preset list. |
| Zoom | 75 to 200%, saved with the project. |

A control that does nothing at the moment is dimmed but still works, so it can be set up in advance.

### Presets

A preset sets every control, also the side chain's, except Restart with Play and Quality. It starts from the beginning when it is
chosen, so that its pattern is always the same one (this also ends what the reverb was still ringing). All are level matched: as loud
as Init within 1 dB. The chosen preset is saved with the project; its name stays when you turn a knob, and choosing it again loads it
again. A project saved by 0.1.0 opens exactly as it was, and the menu says **Custom**.

| Preset | What it is |
|---|---|
| Init | The first-load sound |
| Long Breath | Drone: a low A and E, the filter opening and closing every 20 seconds |
| Under the Ice | Drone: high glassy tones in a very long reverb |
| Substation | Drone: a heavy electric hum with grit |
| Loose Wiring | Rungler: about four steps a second, never settling |
| Eight-Step Rut | Loop: the same eight notes, in fourths |
| Long Way Round | Loop, in tempo: sixteen 1/16 notes in whole tones, one bar |
| Rut for Two | Loop, in tempo: eight 1/8 notes, one bar; Osc 1 in fourths, Osc 2 in whole tones |
| Wearing Thin | Loop of eight that now and then changes a note |
| Stuck in the Mud | Loop: sixteen low, gritty steps that limp |
| Aviary | Rungler: high chirps and swoops |
| Sixteen Lies | In tempo: a new step on every 1/16, with a snapping filter |
| Slow Procession | In tempo: one step per beat, in whole tones, big reverb |
| Bad Cello | Play notes: slow attack, glide, vibrato |
| Cracked Music Box | Play notes: short and glassy, the filter in triplets |
| Between Stations | Noise: static and a whistling filter |
| Everything at Once | Noise: both oscillators fighting, heavy grit |

Made for other particledots plugins:

| Preset | The other plugin | Where it goes | Its settings |
|---|---|---|---|
| Bongo Clock | Furious Bongos | its own instrument track, chosen in My Man Colin's Side Chain menu | preset Rolling Sevens |
| Two Registers | 8-Bit Cyfucked | MIDI FX slot, same track | preset Solo Line |
| Two Broken Rooms | Betongeist | Audio FX slot, same track | preset Taking Turns, then Out down 4 dB (to -1.2 dB) |
| Backwards Choir | Anamnesis | Audio FX slot, same track | Repeats 55%, Size Sync at 1/2D, Bank A, Modifier 1, Modify at reverse 1x |

These four were tried with the other plugins' real engines. Bongo Clock: every loud hit moves the rungler a few steps; Gain in the side
chain section sets how many. Without the bongos it holds one step.

### Bounces

The same project, sample rate and Quality give the same bounce every time, sample for sample, with Restart with Play on. The
sound is chaotic, so another sample rate or another Quality can take the pattern somewhere else. The engine does all its own
maths, so that an Apple Silicon and an Intel Mac compute the same numbers; every build compares the two.

## How the module maps to the plugin

| Module | My Man Colin |
|---|---|
| Pitch, CV, LFO, Rungler, Level (each oscillator) | Pitch, the other oscillator's knob, LFO, Rungler, the mixer |
| Wave 1, Wave 2 of oscillator 1 | Wave, X-fade |
| Wave 1, Wave 2 of oscillator 2 | Fold, Overtones |
| Hold, Offset, OSC2/LFO switch | Hold, Offset, Clock |
| PWM, Noise, XOR jack | Pulse, Noise and XOR in the mixer |
| LFO Wave, Rate | the same, plus Sync and Length |
| Cut, Reso, LFO Filter, Rung Filter | the same |
| Decay, Reverb, Grit, Out Level | the same |
| CV In (2), Data, CK, Filter In, Filter CV, Reverb In | the side chain and its menu |
| single outputs (oscillators, rungler, LFO, filter) | left out |

## My version's choices

The guide does not say how these work, so they are this plugin's own:

- **Hold** and **Offset**: the guide shows them in its picture but never mentions them.
- The rungler's insides (8 stages, the last 3 as steps, the XOR with the 8th): Rob Hordijk's published description of his
  Benjolin. How the module does it is not known.
- The 16 waves, the LFO's seven shapes, how folding and overtones work, every range and depth.
- The filter is modelled on the way the MS-20's early filter works, the reverb is Jon Dattorro's published plate.
- How the endless reverb keeps its level, and that less goes in the longer the decay is.
- Added because a plugin needs them: Fine, Keys, Glide, Drone / Notes, Attack, Release, Sync, Length, the side chain menu,
  Restart with Play, Quality.
- Left out: separate outputs, Pitch Snap and scales.

## The panel

The gold "sections" look of the particledots plugins (Anamnesis 0.3.1's `Style.h`): black, gold hairline frames, cream knob caps
inside gold range arcs, blue lamps as the only colour. Laid out as the approved draft (`docs/panel-draft-1-approved.png`, which
still carries the working title Havoc); the real panel: `docs/panel-0.1.0.png`. Gold flow lines show true connections. The
rungler's window shows its last 24 steps as they happen, with the eight stages under it; the two small pictures show the waves
as the knobs are set.

960 x 662 units at 100%. The fixed artwork is drawn once into a stored picture; 30 times a second only what has changed is
redrawn, and nothing while the window is closed.

## CPU

Measured by the engine test on the GitHub machine, % of one core at 48 kHz; **a build fails if the heaviest setting costs more
than 8% (2x), 13% (4x) or 24% (8x).** The measured numbers are written on each Actions run.

## How it is built and checked

GitHub Actions builds everything on every push:

1. **Engine self-test** (plain C++, on Linux and on a Mac): pitch at four sample rates; the rungler's clock, shift rule, Hold and
   Offset loops; the synced LFO on the beat at any block size and after a jump; 24 random settings bit for bit at any block size
   and after a restart; loudness; everything at full and wild automation of everything at seven sample rates, never above the
   limiter; the endless reverb for five minutes; all side chain jacks; aliasing; clicks; the CPU limits; and the same performance
   as Apple Silicon and as Intel code. **The old sound**: 90 random performances against a frozen copy of the 0.1.0 engine
   (`engine/tests/reference/v010/`, never edited), sample for sample. **The presets**: loudness, peaks, loops, the same every time.
2. **Plugin-layer check** (`check/`): the control list, saved projects, 25 projects from 0.1.0 against the frozen 0.1.0 engine, the
   presets on the panel and in Logic's list, Init, droning without a note, repeated bounces, MIDI,
   tempo, side chain, the panel (title, every text at many settings, no overlaps, dimming, menus), the drawing cost, automation.
3. **macOS build**: AU and VST3, universal, ad-hoc signed; Apple's **auval** as Apple Silicon and as Intel code, and
   **pluginval** at strictness 5. Any failure makes the build red. Then the package with the shared installer (checked to be
   byte-identical) and INSTALL.txt.

Layout: `engine/` (the sound: plain C++17, no JUCE), `plugin/` (the AU / VST3 wrapper, controls, panel), `check/`,
`tools/install/` (the shared installer, unchanged).

## Controls and codes

All 44 controls are fixed from 0.1.0 (ids, order, ranges, menus), so automation and saved projects never break:
`check/golden/layout-0.1.0.txt`. Anything new is added at the end.

AU type `aumu`, plugin code `Mcln` (used by no other particledots plugin), manufacturer `Pdot`, bundle id
`com.particledots.mymancolin`, file name `MyManColin.component`.

## Test results

**0.2.0, milestone 2 (Bryn, in Logic, 2026-12-29): every step works.** A project saved with 0.1.0 sounds the same and says Custom; all 20
presets play without issues; Quality and Restart with Play stay as they were set; a preset chosen in Logic's own list shows on the panel;
the bongos step the pattern in Bongo Clock; the preset's name and a knob turned since are there after saving and reopening. Bryn's
verdict: "what an interesting sound this is". Not reported yet: the quick check on the other Mac.

The tested build is commit `ceb77e0`, Actions run 52663219186: engine test 630 checks on Linux and on a Mac, Apple Silicon and Intel give
the same samples, plugin-layer check 474 checks, auval succeeded as Apple Silicon and as Intel code, pluginval level 5 passed (AU and VST3).

**0.1.0, milestone 1 (Bryn, in Logic on both Macs, 2026-12-29): every step works.** Logic's CPU meter stayed under 10% on the Intel
Mac. It installs, loads and drones at once without a note; no
issues while it runs with the panel open; Hold repeats a short pattern and then moves on; Offset is wildest in the middle and
loops at both ends; the endless reverb rings on without getting louder; Init, Keys and notes work; two bounces of the same bars
sound the same; everything is as it was after saving and reopening. Bryn's verdict: "nothing wrong - ugly yes, but beautiful in
its ugliness".

The tested build is commit `9f93883`, Actions run 52642620982: engine test 218 checks on Linux and on a Mac, Apple Silicon and
Intel give the same samples, plugin-layer check 247 checks, auval succeeded as Apple Silicon and as Intel code, pluginval level 5
passed (AU and VST3).

## Reused code (all from particledots repos)

- **TESALATOR**: the repo layout, workflow, check program, plugin wrapper and panel controls, the wavefolder and the smoothing of
  sharp edges, the design of the oversampling filter.
- **Anamnesis** (through TESALATOR): `Style.h`, the fonts.
- **New**: the wavetable, the rungler, the pulse and XOR, the LFO, the filter, the reverb, the maths, the panel.

Built with JUCE. Fonts: Marcellus and Space Grotesk (SIL Open Font License, in `plugin/Fonts`).

## Milestones

1. **0.1.0**: the whole instrument with its complete control list, the real panel, the installer. Done.
2. **0.2.0**: factory presets (some with other particledots plugins), level matched. Done.
