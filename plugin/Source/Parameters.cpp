#include "Parameters.h"
#include <colin/Engine.h>

namespace McParams
{

juce::String percentText (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
juce::String bipolarText (float v) { const int p = juce::roundToInt (v * 100.0f); return (p > 0 ? "+" : "") + juce::String (p) + "%"; }

// A number with this many decimals (JUCE's own String (x, 0) means "as many as there are", not none).
static juce::String number (float x, int decimals) { return decimals > 0 ? juce::String (x, decimals) : juce::String (juce::roundToInt (x)); }

juce::String hzText (float hz)
{
    if (hz >= 1000.0f) return juce::String (hz / 1000.0f, 2) + " kHz";
    return number (hz, hz < 10.0f ? 2 : (hz < 100.0f ? 1 : 0)) + " Hz";
}

juce::String pitchText (float note)
{
    const auto hz = hzText (440.0f * std::exp2 ((note - 69.0f) / 12.0f));
    const int n = juce::roundToInt (note);
    if (n < 12) return hz;                                          // below about 16 Hz it is a rhythm, not a note
    return hz + juce::String::fromUTF8 (" \xc2\xb7 ") + juce::MidiMessage::getMidiNoteName (n, true, true, 3);
}

juce::String centText (float semitones)
{
    const int c = juce::roundToInt (semitones * 100.0f);
    return (c > 0 ? "+" : "") + juce::String (c) + " ct";
}

static juce::String secondsText (float s)
{
    return s < 0.9995f ? juce::String (juce::roundToInt (s * 1000.0f)) + " ms" : number (s, s < 10.0f ? 2 : (s < 100.0f ? 1 : 0)) + " s";
}
juce::String timeText (float knob)  { return secondsText (colin::Engine::knobTime (knob)); }
juce::String glideText (float knob) { return knob <= 0.0f ? juce::String ("off") : secondsText (colin::Engine::glideTime (knob)); }
juce::String cutText (float knob)   { return hzText (colin::Engine::cutoffHz (knob)); }
juce::String gainText (float db)    { const float r = std::round (db * 10.0f) / 10.0f; return (r > 0.0f ? "+" : "") + number (r, std::fabs (r) < 0.05f ? 0 : 1) + " dB"; }

juce::String decayText (float knob)
{
    const float s = colin::Reverb::seconds (knob);
    return s < 0.0f ? juce::String ("for ever") : number (s, s < 10.0f ? 1 : 0) + " s";
}

juce::String levelText (float knob)
{
    const float g = colin::levelGain (knob);
    return g <= 0.00001f ? juce::String ("-inf dB") : gainText (juce::Decibels::gainToDecibels (g));
}

namespace
{
    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

    void addFloat (Layout& l, const char* id, const juce::String& name, juce::NormalisableRange<float> range, float def, juce::String (*text) (float))
    {
        l.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, std::move (range), def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([text] (float v, int) { return text (v); })));
    }
    void addAmount (Layout& l, const char* id, const juce::String& name, float def, juce::String (*text) (float) = percentText)
    {
        addFloat (l, id, name, { 0.0f, 1.0f, 0.0f }, def, text);
    }
    void addChoice (Layout& l, const char* id, const juce::String& name, const juce::StringArray& items, int def)
    {
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    }
    void addSwitch (Layout& l, const char* id, const juce::String& name, bool def)
    {
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    Layout l;
    const colin::Params d;                     // the engine's defaults are the first-load sound
    const juce::NormalisableRange<float> pitch { colin::kPitchLow, colin::kPitchHigh, 0.0f }, fine { -1.0f, 1.0f, 0.0f };

    juce::StringArray waves;
    for (int i = 0; i < colin::kNumWaves; ++i) waves.add (juce::String (i + 1) + " " + colin::Tables::waveName (i));
    juce::StringArray lengths;
    for (const auto& x : colin::kLengths) lengths.add (x.name);

    addFloat  (l, pitch1, "Osc 1 Pitch", pitch, d.pitch1, pitchText);
    addFloat  (l, fine1, "Osc 1 Fine", fine, d.fine1, centText);
    addSwitch (l, keys1, "Osc 1 Keys", d.keys1);
    addChoice (l, wave, "Osc 1 Wave", waves, d.wave);
    addAmount (l, xfade, "Osc 1 X-Fade", d.xfade);
    addAmount (l, cross1, "Osc 1 from Osc 2", d.cross1);
    addAmount (l, lfo1, "Osc 1 from LFO", d.lfo1);
    addAmount (l, rung1, "Osc 1 from Rungler", d.rung1);

    addFloat  (l, pitch2, "Osc 2 Pitch", pitch, d.pitch2, pitchText);
    addFloat  (l, fine2, "Osc 2 Fine", fine, d.fine2, centText);
    addSwitch (l, keys2, "Osc 2 Keys", d.keys2);
    addAmount (l, fold, "Osc 2 Fold", d.fold);
    addAmount (l, overtones, "Osc 2 Overtones", d.overtones);
    addAmount (l, cross2, "Osc 2 from Osc 1", d.cross2);
    addAmount (l, lfo2, "Osc 2 from LFO", d.lfo2);
    addAmount (l, rung2, "Osc 2 from Rungler", d.rung2);

    addFloat  (l, offset, "Rungler Offset", { -1.0f, 1.0f, 0.0f }, d.offset, bipolarText);
    addSwitch (l, hold, "Rungler Hold", d.hold);
    addChoice (l, clock, "Rungler Clock", { "LFO", "Osc 2" }, d.clock);

    juce::NormalisableRange<float> rate (0.01f, 50.0f, 0.0f);
    rate.setSkewForCentre (1.0f);
    addFloat  (l, lfoRate, "LFO Rate", rate, d.lfoRate, hzText);
    addChoice (l, lfoWave, "LFO Wave", { "Sine", "Triangle", "Ramp up", "Ramp down", "Square", "Random steps", "Random slopes" }, d.lfoWave);
    addSwitch (l, lfoSync, "LFO Sync", d.lfoSync);
    addChoice (l, lfoLength, "LFO Length", lengths, d.lfoLength);

    addAmount (l, mix1, "Osc 1 Level", d.mix1);
    addAmount (l, mixPulse, "Pulse Level", d.mixPulse);
    addAmount (l, mixXor, "XOR Level", d.mixXor);
    addAmount (l, mixNoise, "Noise Level", d.mixNoise);
    addAmount (l, mix2, "Osc 2 Level", d.mix2);

    addAmount (l, cut, "Filter Cut", d.cut, cutText);
    addAmount (l, reso, "Filter Reso", d.reso);
    addAmount (l, rungFilter, "Filter from Rungler", d.rungFilter);
    addAmount (l, lfoFilter, "Filter from LFO", d.lfoFilter);

    addChoice (l, play, "Play", { "Drone", "Notes" }, d.play);
    addAmount (l, glide, "Glide", d.glide, glideText);
    addAmount (l, attack, "Attack", d.attack, timeText);
    addAmount (l, release, "Release", d.release, timeText);

    addChoice (l, jack, "Side Chain Into", { "Off", "Osc 1 CV", "Osc 2 CV", "Data", "Clock", "Filter in", "Filter CV", "Reverb in" }, d.jack);
    addFloat  (l, scGain, "Side Chain Gain", { -24.0f, 24.0f, 0.0f }, d.scGain, gainText);

    addAmount (l, decay, "Reverb Decay", d.decay, decayText);
    addAmount (l, reverb, "Reverb", d.reverb);
    addAmount (l, grit, "Grit", d.grit);
    addAmount (l, level, "Level", d.level, levelText);
    addSwitch (l, restart, "Restart with Play", d.restart);
    addChoice (l, quality, "Quality", { "2x", "4x", "8x" }, d.quality);
    return l;
}

} // namespace McParams
