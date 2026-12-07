#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // version du format des parametres (pour les futures migrations de presets)
    constexpr int stateVersion = 3;   // 3 : points de grains (0.3.0)

    // saisie au clavier : "1,5" = 1.5 ; "2.5k" = 2500
    double parseNumber (const juce::String& text)
    {
        auto s = text.trim().replaceCharacter (',', '.');
        double v = s.retainCharacters ("0123456789.-+").getDoubleValue();
        if (s.containsIgnoreCase ("k")) v *= 1000.0;
        return v;
    }
}

DdimProcessor::DdimProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "ddimensionss", createLayout())
{
    auto raw = [this] (const char* id) { auto* p = apvts.getRawParameterValue (id); jassert (p != nullptr); return p; };
    pIn = raw ("input");          pOut = raw ("output");
    pMix = raw ("mix");           pBypass = raw ("bypass");
    pSize = raw ("size");         pDensity = raw ("density");
    pPosition = raw ("position"); pSpray = raw ("spray");
    pJitter = raw ("jitter");     pWindow = raw ("window");
    pReverse = raw ("reverse");   pFreeze = raw ("freeze");
    pPitch = raw ("pitch");       pPitchMode = raw ("pitchMode");
    pPitchStep = raw ("pitchStep"); pPitchRandom = raw ("pitchRandom");
    pSpread = raw ("spread");     pWidth = raw ("width");
    pFeedback = raw ("feedback"); pLowCut = raw ("lowCut");
    pHighCut = raw ("highCut");
    pCloud = raw ("cloud");
    for (int k = 0; k < ddim::maxPoints; ++k)
        for (int f = 0; f < ddim::numPtFields; ++f)
            pPoint[(size_t) k][(size_t) f] = raw (ddim::pointParamId (k, (ddim::PtField) f).toRawUTF8());
    presets.load (presets.getFactoryNames()[0]);   // INIT
    undo.clearUndoHistory();
}

