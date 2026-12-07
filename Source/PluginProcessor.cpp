#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // version du format des parametres (pour les futures migrations de presets)
    constexpr int stateVersion = 1;
}

DdimProcessor::DdimProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ddimensionss", createLayout())
{
    pIn  = apvts.getRawParameterValue ("input");
    pOut = apvts.getRawParameterValue ("output");
    pMix = apvts.getRawParameterValue ("mix");
}

juce::AudioProcessorValueTreeState::ParameterLayout DdimProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto db = [] (float v, int) { return String (v, 1) + " dB"; };
    auto pc = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input",
                                                  NormalisableRange<float> (-24.f, 24.f, 0.1f), 0.f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (db)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
                                                  NormalisableRange<float> (0.f, 100.f, 0.1f), 50.f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pc)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                                                  NormalisableRange<float> (-24.f, 24.f, 0.1f), 0.f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (db)));
    return l;
}

bool DdimProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    // mono -> mono, stereo -> stereo, mono -> stereo
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void DdimProcessor::prepareToPlay (double sr, int)
{
    for (auto* s : { &inGain, &outGain, &mix })
        s->reset (sr, 0.03);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    mix.setCurrentAndTargetValue (pMix->load() * 0.01f);
}

void DdimProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();

    // mono -> stereo : on recopie l'entree sur le canal droit
    if (numIn == 1 && numOut == 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);
    for (int ch = (numIn == 1 && numOut == 2) ? 2 : numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, n);

    inGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    mix.setTargetValue (pMix->load() * 0.01f);

    const int chans = juce::jmin (numOut, buffer.getNumChannels());
    for (int i = 0; i < n; ++i)
    {
        const float gi = inGain.getNextValue(), go = outGain.getNextValue(), m = mix.getNextValue();
        for (int ch = 0; ch < chans; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            const float dry = d[i] * gi;
            const float wet = dry;   // phase 2 : sortie du moteur granulaire
            d[i] = (dry * (1.f - m) + wet * m) * go;
        }
    }
}

void DdimProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", stateVersion, nullptr);
    state.setProperty ("uiPage", uiPage.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void DdimProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            uiPage = juce::jlimit (0, 2, (int) vt.getProperty ("uiPage", 0));
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* DdimProcessor::createEditor() { return new DdimEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DdimProcessor(); }
