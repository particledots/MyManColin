// The plugin wrapper. It talks to Logic, reads the control values, the MIDI, the tempo and the side chain and passes them
// to the engine. It contains no sound-making code.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <colin/Engine.h>
#include <colin/Presets.h>
#include "Parameters.h"
#include <array>
#include <limits>

class ColinAudioProcessor : public juce::AudioProcessor
{
public:
    ColinAudioProcessor();
    ~ColinAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // It drones: Logic must never decide that it has finished.
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }

    // Programs = the Preset menu and Logic's own list (the engine's Presets.h). A preset sets every control except Restart
    // with Play and Quality, and then starts from the beginning, so that its pattern is always the same one.
    int getNumPrograms() override { return colin::presets::kNumPresets; }
    int getCurrentProgram() override { return juce::jmax (0, presetShown.load()); }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override
    {
        return i >= 0 && i < getNumPrograms() ? juce::String (colin::presets::kInfo[i].name) : juce::String();
    }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getValueTreeState() { return apvts; }
    colin::Params readParams() const;                                  // what the engine is given
    colin::Engine& getEngine() { return engine; }
    // The preset chosen last (saved with the project), or -1 for a project from before there were presets ("Custom").
    int shownPreset() const { return presetShown.load(); }

    // The panel's zoom (saved with the project). Index into kZooms.
    static constexpr int kNumZooms = 5;
    static constexpr float kZooms[kNumZooms] = { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };
    static constexpr int kDefaultZoom = 1;
    int getZoom() const { return zoom.load(); }
    void setZoom (int z) { zoom = juce::jlimit (0, kNumZooms - 1, z); }

private:
    void handleMidi (const juce::MidiMessage&);
    void followTransport();

    juce::AudioProcessorValueTreeState apvts;
    colin::Engine engine;
    std::atomic<int> zoom { kDefaultZoom }, presetShown { 0 };
    std::atomic<bool> startOver { false };               // a preset has been chosen: the next block starts from the beginning
    juce::AudioBuffer<float> sidechainCopy;              // the side chain, mixed to mono, before the output is written
    bool wasPlaying = false;

    // Fast access to the current control values (audio thread), in the order of the control list.
    static constexpr int kNumControls = 44;
    std::array<std::atomic<float>*, kNumControls> raw {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ColinAudioProcessor)
};
