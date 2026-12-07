#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/GrainEngine.h"

// ddimensionss : entree -> moteur granulaire (wet) -> mix avec le dry -> sortie.
// Phase 2 : grains (size, density, position, spray, jitter, pitch, fenetre).
class DdimProcessor : public juce::AudioProcessor
{
public:
    DdimProcessor();
    ~DdimProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // page de l'interface (easy / advanced / experimental), sauvee avec l'etat
    std::atomic<int> uiPage { 0 };

    ddim::GrainEngine engine;   // lecture seule cote interface (evenements, nombre de grains)

private:
    juce::SmoothedValue<float> inGain, outGain, mix;
    std::atomic<float>* pIn = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pSize = nullptr;
    std::atomic<float>* pDensity = nullptr;
    std::atomic<float>* pPosition = nullptr;
    std::atomic<float>* pSpray = nullptr;
    std::atomic<float>* pJitter = nullptr;
    std::atomic<float>* pPitch = nullptr;
    std::atomic<float>* pWindow = nullptr;
    juce::AudioBuffer<float> wet;   // alloue dans prepareToPlay

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DdimProcessor)
};
