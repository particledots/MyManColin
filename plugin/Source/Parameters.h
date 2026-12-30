// Every control of My Man Colin, as Logic sees it.
//
// IMPORTANT: these ids, their order, ranges and menu lists are fixed from the first build (0.1.0) and must never
// change. Saved projects and automation refer to them.
// If something must be added one day, add it at the END with ParameterID version 2.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace McParams
{
    // Osc 1, the wavetable
    inline constexpr const char* pitch1     = "pitch1";
    inline constexpr const char* fine1      = "fine1";
    inline constexpr const char* keys1      = "keys1";
    inline constexpr const char* wave       = "wave";
    inline constexpr const char* xfade      = "xfade";
    inline constexpr const char* cross1     = "cross1";
    inline constexpr const char* lfo1       = "lfo1";
    inline constexpr const char* rung1      = "rung1";
    // Osc 2, the wavefolder
    inline constexpr const char* pitch2     = "pitch2";
    inline constexpr const char* fine2      = "fine2";
    inline constexpr const char* keys2      = "keys2";
    inline constexpr const char* fold       = "fold";
    inline constexpr const char* overtones  = "overtones";
    inline constexpr const char* cross2     = "cross2";
    inline constexpr const char* lfo2       = "lfo2";
    inline constexpr const char* rung2      = "rung2";
    // Rungler
    inline constexpr const char* offset     = "offset";
    inline constexpr const char* hold       = "hold";
    inline constexpr const char* clock      = "clock";
    // LFO
    inline constexpr const char* lfoRate    = "lfoRate";
    inline constexpr const char* lfoWave    = "lfoWave";
    inline constexpr const char* lfoSync    = "lfoSync";
    inline constexpr const char* lfoLength  = "lfoLength";
    // Mixer
    inline constexpr const char* mix1       = "mix1";
    inline constexpr const char* mixPulse   = "mixPulse";
    inline constexpr const char* mixXor     = "mixXor";
    inline constexpr const char* mixNoise   = "mixNoise";
    inline constexpr const char* mix2       = "mix2";
    // Filter
    inline constexpr const char* cut        = "cut";
    inline constexpr const char* reso       = "reso";
    inline constexpr const char* rungFilter = "rungFilter";
    inline constexpr const char* lfoFilter  = "lfoFilter";
    // Play
    inline constexpr const char* play       = "play";
    inline constexpr const char* glide      = "glide";
    inline constexpr const char* attack     = "attack";
    inline constexpr const char* release    = "release";
    // Side chain
    inline constexpr const char* jack       = "jack";
    inline constexpr const char* scGain     = "scGain";
    // Reverb, output, and how it runs
    inline constexpr const char* decay      = "decay";
    inline constexpr const char* reverb     = "reverb";
    inline constexpr const char* grit       = "grit";
    inline constexpr const char* level      = "level";
    inline constexpr const char* restart    = "restart";
    inline constexpr const char* quality    = "quality";

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // How values are written, in Logic and on the panel.
    juce::String percentText (float v);
    juce::String bipolarText (float v);
    juce::String hzText (float hz);
    juce::String pitchText (float midiNote);          // the frequency, with the nearest note (Logic's names: 60 = C3)
    juce::String centText (float semitones);
    juce::String timeText (float knob);               // Attack, Release
    juce::String glideText (float knob);
    juce::String cutText (float knob);
    juce::String gainText (float db);
    juce::String decayText (float knob);
    juce::String levelText (float knob);
}
