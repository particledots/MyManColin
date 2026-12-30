// ColinCheck: runs the plugin layer without a host.
//
//   1. The list of controls is exactly the stored one (golden/layout-0.1.0.txt: ids, order, version, ranges, defaults,
//      menu lists). From 0.1.0 on nothing may be renamed, reordered, re-ranged or removed; new controls only at the end.
//   2. Saved projects: this version's state comes back exactly (with the zoom), and a project saved by every earlier
//      version (golden/state-<version>.xml, written once by that version) loads with every control as it was saved.
//      A project saved by 0.1.0 plays, sample for sample, what the frozen 0.1.0 engine plays, and its preset reads "Custom".
//   3. Init sets every control to its default except Restart with Play and Quality. Every other preset sets what the engine's
//      list says, never those two; the chosen one is saved with the project; opening a project never loads one; a preset
//      chosen at any moment starts with the same pattern.
//   4. It drones without a note; the same bounce twice is the same, sample for sample, also after other playing.
//   5. MIDI, Logic's tempo and the side chain arrive.
//   6. The panel: opens at every zoom with the right window size; the title fits between its ornaments (measured in the
//      drawn pixels); every text fits, none touches another or a control; no controls overlap; every menu entry fits; the
//      right things are dimmed; Hold, Zoom, Preset and Quality work; every control is there.
//   7. Drawing: the fixed artwork is a stored picture; the live update costs much less than drawing the whole panel.
//   8. Heavy random automation through the plugin stays bounded.
//   9. CPU of the whole plugin layer.
//
// The build workflow runs it on every push and fails if any check fails. "--snapshot <folder>" writes panel pictures.

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <colin010/Engine.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <random>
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

static constexpr int kShippedControls = 44;                   // 0.1.0
static const char* const kVersions[] = { "0.1.0", "0.2.0" };           // every version whose saved state is stored in golden/

static std::vector<juce::RangedAudioParameter*> allParams (ColinAudioProcessor& proc)
{
    std::vector<juce::RangedAudioParameter*> v;
    for (auto* base : proc.getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
            v.push_back (p);
    return v;
}

static float realValue (juce::RangedAudioParameter* p) { return p->convertFrom0to1 (p->getValue()); }
static void setReal (juce::RangedAudioParameter* p, float v) { p->setValueNotifyingHost (p->convertTo0to1 (v)); }
static juce::RangedAudioParameter* param (ColinAudioProcessor& proc, const char* id)
{
    return dynamic_cast<juce::RangedAudioParameter*> (proc.getValueTreeState().getParameter (id));
}
static void set (ColinAudioProcessor& proc, const char* id, float v) { setReal (param (proc, id), v); }

// ------------------------------------------------------------------------------------------------ 1. the control list

static juce::StringArray dumpLayout (ColinAudioProcessor& proc)
{
    juce::StringArray lines;
    int i = 0;
    for (auto* p : allParams (proc))
    {
        const auto& r = p->getNormalisableRange();
        juce::String line;
        line << i++ << " " << p->paramID << " v" << p->getVersionHint() << " | " << p->getName (100)
             << " | range " << juce::String (r.start, 4) << ".." << juce::String (r.end, 4) << " step " << juce::String (r.interval, 4)
             << " skew " << juce::String (r.skew, 4)
             << " | default " << juce::String (p->convertFrom0to1 (p->getDefaultValue()), 4);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p)) line << " | choices " << c->choices.joinIntoString (";");
        if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr) line << " | switch";
        lines.add (line);
    }
    return lines;
}

static void testControlList (ColinAudioProcessor& proc, const juce::File& goldenDir)
{
    const auto now = dumpLayout (proc);
    juce::StringArray old;
    old.addLines (goldenDir.getChildFile ("layout-0.1.0.txt").loadFileAsString());
    old.removeEmptyStrings();
    CHECK (old.size() == kShippedControls, "reference list has %d controls", old.size());
    CHECK (now.size() >= old.size(), "control count %d is smaller than the shipped %d", now.size(), old.size());
    int same = 0;
    for (int i = 0; i < old.size() && i < now.size(); ++i)
    {
        if (old[i] == now[i]) ++same;
        else std::printf ("control %d differs:\n   shipped: %s\n   now:     %s\n", i, old[i].toRawUTF8(), now[i].toRawUTF8());
    }
    CHECK (same == old.size(), "%d of %d controls identical to 0.1.0 (ids, order, version, range, default, menus)", same, old.size());
    for (int i = old.size(); i < now.size(); ++i)
        CHECK (now[i].contains (" v2 "), "control added after 0.1.0 must be version 2: %s", now[i].toRawUTF8());
    // ids: no hyphens, spaces or accents
    for (auto* p : allParams (proc))
        CHECK (p->paramID.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"), "id %s", p->paramID.toRawUTF8());
    std::printf ("control list: %d controls, first %d identical to 0.1.0\n", now.size(), same);
}

// Written once per version (an existing file is never replaced): the control list of 0.1.0, and a saved state in the
// shape this version writes, with every control at a random value.
static void writeGolden (const juce::File& goldenDir)
{
    goldenDir.createDirectory();
    const auto list = goldenDir.getChildFile ("layout-0.1.0.txt");
    if (! list.existsAsFile() && juce::String (JucePlugin_VersionString) == "0.1.0")
    {
        ColinAudioProcessor proc;
        list.replaceWithText (dumpLayout (proc).joinIntoString ("\n") + "\n", false, false, "\n");
        std::printf ("wrote %s\n", list.getFullPathName().toRawUTF8());
    }
    const auto f = goldenDir.getChildFile (juce::String ("state-") + JucePlugin_VersionString + ".xml");
    if (f.existsAsFile()) { std::printf ("%s exists: not replaced\n", f.getFullPathName().toRawUTF8()); return; }
    ColinAudioProcessor proc;
    std::mt19937 g (2026u);
    for (auto* p : allParams (proc))
        p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (g));
    proc.setCurrentProgram (8);          // then the knobs are turned: the preset's name stays, the values are the knobs'
    for (auto* p : allParams (proc))
        p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (g));
    proc.setZoom (3);
    juce::MemoryBlock block;
    proc.getStateInformation (block);
    if (auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), (int) block.getSize()))
    {
        xml->writeTo (f);
        std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
    }
}

