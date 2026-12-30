#include "PluginEditor.h"

using namespace McStyle;
using Kind = McSegments::Kind;
using J = juce::Justification;

namespace
{
    // Section geometry (panel units), shared by the controls and the artwork. Same numbers as the approved draft.
    constexpr float kAY = 94.0f, kAH = 232.0f;              // row A: Osc 1, the rungler, Osc 2
    constexpr float kBY = 352.0f, kBH = 138.0f;             // row B: LFO, mixer, filter
    constexpr float kCY = 508.0f, kCH = 140.0f;             // row C: play, side chain, reverb, output
    constexpr float kLane1 = kAY + kAH + 9.0f, kLane2 = kAY + kAH + 18.0f;
    constexpr float kOscW = 296.0f, kOsc1X = 14.0f, kOsc2X = 650.0f, kRungX = 322.0f;
    constexpr float kMixX[5] = { 294.0f, 358.0f, 422.0f, 486.0f, 550.0f };

    // The rungler
    const juce::Rectangle<float> kTrace { 338.0f, kAY + 20.0f, 284.0f, 58.0f };
    constexpr float kStageY = kAY + 116.0f, kStageX = 384.0f, kStageStep = 30.0f;
    constexpr int kShownSteps = 24;
    constexpr float kRungKnobY = kAY + 176.0f;

    const juce::Rectangle<float> kWave1 { kOsc1X + 168.0f, kAY + 22.0f, 114.0f, 56.0f };
    const juce::Rectangle<float> kWave2 { kOsc2X + 14.0f, kAY + 22.0f, 114.0f, 56.0f };
    constexpr float kOutLampX = 868.0f, kOutLampStep = 13.0f, kOutLampY = kCY + 82.0f;
    constexpr float kOutThresholds[5] = { -36.0f, -24.0f, -12.0f, -6.0f, -3.0f };       // dB; the last: the limiter works

    float oscX (bool second, float x) { return second ? kOsc2X + kOscW - x : kOsc1X + x; }     // Osc 2 mirrors Osc 1
    float captionY (float cy, float ring) { return cy + ring + (ring > 20.0f ? 14.0f : 13.0f); }

    juce::Font smallFont() { return font (7.6f, false, 0.3f); }

    void frame (juce::Graphics& g, float x, float y, float w, float h, const juce::String& title, float titleX)
    {
        g.setColour (gold());
        g.drawRoundedRectangle (x, y, w, h, 10.0f, 0.9f);
        const float tw = widthOf (title, capsFont());
        g.setColour (panel());
        g.fillRect (titleX - 6.0f, y - 5.0f, tw + 12.0f, 10.0f);
        textIn (g, title, capsFont(), titleX, y + 4.0f, goldText(), J::centredLeft);
    }
    void frameLeft (juce::Graphics& g, float x, float y, float w, float h, const juce::String& t) { frame (g, x, y, w, h, t, x + 18.0f); }
    void frameRight (juce::Graphics& g, float x, float y, float w, float h, const juce::String& t)
    {
        frame (g, x, y, w, h, t, x + w - 18.0f - widthOf (t, capsFont()));
    }

    void line (juce::Graphics& g, std::initializer_list<juce::Point<float>> pts, bool arrow = false)
    {
        juce::Path p;
        juce::Point<float> before, last;
        bool first = true;
        for (const auto& q : pts)
        {
            if (first) p.startNewSubPath (q); else p.lineTo (q);
            first = false;
            before = last;
            last = q;
        }
        if (arrow)
        {
            const auto d = (last - before) / juce::jmax (0.001f, last.getDistanceFrom (before));
            const juce::Point<float> side (-d.y * 3.0f, d.x * 3.0f), back = last - d * 5.0f;
            p.startNewSubPath (back + side);
            p.lineTo (last);
            p.lineTo (back - side);
        }
        g.setColour (gold());
        g.strokePath (p, juce::PathStrokeType (0.9f));
    }
    // A horizontal line that hops over the lines it crosses.
    void hopLine (juce::Graphics& g, float x1, float x2, float y, std::initializer_list<float> crossings)
    {
        juce::Path p;
        p.startNewSubPath (x1, y);
        for (float x : crossings)
        {
            p.lineTo (x - 4.0f, y);
            p.addCentredArc (x, y, 4.0f, 4.0f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi);
        }
        p.lineTo (x2, y);
        g.setColour (gold());
        g.strokePath (p, juce::PathStrokeType (0.9f));
    }
    void faintLine (juce::Graphics& g, float x1, float y1, float x2, float y2)
    {
        g.setColour (juce::Colour (0xFF3A3226));
        g.drawLine (x1, y1, x2, y2, 0.7f);
    }
    void picture (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colour (0xFF0F0F11));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (gold().withAlpha (0.45f));
        g.drawRoundedRectangle (r, 4.0f, 0.8f);
    }
    void label (juce::Graphics& g, const char* s, float x, float y, juce::Colour c = text()) { textIn (g, s, labelFont(), x, y, c, J::centred); }
    void rowTitle (juce::Graphics& g, const char* s, float x, float y, J j = J::centred) { textIn (g, s, font (9.5f, false, 1.5f), x, y, goldText(), j); }
    void smallText (juce::Graphics& g, const char* s, float x, float y) { textIn (g, juce::String::fromUTF8 (s), smallFont(), x, y, muted(), J::centred); }

    // Two cycles of a wave, as a line in a box.
    template <class Fn>
    void waveLine (juce::Graphics& g, juce::Rectangle<float> box, Fn&& at)
    {
        juce::Path p;
        const int n = 2 * (juce::roundToInt (box.getWidth()) - 8);
        for (int i = 0; i <= n; ++i)
        {
            const float ph = 2.0f * (float) i / (float) n, v = juce::jlimit (-1.12f, 1.12f, at (ph - std::floor (ph)));
            const juce::Point<float> q (box.getX() + 4.0f + 0.5f * (float) i, box.getCentreY() - v * box.getHeight() * 0.40f);
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (text().withAlpha (0.85f));
        g.strokePath (p, juce::PathStrokeType (1.2f));
    }
}

