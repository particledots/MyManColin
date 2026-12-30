// The My Man Colin panel in the "gold sections" look. Laid out at 960 x 662 units like the approved draft (2026-12-29) and
// scaled to the window by the Zoom menu (75% to 200%, saved with the project).
//
// Drawing is split in two so the panel stays light to draw (as in TESALATOR):
//   - the fixed artwork (frames, titles, labels, flow lines) is a child component drawn once into a stored picture (again
//     only when the window opens or the zoom changes);
//   - 30 times a second only the live parts that have changed are redrawn: the rungler, the lamps, the value texts and the
//     pictures of the two waves. Nothing is drawn while the window is closed.

#pragma once

#include "PluginProcessor.h"
#include "Controls.h"

class ColinPanel : public juce::Component, private juce::Timer
{
public:
    explicit ColinPanel (ColinAudioProcessor&);
    ~ColinPanel() override;

    void paintOverChildren (juce::Graphics&) override;
    void attachPopups (juce::Component* parent);
    void tickNow() { timerCallback(); }     // for the check program: what the timer does 30 times a second

    std::function<void (int)> onZoomChosen;
    juce::ComboBox& getZoomMenu() { return zoomMenu; }
    juce::ComboBox& getPresetMenu() { return presetMenu; }

    // For the check program: the fixed artwork, all live areas, and what the last tick asked to have redrawn (panel units).
    juce::Component& getBackdrop() { return backdrop; }
    juce::Array<juce::Rectangle<int>> liveAreas() const;
    const juce::Array<juce::Rectangle<int>>& lastTickAreas() const { return tickAreas; }
    // For the check program: the box of every text drawn now (panel units), a control by its id, what a value text shows.
    std::vector<juce::Rectangle<float>> textBoxes();
    juce::Component* findControl (const juce::String& id) const;
    juce::String shownText (const juce::String& id) const;

private:
    struct Backdrop : public juce::Component
    {
        void paint (juce::Graphics& g) override { ColinPanel::paintArt (g); }
    };
    // One live part: where it is, how to draw it, and what it depends on (redrawn when that changes).
    struct Live
    {
        juce::String id;                                    // the control it belongs to
        juce::Rectangle<float> area;
        std::function<juce::String()> state;                // what is shown now
        std::function<void (juce::Graphics&, const juce::String&)> draw;
        juce::String shown;
    };

    static void paintArt (juce::Graphics&);
    void timerCallback() override;
    McKnob& knob (const char* id, float cx, float cy, float ring, bool zeroInMiddle = false);
    McSegments& segs (const char* id, juce::StringArray labels, juce::Rectangle<float> r, McSegments::Kind kind);
    McMenu& menu (const char* id, const juce::String& name, juce::Rectangle<float> r);
    void caption (const char* id, std::function<juce::String()> words, float cx, float y, float halfWidth);
    void value (const char* id, float cx, float y, float halfWidth, std::function<juce::String()> text);
    // a knob with its name and value under it, as everywhere on this panel
    void dial (const char* id, const char* name, float cx, float cy, float ring, std::function<juce::String (const colin::Params&)> text,
               bool zeroInMiddle = false);
    void updateDimming();
    void updatePresetMenu();
    bool isDimmed (const juce::String& id) const;

    ColinAudioProcessor& proc;
    McLookAndFeel lnf;
    Backdrop backdrop;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::pair<juce::String, juce::Component*>> byId;
    std::vector<Live> lives;
    juce::Array<juce::Rectangle<int>> tickAreas;
    juce::ComboBox presetMenu, zoomMenu;
    int presetInMenu = -2;                                  // the preset the menu shows now
    McMenu* qualityMenu = nullptr;
    colin::Params now;                                      // the settings as of this tick
    float outLevel = 0.0f, sideLevel = 0.0f;                // the lamps' levels (rise at once, fall gently)
};

class ColinAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ColinAudioProcessorEditor (ColinAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    ColinPanel& getPanel() { return panel; }

private:
    void applyZoom (int zoomIndex);
    ColinAudioProcessor& proc;
    ColinPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ColinAudioProcessorEditor)
};