// ------------------------------------------------------------------------------------------------ 2. saved projects

static void compareAll (ColinAudioProcessor& a, ColinAudioProcessor& b, const char* what)
{
    auto pa = allParams (a), pb = allParams (b);
    CHECK (pa.size() == pb.size(), "%s: control count", what);
    int different = 0;
    for (size_t i = 0; i < pa.size() && i < pb.size(); ++i)
        if (std::fabs (realValue (pa[i]) - realValue (pb[i])) > 1.0e-4f)
        {
            ++different;
            std::printf ("  %s: %s is %g, expected %g\n", what, pa[i]->paramID.toRawUTF8(), realValue (pb[i]), realValue (pa[i]));
        }
    CHECK (different == 0, "%s: %d controls changed", what, different);
}

static void testSavedProjects (const juce::File& goldenDir)
{
    // This version: every control random, a zoom chosen
    {
        ColinAudioProcessor a;
        std::mt19937 g (31u);
        for (auto* p : allParams (a)) p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (g));
        a.setZoom (4);
        CHECK (a.shownPreset() == 0, "a fresh one shows Init");
        juce::MemoryBlock block;
        a.getStateInformation (block);
        ColinAudioProcessor b;
        b.setStateInformation (block.getData(), (int) block.getSize());
        compareAll (a, b, "project saved by this version");
        CHECK (b.getZoom() == 4, "zoom saved with the project (%d)", b.getZoom());
        // the preset chosen last, and knobs turned since
        a.setCurrentProgram (17); set (a, "cut", 0.123f);
        a.getStateInformation (block);
        b.setStateInformation (block.getData(), (int) block.getSize());
        compareAll (a, b, "project with a preset");
        CHECK (b.shownPreset() == 17 && b.getCurrentProgram() == 17 && std::fabs (b.readParams().cut - 0.123f) < 1.0e-5f, "the preset's name is saved, a knob turned since stays turned");
    }
    // Every earlier version: its stored state file, loaded control by control
    for (const char* version : kVersions)
    {
        const auto f = goldenDir.getChildFile (juce::String ("state-") + version + ".xml");
        auto xml = juce::XmlDocument::parse (f);
        CHECK (xml != nullptr, "stored state of %s exists (%s)", version, f.getFullPathName().toRawUTF8());
        if (xml == nullptr) continue;
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary (*xml, block);
        ColinAudioProcessor loaded;
        loaded.setStateInformation (block.getData(), (int) block.getSize());
        int checked = 0, wrong = 0;
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        {
            auto* p = param (loaded, e->getStringAttribute ("id").toRawUTF8());
            if (p == nullptr) { ++wrong; std::printf ("  %s: control %s is gone\n", version, e->getStringAttribute ("id").toRawUTF8()); continue; }
            ++checked;
            const float want = (float) e->getDoubleAttribute ("value");
            if (std::fabs (realValue (p) - want) > 1.0e-4f) { ++wrong; std::printf ("  %s: %s is %g, saved %g\n", version, p->paramID.toRawUTF8(), realValue (p), want); }
        }
        CHECK (checked >= kShippedControls && wrong == 0, "project saved by %s: %d controls restored, %d wrong", version, checked, wrong);
        const bool before = juce::String (version) == "0.1.0";
        CHECK (loaded.shownPreset() == (before ? -1 : 8) && loaded.getCurrentProgram() == (before ? 0 : 8), "%s: the preset shown (%d)", version, loaded.shownPreset());
        juce::MemoryBlock again;                                // saved again it is still the same
        loaded.getStateInformation (again);
        ColinAudioProcessor twice;
        twice.setCurrentProgram (3);
        twice.setStateInformation (again.getData(), (int) again.getSize());
        compareAll (loaded, twice, "opened, saved and opened again");
        CHECK (twice.shownPreset() == loaded.shownPreset(), "%s: the preset shown after saving again", version);
        CHECK (loaded.getZoom() == (xml->hasAttribute ("zoom") ? xml->getIntAttribute ("zoom") : ColinAudioProcessor::kDefaultZoom), "%s: zoom", version);
        std::printf ("saved project of %s: %d controls restored exactly\n", version, checked);
    }
    // A fresh instance plays at 4x and opens at 100 %
    ColinAudioProcessor fresh;
    CHECK (fresh.readParams().quality == 1 && Engine::factorFor (fresh.readParams().quality) == 4, "default Quality is 4x");
    CHECK (fresh.getZoom() == ColinAudioProcessor::kDefaultZoom && ColinAudioProcessor::kZooms[fresh.getZoom()] == 1.0f, "default zoom 100%%");
}

// ------------------------------------------------------------------------------------------------ 3. Init

static void testInit()
{
    ColinAudioProcessor proc;
    std::mt19937 g (100u);
    int wrong = 0;
    CHECK (proc.getNumPrograms() == 21 && proc.getProgramName (0) == "Init", "21 programs, the first is Init");
    for (auto* p : allParams (proc)) p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (g));
    set (proc, "quality", 2.0f); set (proc, "restart", 0.0f);
    proc.setCurrentProgram (0);
    for (auto* p : allParams (proc))
        if (p->paramID == "quality" ? realValue (p) != 2.0f : p->paramID == "restart" ? realValue (p) != 0.0f : std::fabs (p->getValue() - p->getDefaultValue()) > 1.0e-5f)
            { ++wrong; std::printf ("  Init: %s is %g\n", p->paramID.toRawUTF8(), realValue (p)); }
    CHECK (wrong == 0, "Init: %d controls wrong", wrong);
    // the defaults are the engine's own, and readParams puts every value in its place: each control moves one setting
    ColinAudioProcessor fresh;
    const Params d, r = fresh.readParams();
    CHECK (std::fabs (d.pitch2 - r.pitch2) < 1.0e-4f && d.wave == r.wave && std::fabs (d.level - r.level) < 1.0e-6f && d.quality == r.quality && d.restart == r.restart
           && d.lfoLength == r.lfoLength && std::fabs (d.lfoRate - r.lfoRate) < 1.0e-5f && std::fabs (d.release - r.release) < 1.0e-6f, "the defaults are the first-load sound");
    set (fresh, "rung2", 0.11f); set (fresh, "mixXor", 0.22f); set (fresh, "lfoFilter", 0.33f); set (fresh, "jack", 5.0f); set (fresh, "grit", 0.44f); set (fresh, "hold", 1.0f);
    const Params m = fresh.readParams();
    CHECK (std::fabs (m.rung2 - 0.11f) < 1.0e-5f && std::fabs (m.mixXor - 0.22f) < 1.0e-5f && std::fabs (m.lfoFilter - 0.33f) < 1.0e-5f && m.jack == 5 && std::fabs (m.grit - 0.44f) < 1.0e-5f && m.hold,
           "every control reaches its own setting");
    std::printf ("init: every control back to its default, Restart and Quality left alone\n");
}