// ================================================================================================ panel

// A preset in the Preset menu; one made for another particledots plugin says which.
static juce::String presetText (int i)
{
    const auto& info = colin::presets::kInfo[i];
    return juce::String (info.name) + (info.with[0] != 0 ? juce::String::fromUTF8 (" \xc2\xb7 with ") + info.with : juce::String());
}

ColinPanel::ColinPanel (ColinAudioProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    using namespace McParams;
    using P = colin::Params;
    now = proc.readParams();

    // The fixed artwork, drawn once into a stored picture
    backdrop.setBounds (0, 0, panelW, panelH);
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    // Header and preset row
    for (int i = 0; i < ColinAudioProcessor::kNumZooms; ++i)
        zoomMenu.addItem (juce::String (juce::roundToInt (ColinAudioProcessor::kZooms[i] * 100.0f)) + "%", i + 1);
    zoomMenu.setSelectedId (proc.getZoom() + 1, juce::dontSendNotification);
    zoomMenu.setBounds (868, 15, 72, 20);
    zoomMenu.setName ("Zoom");
    zoomMenu.onChange = [this]
    {
        const int z = zoomMenu.getSelectedId() - 1;
        if (z >= 0 && onZoomChosen) onZoomChosen (z);
    };
    addAndMakeVisible (zoomMenu);

    // Choosing a preset always works, also the one shown when the knobs have moved since: the menu goes back to "nothing
    // chosen" and only shows the name.
    presetMenu.setName ("Preset");
    for (int i = 0; i < colin::presets::kNumPresets; ++i) presetMenu.addItem (presetText (i), i + 1);
    updatePresetMenu();
    presetMenu.setBounds (76, 52, 330, 20);
    presetMenu.onChange = [this]
    {
        if (presetMenu.getSelectedId() < 1) return;
        proc.setCurrentProgram (presetMenu.getSelectedId() - 1);
        presetMenu.setSelectedId (0, juce::dontSendNotification);
        updatePresetMenu();
        proc.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withProgramChanged (true));
    };
    addAndMakeVisible (presetMenu);
    segs (restart, { "RESTART WITH PLAY" }, { 451, 54, McSegments::optionWidth ("RESTART WITH PLAY"), 17 }, Kind::Option);
    qualityMenu = &menu (quality, "Quality", { 828, 52, 112, 20 });
    qualityMenu->changeItemText (3, "8x heavy");

    // The oscillators; Osc 2 mirrors Osc 1
    auto pct = [] (float P::* m) { return [m] (const P& s) { return percentText (s.*m); }; };
    dial (pitch1, "PITCH", oscX (false, 56), kAY + 58, 31, [] (const P& s) { return pitchText (s.pitch1); });
    dial (pitch2, "PITCH", oscX (true, 56), kAY + 58, 31, [] (const P& s) { return pitchText (s.pitch2); });
    dial (fine1, "FINE", oscX (false, 130), kAY + 42, 15, [] (const P& s) { return centText (s.fine1); }, true);
    dial (fine2, "FINE", oscX (true, 130), kAY + 42, 15, [] (const P& s) { return centText (s.fine2); }, true);
    const float keysW = McSegments::optionWidth ("KEYS");
    segs (keys1, { "KEYS" }, { oscX (false, 130) - 29, kAY + 92, keysW, 16 }, Kind::Option);
    segs (keys2, { "KEYS" }, { oscX (true, 130) - 29, kAY + 92, keysW, 16 }, Kind::Option);
    constexpr float ky = kAY + 170.0f;
    dial (McParams::wave, "WAVE", oscX (false, 34), ky, 17, [] (const P& s) { return juce::String (colin::Tables::waveName (s.wave)); });
    dial (xfade, "X-FADE", oscX (false, 86), ky, 17, pct (&P::xfade));
    dial (cross1, "", oscX (false, 154), ky, 17, pct (&P::cross1));
    dial (lfo1, "LFO", oscX (false, 208), ky, 17, pct (&P::lfo1));
    dial (rung1, "RUNGLER", oscX (false, 262), ky, 17, pct (&P::rung1));
    dial (fold, "FOLD", oscX (true, 34), ky, 17, pct (&P::fold));
    dial (overtones, "OVERTONES", oscX (true, 86), ky, 17, pct (&P::overtones));
    dial (cross2, "", oscX (true, 154), ky, 17, pct (&P::cross2));
    dial (lfo2, "LFO", oscX (true, 208), ky, 17, pct (&P::lfo2));
    dial (rung2, "RUNGLER", oscX (true, 262), ky, 17, pct (&P::rung2));
    // these two change their name when the side chain is plugged in instead of the other oscillator
    caption (cross1, [this] { return juce::String (now.jack == colin::JackOsc1Cv ? "SIDE CH" : "OSC 2"); }, oscX (false, 154), ky + 30, 26);
    caption (cross2, [this] { return juce::String (now.jack == colin::JackOsc2Cv ? "SIDE CH" : "OSC 1"); }, oscX (true, 154), ky + 30, 26);

    // The rungler
    dial (offset, "OFFSET", 362, kRungKnobY, 17, [] (const P& s) { return bipolarText (s.offset); }, true);
    {
        auto* hp = dynamic_cast<juce::RangedAudioParameter*> (proc.getValueTreeState().getParameter (hold));
        auto b = std::make_unique<McButton> (*hp);
        b->setBounds (425, juce::roundToInt (kRungKnobY) - 15, 30, 30);
        b->setName (hold);
        addAndMakeVisible (*b);
        byId.push_back ({ hold, b.get() });
        owned.push_back (std::move (b));
    }
    segs (McParams::clock, { "LFO", "OSC 2" }, { 510, kRungKnobY - 8, 108, 20 }, Kind::Pill);

    // LFO
    dial (lfoRate, "RATE", 54, kBY + 48, 22, [] (const P& s) { return hzText (s.lfoRate); });
    menu (lfoWave, "LFO wave", { 100, kBY + 34, 130, 20 });
    segs (lfoSync, { "SYNC" }, { 97, kBY + 68, McSegments::optionWidth ("SYNC"), 16 }, Kind::Option);
    menu (lfoLength, "LFO length", { 100, kBY + 109, 130, 20 });

    // Mixer, filter
    dial (mix1, "OSC 1", kMixX[0], kBY + 42, 18, pct (&P::mix1));
    dial (mixPulse, "PULSE", kMixX[1], kBY + 42, 18, pct (&P::mixPulse));
    dial (mixXor, "XOR", kMixX[2], kBY + 42, 18, pct (&P::mixXor));
    dial (mixNoise, "NOISE", kMixX[3], kBY + 42, 18, pct (&P::mixNoise));
    dial (mix2, "OSC 2", kMixX[4], kBY + 42, 18, pct (&P::mix2));
    dial (rungFilter, "RUNGLER", 650, kBY + 46, 18, pct (&P::rungFilter));
    dial (cut, "CUT", 732, kBY + 52, 29, [] (const P& s) { return cutText (s.cut); });
    dial (reso, "RESO", 812, kBY + 46, 20, pct (&P::reso));
    dial (lfoFilter, "LFO", 892, kBY + 46, 18, pct (&P::lfoFilter));

    // Play, side chain
    segs (play, { "DRONE", "NOTES" }, { 30, kCY + 18, 142, 20 }, Kind::Pill);
    dial (glide, "GLIDE", 88, kCY + 68, 17, [] (const P& s) { return glideText (s.glide); });
    dial (attack, "ATTACK", 159, kCY + 68, 17, [] (const P& s) { return timeText (s.attack); });
    dial (release, "RELEASE", 230, kCY + 68, 17, [] (const P& s) { return timeText (s.release); });
    menu (jack, "Side chain into", { 332, kCY + 34, 118, 20 });
    dial (scGain, "GAIN", 391, kCY + 88, 15, [] (const P& s) { return gainText (s.scGain); }, true);

    // Reverb, output
    dial (decay, "DECAY", 526, kCY + 58, 22, [] (const P& s) { return decayText (s.decay); });
    dial (reverb, "REVERB", 612, kCY + 58, 22, pct (&P::reverb));
    dial (grit, "GRIT", 728, kCY + 58, 22, pct (&P::grit));
    dial (level, "LEVEL", 812, kCY + 58, 22, [] (const P& s) { return levelText (s.level); });

    // ---------------------------------------------------------------- the live parts
    // The rungler's last steps, newest on the right
    lives.push_back ({ "trace", kTrace.expanded (1.0f),
                       [this] { return juce::String (proc.getEngine().stepCount()); },
                       [this] (juce::Graphics& g, const juce::String& s)
                       {
                           const auto count = (unsigned) s.getLargeIntValue();
                           const int have = (int) juce::jmin (count, (unsigned) kShownSteps);
                           if (have == 0) return;
                           const float w = (kTrace.getWidth() - 10.0f) / (float) kShownSteps;
                           auto y = [] (int step) { return kTrace.getBottom() - 7.0f - 6.3f * (float) step; };
                           juce::Path path;
                           float x = kTrace.getX() + 5.0f + w * (float) (kShownSteps - have);
                           int step = 0;
                           for (int i = 0; i < have; ++i)
                           {
                               step = juce::jlimit (0, 7, proc.getEngine().stepAt (count - (unsigned) (have - i)));
                               if (i == 0) path.startNewSubPath (x, y (step)); else path.lineTo (x, y (step));
                               x += w;
                               path.lineTo (x, y (step));
                           }
                           g.setColour (text().withAlpha (0.9f));
                           g.strokePath (path, juce::PathStrokeType (1.3f));
                           g.setColour (McStyle::lamp());
                           g.fillEllipse (x - 2.6f, y (step) - 2.6f, 5.2f, 5.2f);
                       }, {} });
    // The eight stages
    lives.push_back ({ "stages", { kStageX - 10.0f, kStageY - 10.0f, 7.0f * kStageStep + 20.0f, 20.0f },
                       [this] { return juce::String (proc.getEngine().bits()); },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           const int bits = s.getIntValue();
                           for (int i = 0; i < 8; ++i)
                           {
                               const bool on = ((bits >> i) & 1) != 0;
                               drawLamp (g, kStageX + kStageStep * (float) i, kStageY, on, on ? 3.2f : 3.0f);
                           }
                       }, {} });
    // The waves as they are set (before modulation)
    lives.push_back ({ "wave1", kWave1.expanded (1.0f),
                       [this] { return juce::String (now.wave) + " " + juce::String (now.xfade, 3); },
                       [this] (juce::Graphics& g, const juce::String&)
                       {
                           const auto& t = colin::Tables::get();
                           waveLine (g, kWave1, [&] (float x) { return t.wave1 (now.wave, now.xfade, 3, x); });
                       }, {} });
    lives.push_back ({ "wave2", kWave2.expanded (1.0f),
                       [this] { return juce::String (now.fold, 3) + " " + juce::String (now.overtones, 3); },
                       [this] (juce::Graphics& g, const juce::String&)
                       {
                           const auto& t = colin::Tables::get();
                           const auto o = colin::Tables::overtones (now.overtones);
                           const float k = colin::Tables::foldGain (now.fold);
                           waveLine (g, kWave2, [&] (float x) { return (float) colin::Folder::f ((double) (k * t.wave2 (o, x))); });
                       }, {} });
    // The LFO's lamp: as bright as the LFO is high
    lives.push_back ({ "lfoLamp", { 14.0f + 3.0f, kBY + 15.0f, 14.0f, 14.0f },
                       [this] { return juce::String (juce::jlimit (0, 10, juce::roundToInt (5.0f + 5.0f * proc.getEngine().lfoValue()))); },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           drawLamp (g, 24.0f, kBY + 22.0f, false, 2.6f);
                           drawLamp (g, 24.0f, kBY + 22.0f, true, 2.6f, 0.1f * (float) s.getIntValue());
                       }, {} });
    // The side chain's lamp: lit while sound arrives
    lives.push_back ({ "scLamp", { 418.0f, kCY + 80.0f, 32.0f, 16.0f },
                       [this] { return juce::String (sideLevel > 0.003f ? "on" : "off") + (isDimmed (scGain) ? "d" : ""); },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           const float a = s.endsWithChar ('d') ? dimAlpha : 1.0f;
                           const bool on = s.startsWith ("on");
                           drawLamp (g, 425.0f, kCY + 88.0f, on, on ? 3.0f : 2.8f, a);
                           textIn (g, "IN", font (8.5f, false, 0.6f), 434.0f, kCY + 91.0f, muted().withMultipliedAlpha (a), J::centredLeft);
                       }, {} });
    // The output lamps; the last one means that the limiter is working
    lives.push_back ({ "output", { kOutLampX - 7.0f, kOutLampY - 7.0f, 4.0f * kOutLampStep + 14.0f, 14.0f },
                       [this]
                       {
                           const float db = juce::Decibels::gainToDecibels (outLevel, -100.0f);
                           int n = 0;
                           while (n < 5 && db > kOutThresholds[n]) ++n;
                           return juce::String (n);
                       },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           for (int i = 0; i < 5; ++i)
                               drawLamp (g, kOutLampX + kOutLampStep * (float) i, kOutLampY, i < s.getIntValue(), 2.6f);
                       }, {} });
    // "LENGTH" dims with its menu
    lives.push_back ({ "lengthTitle", { 98.0f, kBY + 93.0f, 60.0f, 13.0f },
                       [this] { return juce::String (isDimmed (lfoLength) ? "d" : "l"); },
                       [] (juce::Graphics& g, const juce::String& s)
                       {
                           textIn (g, "LENGTH", font (9.5f, false, 1.5f), 100.0f, kBY + 103.0f,
                                   goldText().withMultipliedAlpha (s == "d" ? dimAlpha : 1.0f), J::centredLeft);
                       }, {} });

    timerCallback();
    startTimerHz (30);
}