juce::AudioProcessorValueTreeState::ParameterLayout DdimProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    using Attr = AudioParameterFloatAttributes;
    auto parse = [] (const String& t) { return (float) parseNumber (t); };
    auto db = [] (float v, int) { return (v > 0.04f ? "+" : "") + String (v, 1) + " dB"; };
    auto pc = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    auto ms = [] (float v, int) { return v < 10.f ? String (v, 1) + " ms" : (v < 1000.f ? String (roundToInt (v)) + " ms" : String (v * 0.001f, 2) + " s"); };
    auto hz = [] (float v, int) { return v < 1000.f ? String (roundToInt (v)) + " Hz" : String (v * 0.001f, v < 10000.f ? 2 : 1) + " kHz"; };
    auto st = [] (float v, int) { return ddim::pitchText (v); };
    auto range = [] (float lo, float hi, float centre) { NormalisableRange<float> r (lo, hi); r.setSkewForCentre (centre); return r; };
    auto lin = [] (float lo, float hi, float stepSize) { return NormalisableRange<float> (lo, hi, stepSize); };
    auto addF = [&] (const char* id, const char* name, NormalisableRange<float> r, float def,
                     std::function<String (float, int)> toText, const char* label = "")
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                      Attr().withStringFromValueFunction (std::move (toText))
                                                            .withValueFromStringFunction (parse).withLabel (label)));
    };

    // ---- sortie
    addF ("input",  "Input",  lin (-24.f, 24.f, 0.1f), 0.f, db);
    addF ("mix",    "Mix",    lin (0.f, 100.f, 0.1f), 50.f, pc);
    addF ("output", "Output", lin (-24.f, 24.f, 0.1f), 0.f, db);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));

    // ---- grains
    addF ("size",     "Size",     range (1.f, 2000.f, 120.f), 120.f, ms);
    addF ("density",  "Density",  range (0.5f, 400.f, 20.f), 20.f,
          [] (float v, int) { return String (v, v < 10.f ? 1 : 0) + " /s"; });
    addF ("position", "Position", range (0.f, 4000.f, 400.f), 250.f, ms);
    addF ("spray",    "Spray",    range (0.f, 1000.f, 100.f), 30.f, ms);
    addF ("jitter",   "Jitter",   lin (0.f, 100.f, 0.1f), 50.f, pc);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "window", 1 }, "Window",
                                                   StringArray { "Hann", "Gaussian", "Hamming", "Blackman", "Rectangular" }, 0));
    addF ("reverse",  "Reverse",  lin (0.f, 100.f, 0.1f), 0.f, pc);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "freeze", 1 }, "Freeze", false));

    // ---- pitch : le texte montre la valeur reellement jouee (apres paliers)
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitch", 1 }, "Pitch", lin (ddim::pitchMin, ddim::pitchMax, 0.01f), 0.f,
                                                  Attr().withStringFromValueFunction ([this] (float v, int)
                                                  {
                                                      if (pPitchMode != nullptr && pPitchStep != nullptr)
                                                          v = ddim::quantizePitch (v, (int) pPitchMode->load(), pPitchStep->load());
                                                      return ddim::pitchText (v);
                                                  }).withValueFromStringFunction (parse)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "pitchMode", 1 }, "Pitch Step",
                                                   StringArray { "Continuous", "Semitone", "Octave", "Custom" }, 1));
    addF ("pitchStep",   "Custom Step",  range (0.1f, 12.f, 1.f), 0.5f, st);
    addF ("pitchRandom", "Pitch Random", range (0.f, 12.f, 1.f), 0.f,
          [] (float v, int) { return v < 0.005f ? String ("0 st") : String::fromUTF8 ("±") + String (v, 2) + " st"; });

    // ---- espace et couleur
    addF ("spread",   "Spread",   lin (0.f, 100.f, 0.1f), 40.f, pc);
    addF ("width",    "Width",    lin (0.f, 200.f, 0.1f), 100.f, pc);
    addF ("feedback", "Feedback", lin (0.f, 95.f, 0.1f), 0.f, pc);
    addF ("lowCut",   "Low Cut",  range (20.f, 2000.f, 150.f), 20.f, hz);
    addF ("highCut",  "High Cut", range (200.f, 20000.f, 3000.f), 20000.f, hz);

    // ---- points (0.3.0) : version 2 des identifiants, ajoutes apres les anciens (ordre des parametres conserve)
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "cloud", 2 }, "Cloud", lin (0.f, 100.f, 0.1f), 100.f,
                                                  Attr().withStringFromValueFunction (pc).withValueFromStringFunction (parse)));
    for (int k = 0; k < ddim::maxPoints; ++k)
        for (int fi = 0; fi < ddim::numPtFields; ++fi)
        {
            const auto f = (ddim::PtField) fi;
            const ParameterID pid { ddim::pointParamId (k, f), 2 };
            const auto name = ddim::pointParamName (k, f);
            if (f == ddim::PtField::on || f == ddim::PtField::mute || f == ddim::PtField::solo)
            {
                l.add (std::make_unique<AudioParameterBool> (pid, name, ddim::pointDefault (f) > 0.5f));
                continue;
            }
            auto toText = [this, f] (float v, int)
            {
                if (f == ddim::PtField::pitch && pPitchMode != nullptr && pPitchStep != nullptr)
                    v = ddim::quantizePitch (v, (int) pPitchMode->load(), pPitchStep->load());
                return ddim::pointValueText (f, v);
            };
            l.add (std::make_unique<AudioParameterFloat> (pid, name, ddim::pointRange (f), ddim::pointDefault (f),
                                                          Attr().withStringFromValueFunction (toText).withValueFromStringFunction (parse)));
        }
    return l;
}

float DdimProcessor::effectivePitch() const noexcept
{
    return ddim::quantizePitch (pPitch->load(), (int) pPitchMode->load(), pPitchStep->load());
}

float DdimProcessor::effectivePointPitch (int k) const noexcept
{
    return ddim::quantizePitch (pPoint[(size_t) k][(size_t) ddim::PtField::pitch]->load(), (int) pPitchMode->load(), pPitchStep->load());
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
    const int cap = juce::jmax (64, maxBlock);
    wet.setSize (2, cap, false, true, false);
    dry.setSize (2, cap, false, true, false);
    for (auto* s : { &inGain, &outGain, &mix })
        s->reset (sr, 0.03);
    bypassMix.reset (sr, 0.02);
    inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    mix.setCurrentAndTargetValue (pMix->load() * 0.01f);
    bypassMix.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 1.f : 0.f);
    loadMeasurer.reset (sr, maxBlock);
    corrNum = corrL = corrR = 0.f;
    corrCoef = 1.f - std::exp (-1.f / (0.1f * (float) sr));   // moyenne ~100 ms
}

