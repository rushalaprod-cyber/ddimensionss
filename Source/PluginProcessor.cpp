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
    pSize = apvts.getRawParameterValue ("size");
    pDensity = apvts.getRawParameterValue ("density");
    pPosition = apvts.getRawParameterValue ("position");
    pSpray = apvts.getRawParameterValue ("spray");
    pJitter = apvts.getRawParameterValue ("jitter");
    pPitch = apvts.getRawParameterValue ("pitch");
    pWindow = apvts.getRawParameterValue ("window");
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

    // ---- moteur granulaire
    auto ms = [] (float v, int) { return v < 100.f ? String (v, 1) + " ms" : String (roundToInt (v)) + " ms"; };
    auto range = [] (float lo, float hi, float centre) { NormalisableRange<float> r (lo, hi); r.setSkewForCentre (centre); return r; };
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "size", 1 }, "Size", range (1.f, 2000.f, 120.f), 120.f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (ms)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "density", 1 }, "Density", range (0.5f, 400.f, 20.f), 20.f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, v < 10.f ? 1 : 0) + " /s"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "position", 1 }, "Position", range (0.f, 4000.f, 400.f), 250.f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (ms)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "spray", 1 }, "Spray", range (0.f, 1000.f, 100.f), 0.f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (ms)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "jitter", 1 }, "Jitter", NormalisableRange<float> (0.f, 100.f, 0.1f), 0.f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pc)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitch", 1 }, "Pitch", NormalisableRange<float> (-24.f, 24.f, 0.01f), 0.f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0.f ? "+" : "") + String (v, 2) + " st"; })));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "window", 1 }, "Window",
                                                   StringArray { "Hann", "Gaussian", "Hamming", "Blackman", "Rectangular" }, 0));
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

void DdimProcessor::prepareToPlay (double sr, int maxBlock)
{
    engine.prepare (sr, maxBlock);
    wet.setSize (2, juce::jmax (64, maxBlock), false, true, false);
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

    ddim::GrainParams gp;
    gp.sizeMs = pSize->load();
    gp.density = pDensity->load();
    gp.positionMs = pPosition->load();
    gp.sprayMs = pSpray->load();
    gp.jitter = pJitter->load() * 0.01f;
    gp.pitchSemis = pPitch->load();
    gp.window = (ddim::Window) juce::jlimit (0, (int) ddim::Window::count - 1, (int) pWindow->load());

    const int chans = juce::jmin (numOut, buffer.getNumChannels());
    const int chunk = wet.getNumSamples();
    for (int start = 0; start < n; start += chunk)   // l'hote peut depasser maxBlock : on decoupe
    {
        const int len = juce::jmin (chunk, n - start);
        // gain d'entree applique avant le moteur (le buffer garde le signal tel qu'il est entendu)
        for (int i = 0; i < len; ++i)
        {
            const float gi = inGain.getNextValue();
            for (int ch = 0; ch < chans; ++ch)
                buffer.getWritePointer (ch)[start + i] *= gi;
        }
        const float* ins[2] = { buffer.getReadPointer (0, start), buffer.getReadPointer (juce::jmin (1, chans - 1), start) };
        engine.process (ins, chans, wet.getWritePointer (0), wet.getWritePointer (1), len, gp);

        for (int i = 0; i < len; ++i)
        {
            const float go = outGain.getNextValue(), m = mix.getNextValue();
            for (int ch = 0; ch < chans; ++ch)
            {
                auto* d = buffer.getWritePointer (ch);
                const float w = chans == 1 ? 0.5f * (wet.getSample (0, i) + wet.getSample (1, i)) : wet.getSample (ch, i);
                d[start + i] = (d[start + i] * (1.f - m) + w * m) * go;
            }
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