// ------------------------------------------------------------------------------------------------ audio helpers

struct FakeLogic : public juce::AudioPlayHead
{
    bool playing = false;
    double bpm = 120.0, quarters = 0.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (playing); p.setBpm (bpm); p.setPpqPosition (quarters);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
};

struct Runner
{
    ColinAudioProcessor proc;
    FakeLogic logic;
    double rate;
    int block;
    bool side = false;
    juce::AudioBuffer<float> buffer { 2, 1 };
    juce::MidiBuffer midi;
    std::vector<float> out;
    std::function<float (long)> sideSignal;
    long clock = 0;

    explicit Runner (double sr = 48000.0, int blockSize = 256, bool withSidechain = false)
        : rate (sr), block (blockSize), side (withSidechain)
    {
        if (side)
        {
            auto layout = proc.getBusesLayout();
            layout.inputBuses.getReference (0) = juce::AudioChannelSet::stereo();
            proc.setBusesLayout (layout);
        }
        proc.setPlayHead (&logic);
        proc.setRateAndBufferSizeDetails (sr, blockSize);
        proc.prepareToPlay (sr, blockSize);
        buffer.setSize (std::max (proc.getTotalNumInputChannels(), proc.getTotalNumOutputChannels()), blockSize);
    }
    void noteOn (int note, int sample = 0) { midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), sample); }
    void noteOff (int note, int sample = 0) { midi.addEvent (juce::MidiMessage::noteOff (1, note), sample); }
    void run (int blocks)
    {
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            if (side && sideSignal)
                for (int i = 0; i < block; ++i)
                {
                    const float v = sideSignal (clock + i);
                    buffer.setSample (0, i, v);                 // the side chain shares these channels with the output
                    buffer.setSample (1, i, v);
                }
            proc.processBlock (buffer, midi);
            midi.clear();
            clock += block;
            if (logic.playing) logic.quarters += logic.bpm / 60.0 * block / rate;
            for (int i = 0; i < block; ++i) { out.push_back (buffer.getSample (0, i)); out.push_back (buffer.getSample (1, i)); }
        }
    }
};

static double rmsOf (const std::vector<float>& v, size_t from = 0)
{
    double a = 0.0;
    for (size_t i = from; i < v.size(); ++i) a += (double) v[i] * v[i];
    return std::sqrt (a / (double) std::max<size_t> (1, v.size() - from));
}
static bool bounded (const std::vector<float>& v)
{
    for (float x : v) if (! (std::fabs (x) <= Engine::kCeiling + 1.0e-5f)) return false;
    return true;
}

// ------------------------------------------------------------------------------------------------ 4. drone and bounces

static void testDroneAndBounce()
{
    Runner first;
    first.run (400);
    const double level = 20.0 * std::log10 (rmsOf (first.out, 40000));
    CHECK (level > -27.0 && level < -16.0, "first load drones without a note: %.1f dB", level);
    CHECK (std::isinf (first.proc.getTailLengthSeconds()), "Logic is told that it never ends");
    CHECK (first.proc.getLatencySamples() == first.proc.getEngine().latencySamples() && first.proc.getLatencySamples() > 0, "latency reported: %d", first.proc.getLatencySamples());

    // Two bounces of the same bars, on instances that did quite different things before, at different block sizes
    auto bounce = [] (int before, int blockSize, bool restart)
    {
        Runner r (48000.0, blockSize);
        r.proc.setNonRealtime (true);
        set (r.proc, "restart", restart ? 1.0f : 0.0f);
        set (r.proc, "keys1", 1.0f);
        set (r.proc, "decay", 1.0f);
        if (before > 0) { r.noteOn (70); r.run (before); r.noteOff (70); r.run (3); }
        r.out.clear();
        r.logic.playing = true;
        r.noteOn (55, 200);
        r.run (96000 / blockSize);
        return r.out;
    };
    const auto a = bounce (0, 256, true);
    auto same = [&a] (const std::vector<float>& b) { return b.size() > 150000 && std::equal (b.begin(), b.end(), a.begin()); };
    CHECK (same (bounce (37, 256, true)) && same (bounce (91, 256, true)), "the same bounce again, after different playing");
    CHECK (same (bounce (11, 512, true)) && same (bounce (5, 1024, true)), "the same bounce with other block sizes");
    CHECK (bounce (37, 256, false) != a, "with Restart off it simply goes on");
    std::printf ("first load: %.1f dB RMS without a note; the same bounce is the same, sample for sample\n", level);
}

// ------------------------------------------------------------------------------------------------ 5. MIDI, tempo, side chain

