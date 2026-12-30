// The plugin wrapper. It talks to Logic, reads the control values, the MIDI, the tempo and the side chain and passes them
// to the engine. It contains no sound-making code.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <colin/Engine.h>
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

    // Programs = the Preset menu. Only "Init" for now: every control at its default, except Restart with Play and Quality.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getValueTreeState() { return apvts; }
    colin::Params readParams() const;                                  // what the engine is given
    colin::Engine& getEngine() { return engine; }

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
    std::atomic<int> zoom { kDefaultZoom };
    juce::AudioBuffer<float> sidechainCopy;              // the side chain, mixed to mono, before the output is written
    bool wasPlaying = false;

    // Fast access to the current control values (audio thread), in the order of the control list.
    static constexpr int kNumControls = 44;
    std::array<std::atomic<float>*, kNumControls> raw {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ColinAudioProcessor)
};