ColinPanel::~ColinPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

juce::Component* ColinPanel::findControl (const juce::String& id) const
{
    for (const auto& [name, c] : byId)
        if (name == id) return c;
    return nullptr;
}

juce::String ColinPanel::shownText (const juce::String& id) const
{
    for (const auto& l : lives)
        if (l.id == id) return l.shown.trimEnd();
    return {};
}

McKnob& ColinPanel::knob (const char* id, float cx, float cy, float ring, bool zeroInMiddle)
{
    auto k = std::make_unique<McKnob> (proc.getValueTreeState(), id);
    // the bounds hold the gold range arc too (it is drawn by the knob, so it dims with it)
    k->setBounds (juce::Rectangle<float> (cx - ring - 2.0f, cy - ring - 2.0f, 2.0f * ring + 4.0f, 2.0f * ring + 4.0f).toNearestInt());
    k->setName (id);
    k->zeroInMiddle = zeroInMiddle;
    addAndMakeVisible (*k);
    auto& r = *k;
    byId.push_back ({ id, k.get() });
    owned.push_back (std::move (k));
    return r;
}

McSegments& ColinPanel::segs (const char* id, juce::StringArray labels, juce::Rectangle<float> r, Kind kind)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.getValueTreeState().getParameter (id));
    jassert (p != nullptr);
    auto s = std::make_unique<McSegments> (*p, std::move (labels), kind);
    s->setBounds (r.toNearestInt());
    s->setName (id);
    addAndMakeVisible (*s);
    auto& ref = *s;
    byId.push_back ({ id, s.get() });
    owned.push_back (std::move (s));
    return ref;
}

