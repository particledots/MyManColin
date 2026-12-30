#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // The control list once more, in order: where readParams finds each value.
    const char* const kIds[] = {
        McParams::pitch1, McParams::fine1, McParams::keys1, McParams::wave, McParams::xfade, McParams::cross1, McParams::lfo1, McParams::rung1,
        McParams::pitch2, McParams::fine2, McParams::keys2, McParams::fold, McParams::overtones, McParams::cross2, McParams::lfo2, McParams::rung2,
        McParams::offset, McParams::hold, McParams::clock, McParams::lfoRate, McParams::lfoWave, McParams::lfoSync, McParams::lfoLength,
        McParams::mix1, McParams::mixPulse, McParams::mixXor, McParams::mixNoise, McParams::mix2,
        McParams::cut, McParams::reso, McParams::rungFilter, McParams::lfoFilter,
        McParams::play, McParams::glide, McParams::attack, McParams::release, McParams::jack, McParams::scGain,
        McParams::decay, McParams::reverb, McParams::grit, McParams::level, McParams::restart, McParams::quality };

    // The same list with a preset's values: what readParams would have to find.
    std::array<float, sizeof (kIds) / sizeof (kIds[0])> valuesOf (const colin::Params& P)
    {
        auto b = [] (bool on) { return on ? 1.0f : 0.0f; };
        auto i = [] (int n) { return (float) n; };
        return { P.pitch1, P.fine1, b (P.keys1), i (P.wave), P.xfade, P.cross1, P.lfo1, P.rung1,
                 P.pitch2, P.fine2, b (P.keys2), P.fold, P.overtones, P.cross2, P.lfo2, P.rung2,
                 P.offset, b (P.hold), i (P.clock), P.lfoRate, i (P.lfoWave), b (P.lfoSync), i (P.lfoLength),
                 P.mix1, P.mixPulse, P.mixXor, P.mixNoise, P.mix2,
                 P.cut, P.reso, P.rungFilter, P.lfoFilter,
                 i (P.play), P.glide, P.attack, P.release, i (P.jack), P.scGain,
                 P.decay, P.reverb, P.grit, P.level, b (P.restart), i (P.quality) };
    }

    // The two controls a preset leaves alone: how the plugin runs, not how it sounds.
    bool isPlayersSetting (const juce::String& id) { return id == McParams::restart || id == McParams::quality; }
}

ColinAudioProcessor::ColinAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "Parameters", McParams::createLayout())
{
    static_assert (sizeof (kIds) / sizeof (kIds[0]) == (size_t) kNumControls);
    for (size_t i = 0; i < raw.size(); ++i)
    {
        raw[i] = apvts.getRawParameterValue (kIds[i]);
        jassert (raw[i] != nullptr);
    }
}

colin::Params ColinAudioProcessor::readParams() const
{
    size_t at = 0;
    auto f = [&] { return raw[at++]->load (std::memory_order_relaxed); };
    auto i = [&] { return juce::roundToInt (f()); };
    auto b = [&] { return f() > 0.5f; };

    colin::Params P;
    P.pitch1 = f(); P.fine1 = f(); P.keys1 = b(); P.wave = i(); P.xfade = f(); P.cross1 = f(); P.lfo1 = f(); P.rung1 = f();
    P.pitch2 = f(); P.fine2 = f(); P.keys2 = b(); P.fold = f(); P.overtones = f(); P.cross2 = f(); P.lfo2 = f(); P.rung2 = f();
    P.offset = f(); P.hold = b(); P.clock = i(); P.lfoRate = f(); P.lfoWave = i(); P.lfoSync = b(); P.lfoLength = i();
    P.mix1 = f(); P.mixPulse = f(); P.mixXor = f(); P.mixNoise = f(); P.mix2 = f();
    P.cut = f(); P.reso = f(); P.rungFilter = f(); P.lfoFilter = f();
    P.play = i(); P.glide = f(); P.attack = f(); P.release = f(); P.jack = i(); P.scGain = f();
    P.decay = f(); P.reverb = f(); P.grit = f(); P.level = f(); P.restart = b(); P.quality = i();
    return P;
}

void ColinAudioProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, getNumPrograms() - 1, index);
    const auto values = valuesOf (colin::presets::get (index));
    for (size_t i = 0; i < values.size(); ++i)
        if (auto* p = apvts.getParameter (kIds[i]))
            if (! isPlayersSetting (p->paramID))
                p->setValueNotifyingHost (index == 0 ? p->getDefaultValue() : p->convertTo0to1 (values[i]));
    presetShown = index;
    // The rungler's loops keep going round whatever was in it before. Starting over gives a preset the pattern it was made with.
    startOver = true;
}

void ColinAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate);
    setLatencySamples (engine.latencySamples());
    sidechainCopy.setSize (1, juce::jmax (samplesPerBlock, 8192), false, false, true);
    wasPlaying = false;
}

bool ColinAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.inputBuses.isEmpty())
        return true;
    const auto in = layouts.getChannelSet (true, 0);
    return in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

// Tempo and position for the synced LFO; and Restart with Play: whenever Logic starts playing, the engine starts from the
// same place, so that every bounce of the same bars is the same.
void ColinAudioProcessor::followTransport()
{
    double bpm = 120.0, quarters = 0.0, perBar = 4.0;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            bpm = pos->getBpm().orFallback (120.0);
            playing = pos->getIsPlaying();
            quarters = pos->getPpqPosition().orFallback (0.0);
            if (const auto sig = pos->getTimeSignature())
                if (sig->numerator > 0 && sig->denominator > 0)
                    perBar = 4.0 * sig->numerator / sig->denominator;
        }
    if (playing && ! wasPlaying && raw[kNumControls - 2]->load (std::memory_order_relaxed) > 0.5f)
        engine.restart (! isNonRealtime());
    wasPlaying = playing;
    engine.setTransport (playing, bpm, quarters, perBar);
}

void ColinAudioProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                                engine.noteOn (m.getNoteNumber());
    else if (m.isNoteOff())                          engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())                       engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
}

void ColinAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    auto out = getBusBuffer (buffer, false, 0);
    const int numCh = out.getNumChannels();
    const int n = buffer.getNumSamples();
    if (numCh == 0 || n == 0) { midi.clear(); return; }

    const bool begin = startOver.exchange (false);
    engine.setParams (readParams());
    if (begin) engine.restart (true);
    followTransport();

    // The side chain shares memory with the output, so it is mixed to mono and put aside first.
    const float* side = nullptr;
    if (getBusCount (true) > 0 && getBus (true, 0)->isEnabled())
    {
        auto in = getBusBuffer (buffer, true, 0);
        const int inCh = in.getNumChannels();
        if (inCh > 0)
        {
            if (sidechainCopy.getNumSamples() < n) sidechainCopy.setSize (1, n, false, false, true);
            float* d = sidechainCopy.getWritePointer (0);
            juce::FloatVectorOperations::copy (d, in.getReadPointer (0), n);
            if (inCh > 1)
            {
                juce::FloatVectorOperations::add (d, in.getReadPointer (1), n);
                juce::FloatVectorOperations::multiply (d, 0.5f, n);
            }
            side = d;
        }
    }

    float* chans[2] = { out.getWritePointer (0), out.getWritePointer (numCh > 1 ? 1 : 0) };
    const int useCh = numCh > 1 ? 2 : 1;

    // Render up to each MIDI event, then apply it, so notes start exactly where they are in the bar.
    auto render = [&] (int from, int to)
    {
        float* seg[2] = { chans[0] + from, chans[1] + from };
        engine.process (seg, useCh, to - from, side != nullptr ? side + from : nullptr);
    };
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos) { render (pos, at); pos = at; }
        handleMidi (meta.getMessage());
    }
    if (pos < n) render (pos, n);
    for (int c = 2; c < numCh; ++c)
        out.clear (c, 0, n);
    midi.clear();
}

juce::AudioProcessorEditor* ColinAudioProcessor::createEditor()
{
    return new ColinAudioProcessorEditor (*this);
}

void ColinAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("zoom", zoom.load(), nullptr);
    if (presetShown.load() >= 0) state.setProperty ("preset", presetShown.load(), nullptr);
    else                         state.removeProperty ("preset", nullptr);
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("pluginVersion", JucePlugin_VersionString);
        copyXmlToBinary (*xml, destData);
    }
}

void ColinAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            const auto tree = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (tree);
            if (tree.hasProperty ("zoom")) setZoom ((int) tree["zoom"]);
            // Opening a project never loads a preset: only its name is shown. 0.1.0 saved none: the menu then says "Custom".
            presetShown = tree.hasProperty ("preset") ? juce::jlimit (0, getNumPrograms() - 1, (int) tree["preset"]) : -1;
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ColinAudioProcessor();
}