static void testInputs()
{
    // Notes mode: silent, then a note exactly where it is in the block
    {
        Runner r (48000.0, 4096);
        set (r.proc, "play", 1.0f); set (r.proc, "attack", 0.0f); set (r.proc, "reverb", 0.0f);
        r.proc.prepareToPlay (48000.0, 4096);
        r.noteOn (60, 2000);
        r.run (1);
        double before = 0, after = 0;
        for (size_t i = 0; i < 2 * 2000; ++i) before = std::max (before, (double) std::fabs (r.out[i]));
        for (size_t i = 2 * 2400; i < r.out.size(); ++i) after = std::max (after, (double) std::fabs (r.out[i]));
        CHECK (before < 1.0e-3 && after > 0.01, "a note at sample 2000: %g before, %g after", before, after);
    }
    // The synced LFO follows Logic: 1/4 notes at 90 bpm
    {
        Runner r;
        set (r.proc, "clock", 0.0f); set (r.proc, "lfoSync", 1.0f); set (r.proc, "lfoLength", 8.0f);
        r.logic.bpm = 90.0; r.logic.playing = true;
        r.run (48000 * 10 / 256);
        CHECK (std::abs ((int) r.proc.getEngine().stepCount() - 15) <= 1, "1/4 notes at 90 bpm: %u steps in 10 s (15)", r.proc.getEngine().stepCount());
    }
    // Side chain layouts, and that it arrives
    {
        ColinAudioProcessor p;
        auto layout = p.getBusesLayout();
        auto ok = [&] (juce::AudioChannelSet in, juce::AudioChannelSet o)
        {
            layout.inputBuses.getReference (0) = in; layout.outputBuses.getReference (0) = o;
            return p.checkBusesLayoutSupported (layout);
        };
        const auto off = juce::AudioChannelSet::disabled(), mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
        CHECK (ok (off, stereo) && ok (mono, stereo) && ok (stereo, stereo) && ok (off, mono), "side chain off, mono or stereo; output mono or stereo");
        auto play = [] (int jack, bool sound)
        {
            Runner r (48000.0, 256, true);
            set (r.proc, "jack", (float) jack);
            if (sound) r.sideSignal = [] (long i) { return 0.7f * (float) std::sin (0.02 * (double) i); };
            r.run (800);
            return r.out;
        };
        CHECK (play (0, false) == play (0, true), "Off: the side chain is ignored");
        for (int j = 1; j < kNumJacks; ++j) CHECK (play (j, false) != play (j, true), "side chain into jack %d", j);
    }
    std::printf ("midi: notes sample accurate; the synced LFO follows Logic's tempo; the side chain reaches all 7 jacks\n");
}

// ------------------------------------------------------------------------------------------------ 6. panel

static void collect (juce::Component& c, std::vector<juce::Component*>& out)
{
    out.push_back (&c);
    for (auto* child : c.getChildren()) collect (*child, out);
}

static std::vector<juce::Component*> controlsOf (ColinPanel& panel)
{
    std::vector<juce::Component*> controls;
    for (auto* c : panel.getChildren())
        if (c != &panel.getBackdrop())
            controls.push_back (c);
    return controls;
}

// Texts: on the panel, none touching another, none on a control. Returns how many texts there are.
static int checkTexts (ColinPanel& panel, const char* what)
{
    using namespace McStyle;
    const auto boxes = panel.textBoxes();
    int outside = 0, touching = 0, onControl = 0;
    auto show = [] (const juce::Rectangle<float>& r) { return r.toString(); };
    for (size_t i = 0; i < boxes.size(); ++i)
    {
        const auto& b = boxes[i];
        if (b.getX() < 4.0f || b.getRight() > (float) panelW - 4.0f || b.getY() < 0.0f || b.getBottom() > (float) panelH) ++outside;
        for (size_t j = i + 1; j < boxes.size(); ++j)
            if (b.reduced (0.3f).intersects (boxes[j].reduced (0.3f)))
                if (++touching < 8) std::printf ("  %s: texts touch: %s and %s\n", what, show (b).toRawUTF8(), show (boxes[j]).toRawUTF8());
        for (auto* c : controlsOf (panel))
        {
            const auto r = c->getBounds().toFloat();
            bool hit;
            if (dynamic_cast<McKnob*> (c) != nullptr)
            {
                const auto m = r.getCentre();
                const float ring = r.getWidth() * 0.5f - 2.0f;
                const auto near = b.getConstrainedPoint (m);
                hit = near.getDistanceFrom (m) < ring - 0.5f;
            }
            else
                hit = b.reduced (0.3f).intersects (r.reduced (1.0f));
            if (hit && ++onControl < 8)
                std::printf ("  %s: text %s lies on control %s %s\n", what, show (b).toRawUTF8(), c->getName().toRawUTF8(), c->getBounds().toString().toRawUTF8());
        }
    }
    CHECK (outside == 0 && touching == 0 && onControl == 0, "%s: %d texts: %d off the panel, %d pairs touching, %d on a control",
           what, (int) boxes.size(), outside, touching, onControl);
    return (int) boxes.size();
}