McMenu& ColinPanel::menu (const char* id, const juce::String& name, juce::Rectangle<float> r)
{
    auto m = std::make_unique<McMenu> (proc.getValueTreeState(), id, name);
    m->setBounds (r.toNearestInt());
    addAndMakeVisible (*m);
    auto& ref = *m;
    byId.push_back ({ id, m.get() });
    owned.push_back (std::move (m));
    return ref;
}

void ColinPanel::dial (const char* id, const char* name, float cx, float cy, float ring,
                       std::function<juce::String (const colin::Params&)> textOf, bool zeroInMiddle)
{
    knob (id, cx, cy, ring, zeroInMiddle);
    const float y = captionY (cy, ring);
    const juce::String words (name);
    if (words.isNotEmpty())
        caption (id, [words] { return words; }, cx, y, 0.5f * widthOf (words, labelFont()) + 2.0f);
    value (id, cx, y + 12.0f, ring > 28.0f ? 48.0f : 26.0f, [this, textOf] { return textOf (now); });
}

// A control's name centred on cx with its baseline at y, dimmed with its control.
void ColinPanel::caption (const char* id, std::function<juce::String()> words, float cx, float y, float halfWidth)
{
    const juce::String owner (id);
    lives.push_back ({ owner + "/name", { cx - halfWidth, y - 10.0f, 2.0f * halfWidth, 12.0f },
                       [this, owner, words] { return words() + (isDimmed (owner) ? "\n" : ""); },
                       [cx, y] (juce::Graphics& g, const juce::String& s)
                       {
                           textIn (g, s.trimEnd(), labelFont(), cx, y, text().withMultipliedAlpha (s.endsWithChar ('\n') ? dimAlpha : 1.0f), J::centred);
                       }, {} });
}