void DdimProcessor::readParams (ddim::GrainParams& gp) const noexcept
{
    gp.sizeMs = pSize->load();
    gp.density = pDensity->load();
    gp.positionMs = pPosition->load();
    gp.sprayMs = pSpray->load();
    gp.jitter = pJitter->load() * 0.01f;
    gp.window = (ddim::Window) juce::jlimit (0, (int) ddim::Window::count - 1, (int) pWindow->load());
    gp.reverse = pReverse->load() * 0.01f;
    gp.freeze = pFreeze->load() > 0.5f;
    gp.pitchSemis = effectivePitch();   // paliers appliques au son : ce que l'on voit est ce que l'on entend
    gp.pitchRandom = pPitchRandom->load();
    gp.spread = pSpread->load() * 0.01f;
    gp.width = pWidth->load() * 0.01f;
    gp.feedback = pFeedback->load() * 0.01f;
    gp.lowCutHz = pLowCut->load();
    gp.highCutHz = pHighCut->load();
    gp.cloud = pCloud->load() * 0.01f;
    using ddim::PtField;
    for (int k = 0; k < ddim::maxPoints; ++k)
    {
        const auto& pp = pPoint[(size_t) k];
        auto& d = gp.points[(size_t) k];
        auto v = [&pp] (PtField f) { return pp[(size_t) f]->load(); };
        d.on = v (PtField::on) > 0.5f;
        d.mute = v (PtField::mute) > 0.5f;
        d.solo = v (PtField::solo) > 0.5f;
        d.positionMs = v (PtField::pos);
        d.pitchSemis = effectivePointPitch (k);   // memes paliers que le pitch global
        d.gain = ddim::mixDbToGain (v (PtField::mix));
        d.pan = v (PtField::pan) * 0.01f;
        d.sizeMs = v (PtField::size);
        d.density = v (PtField::dens);
        d.reverse = v (PtField::rev) * 0.01f;
    }
}

void DdimProcessor::completeState (juce::ValueTree& vt) const
{
    // un etat sans un parametre (session 0.2.0 : pas de points) garderait la valeur actuelle de ce parametre ;
    // on ajoute explicitement la valeur par defaut pour retrouver exactement le son d'origine
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! vt.getChildWithProperty ("id", rp->getParameterID()).isValid())
            {
                juce::ValueTree c ("PARAM");
                c.setProperty ("id", rp->getParameterID(), nullptr);
                c.setProperty ("value", rp->convertFrom0to1 (rp->getDefaultValue()), nullptr);
                vt.appendChild (c, nullptr);
            }
}

void DdimProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    juce::AudioProcessLoadMeasurer::ScopedTimer timer (loadMeasurer, buffer.getNumSamples());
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
    bypassMix.setTargetValue (pBypass->load() > 0.5f ? 1.f : 0.f);

    ddim::GrainParams gp;
    readParams (gp);

    const int chans = juce::jmin (numOut, buffer.getNumChannels());
    const int chunk = wet.getNumSamples();
    float inPk = 0.f, outL = 0.f, outR = 0.f;
    float sNum = corrNum, sL = corrL, sR = corrR;
    int sw = scopeWrite.load (std::memory_order_relaxed);

    for (int start = 0; start < n; start += chunk)   // l'hote peut depasser maxBlock : on decoupe
    {
        const int len = juce::jmin (chunk, n - start);
        for (int ch = 0; ch < chans; ++ch)
            dry.copyFrom (ch, 0, buffer, ch, start, len);   // signal original (pour le bypass doux)

        // gain d'entree applique avant le moteur
        for (int i = 0; i < len; ++i)
        {
            const float gi = inGain.getNextValue();
            for (int ch = 0; ch < chans; ++ch)
            {
                auto& x = buffer.getWritePointer (ch)[start + i];
                x *= gi;
                inPk = juce::jmax (inPk, std::abs (x));
            }
        }
        const float* ins[2] = { buffer.getReadPointer (0, start), buffer.getReadPointer (juce::jmin (1, chans - 1), start) };
        engine.process (ins, chans, wet.getWritePointer (0), wet.getWritePointer (1), len, gp);

        const float* wL = wet.getReadPointer (0);
        const float* wR = wet.getReadPointer (1);
        for (int i = 0; i < len; ++i)
        {
            // mesures du wet (correlation, part de side, vectorscope) : donnees reelles
            sNum += corrCoef * (wL[i] * wR[i] - sNum);
            sL += corrCoef * (wL[i] * wL[i] - sL);
            sR += corrCoef * (wR[i] * wR[i] - sR);
            if (++scopeDecim >= 4)
            {
                scopeDecim = 0;
                scopeL[(size_t) sw].store (wL[i], std::memory_order_relaxed);
                scopeR[(size_t) sw].store (wR[i], std::memory_order_relaxed);
                sw = (sw + 1) % scopeSize;
            }

            const float go = outGain.getNextValue(), m = mix.getNextValue(), b = bypassMix.getNextValue();
            for (int ch = 0; ch < chans; ++ch)
            {
                auto* d = buffer.getWritePointer (ch);
                const float w = chans == 1 ? 0.5f * (wL[i] + wR[i]) : (ch == 0 ? wL[i] : wR[i]);
                const float y = (d[start + i] * (1.f - m) + w * m) * go;
                d[start + i] = y + b * (dry.getSample (ch, i) - y);   // bypass : fondu de 20 ms vers l'original
            }
            outL = juce::jmax (outL, std::abs (buffer.getSample (0, start + i)));
            outR = juce::jmax (outR, std::abs (buffer.getSample (chans > 1 ? 1 : 0, start + i)));
        }
    }

    corrNum = sNum; corrL = sL; corrR = sR;
    const float den = std::sqrt (sL * sR);
    if (den > 1.0e-9f) wetCorr.store (juce::jlimit (-1.f, 1.f, sNum / den), std::memory_order_relaxed);
    const float tot = sL + sR;
    wetSide.store (tot > 1.0e-9f ? juce::jlimit (0.f, 1.f, (tot - 2.f * sNum) / (2.f * tot)) : 0.f, std::memory_order_relaxed);
    scopeWrite.store (sw, std::memory_order_relaxed);
    // les crêtes sont gardees jusqu'a la lecture par l'interface (qui remet a zero)
    inPeak.store (juce::jmax (inPeak.load (std::memory_order_relaxed), inPk), std::memory_order_relaxed);
    outPeakL.store (juce::jmax (outPeakL.load (std::memory_order_relaxed), outL), std::memory_order_relaxed);
    outPeakR.store (juce::jmax (outPeakR.load (std::memory_order_relaxed), outR), std::memory_order_relaxed);
    cpuLoad.store ((float) loadMeasurer.getLoadAsProportion(), std::memory_order_relaxed);
}

//==============================================================================
void DdimProcessor::resetAllParameters()
{
    undo.beginNewTransaction ("reset");
    presets.load (presets.getFactoryNames()[0]);
}

void DdimProcessor::selectSlot (int slot)
{
    slot = juce::jlimit (0, 3, slot);
    if (slot == abSlot) return;
    abState[(size_t) abSlot] = apvts.copyState();
    abSlot = slot;
    if (abState[(size_t) abSlot].isValid())
    {
        undo.beginNewTransaction ("slot");
        auto st = abState[(size_t) abSlot].createCopy();
        completeState (st);
        apvts.replaceState (st);
        presets.restoreName();
    }
}

void DdimProcessor::copySlotTo (int dest)
{
    if (dest < 0 || dest > 3 || dest == abSlot) return;
    auto st = apvts.copyState();
    st.setProperty ("preset", presets.getCurrent(), nullptr);
    abState[(size_t) dest] = st;
}

void DdimProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", stateVersion, nullptr);
    state.setProperty ("uiPage", uiPage.load(), nullptr);
    state.setProperty ("preset", presets.getCurrent(), nullptr);
    state.setProperty ("pointSet", pointSetName, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void DdimProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            uiPage = juce::jlimit (0, 4, (int) vt.getProperty ("uiPage", 0));
            pointSetName = vt.getProperty ("pointSet", "vide").toString();
            completeState (vt);
            apvts.replaceState (vt);
            presets.restoreName();
            undo.clearUndoHistory();
        }
}

juce::AudioProcessorEditor* DdimProcessor::createEditor() { return new DdimEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DdimProcessor(); }
