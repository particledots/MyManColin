// The panel's own controls: knobs, switches (pill rows, option lamps), the Hold button, menus, and the look.
// Copied from TESALATOR (names changed). New: the Hold button, and a dot at the top of the knobs whose middle is zero.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Style.h"

class McLookAndFeel : public juce::LookAndFeel_V4
{
public:
    McLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawComboBoxTextWhenNothingSelected (juce::Graphics&, juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return McStyle::menuFont(); }
    juce::Font getPopupMenuFont() override { return McStyle::font (13.0f); }
    juce::Font getSliderPopupFont (juce::Slider&) override { return McStyle::font (13.0f); }
    juce::Font getLabelFont (juce::Label&) override { return McStyle::menuFont(); }

    // The room a closed menu has for its text (panel units): the text is centred left of the arrow and must not reach it.
    static float menuTextRoom (const juce::ComboBox& box) { return (float) box.getWidth() - 20.0f; }
};

// A knob bound to one parameter: a black skirt with a cream cap and a dark pointer line, inside its gold range arc.
// The bounds are the arc's square plus 2 units, so the whole ring can be grabbed.
class McKnob : public juce::Slider
{
public:
    McKnob (juce::AudioProcessorValueTreeState&, const char* paramId);
    bool zeroInMiddle = false;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// A switch bound to one parameter, drawn in one of three ways:
//   Pill:   a row of choices in a gold pill; the chosen one is lit by a blue lamp. Segments are as wide as their labels need.
//   List:   choices stacked with a lamp each.
//   Option: one on/off lamp with its label.
class McSegments : public juce::Component
{
public:
    enum class Kind { Pill, List, Option };
    McSegments (juce::RangedAudioParameter&, juce::StringArray labels, Kind kind, float rowHeight = 15.0f);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    const juce::StringArray& getLabels() const { return labels; }
    // True when every label fits its segment / row (for the check program).
    bool labelsFit() const;
    // The width a pill needs at least for its labels; the width an Option needs.
    static float pillMinWidth (const juce::StringArray&);
    static float optionWidth (const juce::String& label);

private:
    std::vector<float> pillEdges() const;      // x of every segment border, 0 .. width
    juce::RangedAudioParameter& param;
    juce::StringArray labels;
    Kind kind;
    float rowH;
    int selected = 0;
    juce::ParameterAttachment attachment;
};

// A round push button with a lamp in the middle, bound to an on/off parameter (Hold): press to switch it on, press again
// to switch it off.
class McButton : public juce::Component
{
public:
    explicit McButton (juce::RangedAudioParameter&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { click(); }
    void click();                                  // what a mouse click does (also used by the check program)
private:
    bool on = false;
    juce::ParameterAttachment attachment;
};

// A drop-down menu bound to a choice parameter.
class McMenu : public juce::ComboBox
{
public:
    McMenu (juce::AudioProcessorValueTreeState&, const char* paramId, const juce::String& name);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};