// A value text centred on cx with its baseline at y, dimmed with its control.
void ColinPanel::value (const char* id, float cx, float y, float halfWidth, std::function<juce::String()> textNow)
{
    const juce::String name (id);
    lives.push_back ({ name, { cx - halfWidth, y - 9.0f, 2.0f * halfWidth, 12.0f },
                       [this, name, textNow] { return textNow() + (isDimmed (name) ? "\n" : ""); },
                       [cx, y] (juce::Graphics& g, const juce::String& s)
                       {
                           textIn (g, s.trimEnd(), font (9.5f, false, 0.3f), cx, y, muted().withMultipliedAlpha (s.endsWithChar ('\n') ? dimAlpha : 1.0f), J::centred);
                       }, {} });
}

void ColinPanel::attachPopups (juce::Component* parent)
{
    for (auto& c : owned)
        if (auto* k = dynamic_cast<McKnob*> (c.get()))
            k->setPopupDisplayEnabled (true, true, parent);
}

bool ColinPanel::isDimmed (const juce::String& id) const
{
    auto* c = findControl (id);
    return c != nullptr && dimOf (*c) < 1.0f;
}

// A control that does nothing at the moment is dimmed (it still works, so it can be set up in advance).
void ColinPanel::updateDimming()
{
    auto dim = [this] (const char* id, bool off)
    {
        if (auto* c = findControl (id)) setDim (*c, off);
    };
    using namespace McParams;
    dim (lfoRate, now.lfoSync);
    dim (lfoLength, ! now.lfoSync);
    dim (glide, ! now.keys1 && ! now.keys2);
    dim (attack, now.play == colin::PlayDrone);
    dim (release, now.play == colin::PlayDrone);
    dim (scGain, now.jack == colin::JackOff);
    dim (McParams::clock, now.jack == colin::JackClock);
    for (const char* id : { mix1, mixPulse, mixXor, mixNoise, mix2 }) dim (id, now.jack == colin::JackFilterIn);
    dim (decay, now.reverb <= 0.0f);
}

