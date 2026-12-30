# Changelog

## 0.2.0 — milestone 2 (tested in Logic 2026-12-29: works; the other Mac not reported yet)

- 20 factory presets beside Init, on the panel and in Logic's own list: drones, rungler patterns, five loops, tempo-synced, playable and
  noisy ones, and four made for Furious Bongos, 8-Bit Cyfucked, Betongeist and Anamnesis. All as loud as Init within 1 dB.
- A preset never changes Restart with Play or Quality. It starts from the beginning when it is chosen.
- The chosen preset is saved with the project. Projects saved by 0.1.0 open as they were and say Custom.
- The sound engine and the 44 controls are unchanged: checked against a frozen copy of the 0.1.0 engine.

## 0.1.0 — milestone 1 (tested in Logic on both Macs 2026-12-29: works)

- The whole instrument: Osc 1 (16 waves, X-fade), Osc 2 (Fold, Overtones), each bent by the other, the LFO and the rungler.
- The rungler: 8 stages, data from Osc 1, clock from Osc 2 or the LFO, Offset, Hold.
- Mixer with Pulse, XOR and Noise; low-pass filter that sings; LFO with 7 shapes and tempo Sync.
- Drone or Notes, Keys per oscillator, Glide, Attack, Release.
- Side chain into any of seven "jacks".
- Reverb up to for ever, Grit, Level, a last limiter that is always on.
- Restart with Play: the same bars bounce the same. Quality 2x / 4x / 8x heavy.
- The panel as approved, with the title My Man Colin.
- The complete control list (44 controls) is fixed from this version: `check/golden/layout-0.1.0.txt`. A project saved by 0.1.0
  is stored in `check/golden/state-0.1.0.xml` and restored by every later version's check.