static void testPanel()
{
    using namespace McStyle;
    const float w = titleWidth();
    CHECK (w > 60.0f && w <= titleRight - titleLeft, "title width %.1f fits the title area (%.0f)", w, titleRight - titleLeft);
    std::printf ("title \"%s\": %.1f of %.0f panel units\n", titleText, w, titleRight - titleLeft);

    // Every zoom: window size, and the title in the drawn pixels
    for (int z = 0; z < ColinAudioProcessor::kNumZooms; ++z)
    {
        ColinAudioProcessor proc;
        proc.setZoom (z);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        const float s = ColinAudioProcessor::kZooms[z];
        CHECK (ed->getWidth() == juce::roundToInt (panelW * s) && ed->getHeight() == juce::roundToInt (panelH * s),
               "zoom %.0f%%: window %d x %d", s * 100.0f, ed->getWidth(), ed->getHeight());
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        CHECK (img.isValid() && img.getWidth() == ed->getWidth(), "zoom %.0f%%: the panel draws", s * 100.0f);
        int spill = 0, inside = 0;
        for (int y = (int) (10 * s); y < (int) (40 * s); ++y)
        {
            for (int x = (int) std::ceil (titleLeft * s); x < (int) (titleRight * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++inside;
            for (int x = (int) std::ceil ((ornamentLeftEnd + 1.5f) * s); x < (int) ((titleLeft - 0.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
            for (int x = (int) std::ceil ((titleRight + 0.5f) * s); x < (int) ((ornamentRightStart - 1.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
        }
        CHECK (inside > 60 && spill == 0, "zoom %.0f%%: title drawn inside its ornaments (%d lit pixels inside, %d outside)", s * 100.0f, inside, spill);
    }

    ColinAudioProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
    auto* ed = dynamic_cast<ColinAudioProcessorEditor*> (edBase.get());
    if (ed == nullptr) { CHECK (false, "the panel opens"); return; }
    auto& panel = ed->getPanel();
    CHECK (panel.getBackdrop().getCachedComponentImage() != nullptr, "the panel's fixed artwork is stored as a picture");
    const int texts = checkTexts (panel, "first load");

    // Controls: inside the panel, not overlapping, labels and menu entries fit
    std::vector<juce::Component*> all;
    collect (panel, all);
    int menus = 0, tooWide = 0, switches = 0, notFit = 0, outside = 0, overlapping = 0;
    const auto controls = controlsOf (panel);
    for (auto* c : controls)
    {
        if (c->getX() < 0 || c->getY() < 0 || c->getRight() > panelW || c->getBottom() > panelH) ++outside;
        if (auto* cb = dynamic_cast<juce::ComboBox*> (c))
        {
            ++menus;
            const float room = McLookAndFeel::menuTextRoom (*cb);
            for (int i = 0; i < cb->getNumItems(); ++i)
            {
                const float t = widthOf (cb->getItemText (i), menuFont());
                if (t > room && ++tooWide < 4) std::printf ("  menu text too wide: %s (%.1f of %.1f)\n", cb->getItemText (i).toRawUTF8(), t, room);
            }
        }
        if (auto* sg = dynamic_cast<McSegments*> (c))
        {
            ++switches;
            if (! sg->labelsFit() && ++notFit < 4) std::printf ("  switch labels do not fit: %s\n", sg->getLabels().joinIntoString (",").toRawUTF8());
        }
    }
    for (size_t i = 0; i < controls.size(); ++i)
        for (size_t j = i + 1; j < controls.size(); ++j)
            if (controls[i]->getBounds().intersects (controls[j]->getBounds()))
                if (++overlapping < 6) std::printf ("  controls overlap: %s (%s) and %s (%s)\n",
                    controls[i]->getName().toRawUTF8(), controls[i]->getBounds().toString().toRawUTF8(),
                    controls[j]->getName().toRawUTF8(), controls[j]->getBounds().toString().toRawUTF8());
    CHECK (outside == 0, "%d controls outside the panel", outside);
    CHECK (overlapping == 0, "%d pairs of controls overlap", overlapping);
    CHECK (tooWide == 0, "%d menu entries too wide (of %d menus)", tooWide, menus);
    CHECK (notFit == 0, "%d switches whose labels do not fit (of %d)", notFit, switches);
    std::printf ("panel: %d texts and %d controls, none touching or overlapping; %d menus and %d switches whose texts all fit\n",
                 texts, (int) controls.size(), menus, switches);

    // Every control of the list is on the panel
    int missing = 0;
    for (auto* p : allParams (proc))
    {
        const juce::String id = p->paramID;
        bool found = panel.findControl (id) != nullptr;
        if (! found && ++missing < 5) std::printf ("  not on the panel: %s\n", id.toRawUTF8());
    }
    CHECK (missing == 0, "%d controls not on the panel", missing);

    // What is dimmed
    auto dimmedNow = [&]
    {
        juce::StringArray d;
        for (auto* c : controlsOf (panel)) if (McStyle::dimOf (*c) < 0.99f) d.add (c->getName());
        d.sort (false);
        return d.joinIntoString (" ");
    };
    auto expectDim = [&] (const char* what, const char* names)
    {
        panel.tickNow();
        CHECK (dimmedNow() == names, "dimmed, %s: %s (expected %s)", what, dimmedNow().toRawUTF8(), names);
    };
    expectDim ("first load", "LFO length attack glide release scGain");
    set (proc, "keys2", 1.0f); set (proc, "play", 1.0f); set (proc, "lfoSync", 1.0f); set (proc, "jack", 4.0f);
    expectDim ("keys, notes, sync, clock jack", "clock lfoRate");
    set (proc, "jack", 5.0f);
    expectDim ("filter jack", "lfoRate mix1 mix2 mixNoise mixPulse mixXor");
    set (proc, "jack", 1.0f);
    panel.tickNow();
    CHECK (panel.shownText ("cross1/name") == "SIDE CH" && panel.shownText ("cross2/name") == "OSC 1", "the side chain takes Osc 2's place");

    // Hold works, and the panel's texts follow the controls
    auto* hold = dynamic_cast<McButton*> (panel.findControl ("hold"));
    CHECK (hold != nullptr, "the Hold button");
    if (hold != nullptr) { hold->click(); CHECK (proc.readParams().hold, "Hold on"); hold->click(); CHECK (! proc.readParams().hold, "Hold off"); }
    set (proc, "pitch1", 60.0f); set (proc, "decay", 1.0f);
    panel.tickNow();
    CHECK (panel.shownText ("pitch1").startsWith ("262 Hz") && panel.shownText ("pitch1").endsWith ("C3"), "Pitch at MIDI 60 shows Logic's C3: %s", panel.shownText ("pitch1").toRawUTF8());
    CHECK (panel.shownText ("decay") == "for ever", "the top of Decay: %s", panel.shownText ("decay").toRawUTF8());

    // Every text fits with every knob at its lowest, highest and in between, and with every wave
    for (const float end : { 0.0f, 1.0f, 0.03f, 0.37f, 0.62f, 0.955f })
    {
        for (auto* p : allParams (proc)) p->setValueNotifyingHost (end);
        panel.tickNow();
        checkTexts (panel, ("every control at " + juce::String (end)).toRawUTF8());
    }
    proc.setCurrentProgram (0);
    for (int i = 0; i < kNumWaves; ++i) { set (proc, "wave", (float) i); panel.tickNow(); checkTexts (panel, Tables::waveName (i)); }
    for (float n = kPitchLow; n <= kPitchHigh; n += 1.7f) { set (proc, "pitch1", n); set (proc, "pitch2", n); panel.tickNow(); checkTexts (panel, "pitch"); }

    // Preset menu: choosing Init works again and again
    for (int i = 0; i < 2; ++i)
    {
        set (proc, "cut", 0.9f);
        panel.getPresetMenu().setSelectedId (1, juce::sendNotificationSync);
        CHECK (std::fabs (proc.readParams().cut - Params().cut) < 1.0e-5f && panel.getPresetMenu().getTextWhenNothingSelected() == "Init", "choosing Init, time %d", i + 1);
    }
    // Quality and Zoom menus
    juce::ComboBox* quality = nullptr;
    for (auto* c : controls) if (auto* cb = dynamic_cast<juce::ComboBox*> (c)) if (cb->getName() == "Quality") quality = cb;
    CHECK (quality != nullptr && quality->getNumItems() == 3 && quality->getItemText (2) == "8x heavy", "Quality menu: 2x, 4x, 8x heavy");
    auto& zoom = panel.getZoomMenu();
    CHECK (zoom.getNumItems() == 5 && zoom.getItemText (1) == "100%", "Zoom menu: %d entries", zoom.getNumItems());
    zoom.setSelectedId (4, juce::sendNotificationSync);
    CHECK (proc.getZoom() == 3 && ed->getWidth() == juce::roundToInt (panelW * 1.5f), "choosing Zoom 150%% resizes the window (%d)", ed->getWidth());
}

// ------------------------------------------------------------------------------------------------ 3b. presets, old projects

static void testPresets()
{
    ColinAudioProcessor proc;
    std::mt19937 g (55u);
    int wrong = 0, touched = 0;
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        CHECK (proc.getProgramName (i) == presets::kInfo[i].name, "name of %d", i);
        for (auto* p : allParams (proc)) p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (g));
        const float quality = (float) (i % 3), restart = (float) (i % 2);
        set (proc, "quality", quality); set (proc, "restart", restart);
        proc.setCurrentProgram (i);
        if (realValue (param (proc, "quality")) != quality || realValue (param (proc, "restart")) != restart) ++touched;
        // against a second way of filling in the controls: a saved project with the engine's values
        const Params a = proc.readParams(), b = presets::get (i);
        const float x[] = { a.pitch1, a.fine1, (float) a.keys1, (float) a.wave, a.xfade, a.cross1, a.lfo1, a.rung1, a.pitch2, a.fine2, (float) a.keys2, a.fold, a.overtones, a.cross2, a.lfo2, a.rung2,
                            a.offset, (float) a.hold, (float) a.clock, a.lfoRate, (float) a.lfoWave, (float) a.lfoSync, (float) a.lfoLength, a.mix1, a.mixPulse, a.mixXor, a.mixNoise, a.mix2,
                            a.cut, a.reso, a.rungFilter, a.lfoFilter, (float) a.play, a.glide, a.attack, a.release, (float) a.jack, a.scGain, a.decay, a.reverb, a.grit, a.level };
        const float y[] = { b.pitch1, b.fine1, (float) b.keys1, (float) b.wave, b.xfade, b.cross1, b.lfo1, b.rung1, b.pitch2, b.fine2, (float) b.keys2, b.fold, b.overtones, b.cross2, b.lfo2, b.rung2,
                            b.offset, (float) b.hold, (float) b.clock, b.lfoRate, (float) b.lfoWave, (float) b.lfoSync, (float) b.lfoLength, b.mix1, b.mixPulse, b.mixXor, b.mixNoise, b.mix2,
                            b.cut, b.reso, b.rungFilter, b.lfoFilter, (float) b.play, b.glide, b.attack, b.release, (float) b.jack, b.scGain, b.decay, b.reverb, b.grit, b.level };
        static_assert (sizeof (x) == sizeof (y) && sizeof (x) / sizeof (x[0]) == kShippedControls - 2);
        for (int k = 0; k < kShippedControls - 2; ++k)
            if (std::fabs (x[k] - y[k]) > 2.0e-5f * std::max (1.0f, std::fabs (y[k]))) { ++wrong; std::printf ("  %s: value %d is %g, expected %g\n", presets::kInfo[i].name, k, x[k], y[k]); }
        CHECK (proc.getCurrentProgram() == i && proc.shownPreset() == i, "preset %d is the one shown", i);
    }
    CHECK (wrong == 0, "%d preset values wrong", wrong);
    CHECK (touched == 0, "%d presets touched Restart with Play or Quality", touched);

    // The panel's menu: the same list; it follows Logic's own list; the one shown can be chosen again
    std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
    auto& panel = dynamic_cast<ColinAudioProcessorEditor*> (edBase.get())->getPanel();
    auto& menu = panel.getPresetMenu();
    CHECK (menu.getNumItems() == proc.getNumPrograms(), "%d entries in the Preset menu", menu.getNumItems());
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        CHECK (menu.getItemText (i).startsWith (proc.getProgramName (i)), "menu entry %d: %s", i, menu.getItemText (i).toRawUTF8());
        proc.setCurrentProgram (i); panel.tickNow();
        CHECK (menu.getTextWhenNothingSelected() == menu.getItemText (i), "the menu follows Logic's list (%d)", i);
        checkTexts (panel, presets::kInfo[i].name);
        set (proc, "cut", 0.9f);
        for (int time = 0; time < 2; ++time)
        {
            menu.setSelectedId (i + 1, juce::sendNotificationSync);
            CHECK (std::fabs (proc.readParams().cut - presets::get (i).cut) < 1.0e-5f && menu.getTextWhenNothingSelected() == menu.getItemText (i) && menu.getSelectedId() == 0, "choosing %d, time %d", i, time + 1);
            set (proc, "cut", 0.77f);
        }
    }
    CHECK (menu.getItemText (17).endsWith ("with Furious Bongos"), "an entry made for another plugin says so: %s", menu.getItemText (17).toRawUTF8());

    // Chosen at any moment, also with Logic stopped, after any other sound, a preset begins with the same pattern
    int unlike = 0;
    for (int i : { 5, 6, 7, 9, 12 })
    {
        std::vector<int> first;
        for (int time = 0; time < 5; ++time)
        {
            Runner r;
            set (r.proc, "pitch2", 30.0f + 7.0f * (float) time); set (r.proc, "offset", 0.2f * (float) time);
            r.run (17 + 41 * time);
            r.proc.setCurrentProgram (i);
            r.run (1);
            auto& e = r.proc.getEngine();
            std::vector<int> steps;
            for (int b = 0; b < 2600; ++b) { const unsigned was = e.stepCount(); r.run (1); for (unsigned n = was; n < e.stepCount(); ++n) steps.push_back (e.stepAt (n)); }
            steps.resize (16, -1);
            if (time == 0) first = steps; else if (steps != first) ++unlike;
        }
        CHECK (std::count (first.begin(), first.end(), first[0]) < 16, "%s: a pattern, not one note", presets::kInfo[i].name);
    }
    CHECK (unlike == 0, "%d patterns were not the preset's own", unlike);

    // Presets chosen all the time while playing
    Runner r (48000.0, 256);
    r.logic.playing = true;
    for (int i = 0; i < 120; ++i) { r.proc.setCurrentProgram ((i * 8) % 21); if (i % 3 == 0) r.noteOn (50 + i % 20); r.run (7); }
    double peak = 0; for (float x : r.out) peak = std::max (peak, (double) std::fabs (x));
    CHECK (bounded (r.out) && peak < 0.9, "presets changed 120 times while playing: peak %.2f", peak);
    std::printf ("presets: %d in Logic's list and on the panel, all values right, Restart and Quality left alone, the chosen one saved; loops start the same at any moment\n", proc.getNumPrograms());
}

// Projects saved by 0.1.0, opened in this version and played, against the frozen 0.1.0 engine given what 0.1.0 would have given it.
static void testOldProjects (const juce::File& goldenDir)
{
    int different = 0, silent = 0;
    constexpr int kProjects = 25;
    for (int k = 0; k < kProjects; ++k)
    {
        // as 0.1.0 wrote it: the stored project itself, then others in the same form (no "preset")
        auto xml = juce::XmlDocument::parse (goldenDir.getChildFile ("state-0.1.0.xml"));
        if (xml == nullptr) { CHECK (false, "the stored project of 0.1.0"); return; }
        CHECK (! xml->hasAttribute ("preset"), "0.1.0 saved no preset");
        if (k > 0)
        {
            ColinAudioProcessor any;
            std::mt19937 g (900u + (unsigned) k);
            for (auto* p : allParams (any)) if (k > 1) p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (g));      // project 1: just as first loaded
            if (k > 1) { set (any, "level", 0.5f); if (k % 2 == 0) { set (any, "play", 0.0f); set (any, "mix1", 0.7f); set (any, "cut", 0.7f); } }
            for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
                e->setAttribute ("value", (double) realValue (param (any, e->getStringAttribute ("id").toRawUTF8())));
        }
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary (*xml, block);

        const int size = k % 3 == 0 ? 256 : 512;
        Runner r (k % 2 == 0 ? 48000.0 : 44100.0, size, true);
        if (k % 4 == 3) { r.proc.setCurrentProgram (1 + k % 20); r.run (9); }                    // something else was loaded before
        r.proc.setStateInformation (block.getData(), (int) block.getSize());
        CHECK (r.proc.shownPreset() == -1, "a project from 0.1.0 shows Custom");
        r.proc.prepareToPlay (r.rate, size);
        r.out.clear(); r.clock = 0;
        r.sideSignal = [] (long i) { return 0.6f * (float) std::sin (0.013 * (double) i) * (float) ((i / 9000) % 2); };

        const Params p = r.proc.readParams();
        static_assert (sizeof (Params) == sizeof (colin010::Params));
        colin010::Params q; std::memcpy (static_cast<void*> (&q), &p, sizeof (q));
        auto old = std::make_unique<colin010::Engine>();
        old->setParams (q); old->prepare (r.rate);
        std::vector<float> want, side ((size_t) size), l ((size_t) size), rr ((size_t) size);
        double quarters = 0; bool was = false;
        for (int b = 0; b < 500; ++b)
        {
            const bool playing = (b / 120) % 2 == 1;
            r.logic.playing = playing;
            if (b % 60 == 10) r.noteOn (48 + (b / 60) * 3, 100);
            if (b % 60 == 45) r.noteOff (48 + (b / 60) * 3, 200);
            r.run (1);
            for (int i = 0; i < size; ++i) side[(size_t) i] = r.sideSignal ((long) b * size + i);
            if (playing && ! was && q.restart) old->restart (true);
            was = playing;
            old->setTransport (playing, 120.0, quarters, 4.0);
            int at = 0;
            auto until = [&] (int to) { float* o[2] = { l.data() + at, rr.data() + at }; old->process (o, 2, to - at, side.data() + at); at = to; };
            if (b % 60 == 10) { until (100); old->noteOn (48 + (b / 60) * 3); }
            if (b % 60 == 45) { until (200); old->noteOff (48 + (b / 60) * 3); }
            until (size);
            if (playing) quarters += 120.0 / 60.0 * size / r.rate;
            for (int i = 0; i < size; ++i) { want.push_back (l[(size_t) i]); want.push_back (rr[(size_t) i]); }
        }
        if (r.out != want) { ++different; std::printf ("  project %d differs\n", k); }
        if (rmsOf (want) < 1.0e-4) ++silent;
    }
    CHECK (different == 0, "%d of %d projects from 0.1.0 sound different", different, kProjects);
    CHECK (silent < 6, "%d of them are silent", silent);

    // and the panel says Custom
    ColinAudioProcessor proc;
    auto xml = juce::XmlDocument::parse (goldenDir.getChildFile ("state-0.1.0.xml"));
    juce::MemoryBlock block;
    juce::AudioProcessor::copyXmlToBinary (*xml, block);
    std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
    auto& panel = dynamic_cast<ColinAudioProcessorEditor*> (edBase.get())->getPanel();
    CHECK (panel.getPresetMenu().getTextWhenNothingSelected() == "Init", "a fresh panel shows Init");
    proc.setStateInformation (block.getData(), (int) block.getSize());
    panel.tickNow();
    CHECK (panel.getPresetMenu().getTextWhenNothingSelected() == "Custom", "a project from 0.1.0 shows Custom on the panel");
    std::printf ("old projects: %d projects saved by 0.1.0 play sample for sample as on the frozen 0.1.0 engine; the menu says Custom\n", kProjects);
}

// ------------------------------------------------------------------------------------------------ 7. drawing cost

// What is timed as "the live update" is exactly what the timer asks to have redrawn while it plays: the rungler and
// the lamps.
static void testDrawingCost()
{
    for (const int z : { 1, 4 })
    {
        Runner r (48000.0, 512);
        auto& proc = r.proc;
        proc.setZoom (z);
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto* ed = dynamic_cast<ColinAudioProcessorEditor*> (edBase.get());
        if (ed == nullptr) { CHECK (false, "the panel opens"); return; }
        const float s = ColinAudioProcessor::kZooms[z];
        auto& panel = ed->getPanel();
        set (proc, "pitch2", 40.0f);    // the rungler steps many times between two updates
        r.run (40);
        panel.tickNow();
        r.run (3);                      // about a thirtieth of a second later
        panel.tickNow();
        const auto areas = panel.lastTickAreas();
        const int all = panel.liveAreas().size();
        CHECK (areas.size() >= 2 && areas.size() <= 5 && areas.size() < all,
               "zoom %.0f%%: a tick while playing redraws the rungler and the lamps, nothing else (%d of %d live parts)", s * 100.0f, areas.size(), all);

        juce::Image img (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        juce::RectangleList<int> live;
        for (const auto& a : areas)
            live.add (a.toFloat().transformedBy (juce::AffineTransform::scale (s)).getSmallestIntegerContainer());
        auto timeIt = [&] (bool liveOnly, int n)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i)
            {
                juce::Graphics g (img);
                if (liveOnly) g.reduceClipRegion (live);
                ed->paintEntireComponent (g, true);
            }
            return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / n;
        };
        auto& backdrop = panel.getBackdrop();
        backdrop.setBufferedToImage (false);
        timeIt (false, 3);
        const double whole = timeIt (false, 20);
        backdrop.setBufferedToImage (true);
        timeIt (true, 3);
        const double tick = timeIt (true, 60);
        std::printf ("drawing at zoom %.0f%%: live update %.2f ms (%d parts), whole panel every time %.2f ms\n",
                     s * 100.0f, tick, areas.size(), whole);
        CHECK (tick < 0.6 * whole, "zoom %.0f%%: the live update (%.2f ms) is much lighter than drawing the whole panel (%.2f ms)", s * 100.0f, tick, whole);
        CHECK (tick < 6.0, "zoom %.0f%%: the live update takes %.2f ms (limit 6 ms; 30 updates a second)", s * 100.0f, tick);
    }
}

// ------------------------------------------------------------------------------------------------ 8. automation

static void testAutomation()
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
    {
        Runner r (rate, 512, true);
        std::mt19937 g (77u + (unsigned) rate), noise (5u);
        r.sideSignal = [&noise] (long) { return std::uniform_real_distribution<float> (-1.0f, 1.0f) (noise); };
        r.logic.playing = true;
        auto ps = allParams (r.proc);
        for (int b = 0; b < 400; ++b)
        {
            for (auto* p : ps)
                if (std::uniform_int_distribution<int> (0, 5) (g) == 0)
                    p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (g));
            if (b % 7 == 0) r.noteOn (36 + std::uniform_int_distribution<int> (0, 48) (g), 100);
            if (b % 11 == 0) r.noteOff (36 + std::uniform_int_distribution<int> (0, 48) (g), 200);
            if (b % 50 == 0) r.logic.playing = ! r.logic.playing;
            if (b % 97 == 0) r.logic.quarters = 3.3;
            r.run (1);
        }
        CHECK (bounded (r.out), "automation at %.0f Hz stays under the limiter", rate);
    }
    std::printf ("heavy automation of every control through the plugin at 44.1, 48 and 96 kHz: never above the limiter\n");
    Runner r (48000.0, 64);                  // a block larger than the one announced, and an empty block
    juce::AudioBuffer<float> big (2, 9000), none (2, 0);
    juce::MidiBuffer m;
    big.clear();
    r.proc.processBlock (big, m);
    r.proc.processBlock (none, m);
    CHECK (big.getMagnitude (0, 0, 9000) > 0.01f && std::isfinite (big.getSample (0, 8999)), "an over-long block plays");
}

// ------------------------------------------------------------------------------------------------ 9. CPU

static void testCpu()
{
    const double limit[3] = { 8.0, 13.0, 24.0 };
    for (int q = 0; q < 3; ++q)
    {
        Runner r (48000.0, 512);
        set (r.proc, "quality", (float) q);
        r.run (4);
        double best = 1.0e9;
        for (int k = 0; k < 3; ++k)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < 280; ++b) { r.buffer.clear(); r.proc.processBlock (r.buffer, r.midi); }
            best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (280.0 * 512.0 / 48000.0) * 100.0);
        }
        std::printf ("plugin cpu (%% of one core, 48 kHz), first-load sound, %dx: %.1f (limit %.0f)\n", Engine::factorFor (q), best, limit[q]);
        CHECK (best < limit[q], "CPU at %dx: %.1f%%", Engine::factorFor (q), best);
    }
}