juce::Array<juce::Rectangle<int>> ColinPanel::liveAreas() const
{
    juce::Array<juce::Rectangle<int>> a;
    for (const auto& l : lives) a.add (l.area.getSmallestIntegerContainer());
    return a;
}

// The preset chosen last, on the panel or in Logic's own list; "Custom" for a project saved before there were presets.
void ColinPanel::updatePresetMenu()
{
    presetInMenu = proc.shownPreset();
    presetMenu.setTextWhenNothingSelected (presetInMenu >= 0 ? presetText (presetInMenu) : juce::String ("Custom"));
    presetMenu.repaint();
}

void ColinPanel::timerCallback()
{
    now = proc.readParams();
    if (proc.shownPreset() != presetInMenu) updatePresetMenu();
    {
        const auto t = qualityMenu->getItemText (qualityMenu->getSelectedItemIndex());     // "8x heavy" also on the closed menu
        if (t.isNotEmpty() && qualityMenu->getText() != t) qualityMenu->setText (t, juce::dontSendNotification);
    }
    updateDimming();
    outLevel = std::max (proc.getEngine().takeOutputPeak(), outLevel * 0.82f);
    sideLevel = std::max (proc.getEngine().takeSidechainPeak(), sideLevel * 0.82f);
    tickAreas.clearQuick();
    for (auto& l : lives)
    {
        const auto s = l.state();
        if (s != l.shown)
        {
            l.shown = s;
            tickAreas.add (l.area.getSmallestIntegerContainer());
            repaint (tickAreas.getLast());
        }
    }
}

void ColinPanel::paintOverChildren (juce::Graphics& g)
{
    for (const auto& l : lives)
        if (g.clipRegionIntersects (l.area.getSmallestIntegerContainer()))
            l.draw (g, l.shown);
}

// ------------------------------------------------------------------------------------------------ fixed artwork

std::vector<juce::Rectangle<float>> ColinPanel::textBoxes()
{
    std::vector<juce::Rectangle<float>> boxes;
    textLog() = &boxes;
    juce::Image img (juce::Image::ARGB, panelW, panelH, true);
    juce::Graphics g (img);
    paintArt (g);
    for (const auto& l : lives)
        l.draw (g, l.shown);
    textLog() = nullptr;
    return boxes;
}

void ColinPanel::paintArt (juce::Graphics& g)
{
    const auto dotted = juce::String::fromUTF8 (" \xc2\xb7 ");
    g.setColour (panel());
    g.fillRoundedRectangle (0.0f, 0.0f, (float) panelW, (float) panelH, 12.0f);

    // Header and preset row
    textIn (g, titleText, titleFont(), 480.0f, titleBaseline, goldText(), J::centred);
    g.setColour (gold());
    g.fillRect (200.0f, 24.6f, ornamentLeftEnd - 200.0f, 0.8f);
    g.fillRect (ornamentRightStart, 24.6f, 760.0f - ornamentRightStart, 0.8f);
    g.fillEllipse (198.2f, 23.2f, 3.6f, 3.6f);
    g.fillEllipse (758.2f, 23.2f, 3.6f, 3.6f);
    textIn (g, "PARTICLEDOTS", font (11.0f, false, 2.2f), 22.0f, 29.0f, muted(), J::centredLeft);
    textIn (g, "ZOOM", font (9.0f, false, 1.2f), 858.0f, 29.0f, muted(), J::centredRight);
    textIn (g, "PRESET", font (10.0f, false, 1.5f), 22.0f, 66.0f, goldText(), J::centredLeft);
    textIn (g, "QUALITY", font (10.0f, false, 1.5f), 818.0f, 66.0f, goldText(), J::centredRight);

    // Flow lines between the sections
    const float aBottom = kAY + kAH;
    line (g, { { kMixX[0], aBottom }, { kMixX[0], kBY } }, true);                          // Osc 1 to its level
    line (g, { { kMixX[2], aBottom }, { kMixX[2], kBY } }, true);                          // the XOR bit to its level
    line (g, { { 620.0f, aBottom }, { 620.0f, kBY } }, true);                              // the rungler to the filter
    line (g, { { 664.0f, aBottom }, { 664.0f, kLane2 } });                                 // Osc 2 to its level
    hopLine (g, kMixX[4], 664.0f, kLane2, { 620.0f });
    line (g, { { kMixX[4], kLane2 }, { kMixX[4], kBY } }, true);
    line (g, { { 228.0f, kBY }, { 228.0f, kLane1 } });                                     // the LFO to the clock switch
    hopLine (g, 228.0f, 500.0f, kLane1, { kMixX[0], kMixX[2] });
    line (g, { { 500.0f, kLane1 }, { 500.0f, kRungKnobY + 2.0f }, { 510.0f, kRungKnobY + 2.0f } });
    line (g, { { 588.0f, kBY + 90.0f }, { 600.0f, kBY + 90.0f } }, true);                  // mixer, filter, reverb, output
    line (g, { { 640.0f, kBY + kBH }, { 640.0f, kCY } }, true);
    line (g, { { 668.0f, kCY + 56.0f }, { 680.0f, kCY + 56.0f } }, true);

    // The oscillators
    frameLeft (g, kOsc1X, kAY, kOscW, kAH, "OSC 1" + dotted + "WAVETABLE");
    frameRight (g, kOsc2X, kAY, kOscW, kAH, "OSC 2" + dotted + "WAVEFOLDER");
    picture (g, kWave1);
    picture (g, kWave2);
    for (bool second : { false, true })
    {
        rowTitle (g, "SHAPE", oscX (second, 60), kAY + 140);
        rowTitle (g, "MODULATED BY", oscX (second, 208), kAY + 140);
        faintLine (g, oscX (second, 125), kAY + 134, oscX (second, 125), kAY + 216);
    }

    // The rungler
    frameLeft (g, kRungX, kAY, 316.0f, kAH, "RUNGLER" + dotted + "LIVE");
    picture (g, kTrace);
    g.setColour (text().withAlpha (0.07f));
    for (int i = 0; i < 8; ++i)
        g.fillRect (kTrace.getX() + 4.0f, kTrace.getBottom() - 7.3f - 6.3f * (float) i, kTrace.getWidth() - 8.0f, 0.6f);
    line (g, { { kOsc1X + kOscW, kStageY }, { 349.0f, kStageY } }, true);
    textIn (g, "DATA", font (8.5f, false, 0.6f), 327.0f, kStageY - 6.0f, muted(), J::centredLeft);
    g.setColour (gold());
    g.drawEllipse (349.0f, kStageY - 8.0f, 16.0f, 16.0f, 0.9f);
    line (g, { { 353.0f, kStageY }, { 361.0f, kStageY } });
    line (g, { { 357.0f, kStageY - 4.0f }, { 357.0f, kStageY + 4.0f } });
    line (g, { { 365.0f, kStageY }, { kStageX - 10.0f, kStageY } });
    for (int i = 0; i < 8; ++i)
    {
        const float x = kStageX + kStageStep * (float) i;
        const juce::Rectangle<float> r (x - 10.0f, kStageY - 10.0f, 20.0f, 20.0f);
        g.setColour (juce::Colour (0xFF0F0F11));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (gold());
        g.drawRoundedRectangle (r, 3.0f, 0.8f);
        if (i > 0) line (g, { { x - 20.0f, kStageY }, { x - 10.0f, kStageY } });
    }
    const float l3 = kStageX + 5.0f * kStageStep - 10.0f, l8 = kStageX + 7.0f * kStageStep + 10.0f, mid = kStageX + 6.0f * kStageStep;
    line (g, { { l3, kStageY - 13 }, { l3, kStageY - 17 }, { l8, kStageY - 17 }, { l8, kStageY - 13 } });
    line (g, { { mid, kStageY - 17 }, { mid, kTrace.getBottom() } }, true);
    textIn (g, "LAST 3 = 8 STEPS", font (8.5f, false, 0.6f), l3 - 6.0f, kStageY - 20.0f, muted(), J::centredRight);
    line (g, { { l8, kStageY }, { 614.0f, kStageY }, { 614.0f, kStageY + 20 }, { 357.0f, kStageY + 20 }, { 357.0f, kStageY + 8 } }, true);
    textIn (g, "8TH STAGE BACK IN", font (8.5f, false, 0.6f), 480.0f, kStageY + 30.0f, muted(), J::centred);
    label (g, "HOLD", 440.0f, kRungKnobY + 30.0f);
    rowTitle (g, "CLOCK", 564.0f, kRungKnobY - 14.0f);
    line (g, { { kOsc2X, kRungKnobY + 2.0f }, { 618.0f, kRungKnobY + 2.0f } }, true);
    line (g, { { kRungX, kAY + 207 }, { kOsc1X + kOscW, kAY + 207 } }, true);
    line (g, { { kRungX + 316.0f, kAY + 207 }, { kOsc2X, kAY + 207 } }, true);

    // LFO, mixer, filter
    frameLeft (g, 14.0f, kBY, 232.0f, kBH, "LFO");
    rowTitle (g, "WAVE", 100, kBY + 28, J::centredLeft);
    frame (g, 258.0f, kBY, 330.0f, kBH, "MIXER", 462.0f);
    faintLine (g, 276, kBY + 101, 570, kBY + 101);
    smallText (g, "PULSE: OSC 1 COMPARED WITH OSC 2 \xc2\xb7 XOR: DATA AGAINST THE 8TH STAGE", 423, kBY + kBH - 12);
    frameRight (g, 600.0f, kBY, 346.0f, kBH, "FILTER" + dotted + "LOW PASS");
    smallText (g, "SINGS ABOVE 90%", 812, kBY + kBH - 14);

    // Play, side chain, reverb, output
    frameLeft (g, 14.0f, kCY, 290.0f, kCH, "PLAY");
    smallText (g, "KEYS ON: NOTES MOVE THE PITCH, C3 = AS THE KNOB IS SET", 159, kCY + 128);
    frameLeft (g, 316.0f, kCY, 150.0f, kCH, "SIDE CHAIN");
    rowTitle (g, "PLUG INTO", 332, kCY + 28, J::centredLeft);
    frameLeft (g, 478.0f, kCY, 190.0f, kCH, "REVERB");
    smallText (g, "TOP OF DECAY = FOR EVER", 573, kCY + 128);
    frameRight (g, 680.0f, kCY, 266.0f, kCH, "OUTPUT");
    drawLamp (g, 868.0f, kCY + 40.5f, true, 2.6f);
    label (g, "LIMIT", 896, kCY + 44);
    smallText (g, "ALWAYS ON", 892, kCY + 58);
    label (g, "OUT", 894, kCY + 100);
}

// ================================================================================================ editor

ColinAudioProcessorEditor::ColinAudioProcessorEditor (ColinAudioProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, panelW, panelH);
    panel.attachPopups (this);
    panel.onZoomChosen = [this] (int z) { applyZoom (z); };
    setResizable (false, false);
    applyZoom (proc.getZoom());
}

void ColinAudioProcessorEditor::applyZoom (int z)
{
    proc.setZoom (z);
    const float s = ColinAudioProcessor::kZooms[proc.getZoom()];
    setSize (juce::roundToInt ((float) panelW * s), juce::roundToInt ((float) panelH * s));
}

void ColinAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (window());
}

void ColinAudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / (float) panelW;
    panel.setTransform (juce::AffineTransform::scale (s));
}