// ------------------------------------------------------------------------------------------------ pictures

static void writeSnapshots (const juce::File& dir)
{
    dir.createDirectory();
    auto shoot = [&] (Runner& r, const juce::String& name, int zoom)
    {
        r.proc.setZoom (zoom);
        std::unique_ptr<juce::AudioProcessorEditor> editor (r.proc.createEditor());
        r.run (900);
        for (int i = 0; i < 3; ++i) { r.run (6); if (auto* e = dynamic_cast<ColinAudioProcessorEditor*> (editor.get())) e->getPanel().tickNow(); }
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream o (dir.getChildFile (name));
        o.setPosition (0);
        o.truncate();
        png.writeImageToStream (image, o);
    };
    { Runner r; shoot (r, "panel-first-load-100.png", 1); }
    { Runner r; shoot (r, "panel-first-load-200.png", 4); }
    { Runner r (48000.0, 256, true);
      r.sideSignal = [] (long i) { return 0.7f * (float) std::sin (0.0144 * (double) i); };
      set (r.proc, "jack", 1.0f); set (r.proc, "keys1", 1.0f); set (r.proc, "play", 1.0f); set (r.proc, "lfoSync", 1.0f); set (r.proc, "hold", 1.0f);
      set (r.proc, "decay", 1.0f); set (r.proc, "wave", 11.0f); set (r.proc, "fold", 0.9f); set (r.proc, "quality", 2.0f);
      r.noteOn (55); shoot (r, "panel-everything-on-150.png", 3); }
    { Runner r; shoot (r, "panel-first-load-75.png", 0); }
    { Runner r; r.proc.setCurrentProgram (17); shoot (r, "panel-preset-150.png", 3); }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    juce::File goldenDir (COLIN_GOLDEN_DIR);
    for (int i = 1; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        if (a == "--snapshot" && i + 1 < argc) { writeSnapshots (juce::File (argv[i + 1])); return 0; }
        if (a == "--write-golden") { writeGolden (goldenDir); return 0; }
    }
    {
        ColinAudioProcessor proc;
        testControlList (proc, goldenDir);
    }
    testSavedProjects (goldenDir);
    testInit();
    testPresets();
    testOldProjects (goldenDir);
    testDroneAndBounce();
    testInputs();
    testPanel();
    testDrawingCost();
    testAutomation();
    testCpu();

    std::printf ("plugin checks: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
