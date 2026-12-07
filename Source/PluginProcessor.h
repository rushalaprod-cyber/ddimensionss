#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/GrainEngine.h"
#include "dsp/PitchSteps.h"
#include "PresetManager.h"
#include "Points.h"

// ddimensionss : entree -> moteur granulaire (wet : grains, filtres, feedback, largeur) -> mix avec le dry -> sortie.
// Bypass doux (20 ms), undo / redo, presets, 4 slots de comparaison (A B C D).
class DdimProcessor : public juce::AudioProcessor
{
    // pointeurs des parametres : declares en premier (le texte du pitch les lit, meme pendant la construction)
    std::atomic<float>* pIn = nullptr;      std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pMix = nullptr;     std::atomic<float>* pBypass = nullptr;
    std::atomic<float>* pSize = nullptr;    std::atomic<float>* pDensity = nullptr;
    std::atomic<float>* pPosition = nullptr; std::atomic<float>* pSpray = nullptr;
    std::atomic<float>* pJitter = nullptr;  std::atomic<float>* pWindow = nullptr;
    std::atomic<float>* pReverse = nullptr; std::atomic<float>* pFreeze = nullptr;
    std::atomic<float>* pPitch = nullptr;   std::atomic<float>* pPitchMode = nullptr;
    std::atomic<float>* pPitchStep = nullptr; std::atomic<float>* pPitchRandom = nullptr;
    std::atomic<float>* pSpread = nullptr;  std::atomic<float>* pWidth = nullptr;
    std::atomic<float>* pFeedback = nullptr; std::atomic<float>* pLowCut = nullptr;
    std::atomic<float>* pHighCut = nullptr;
    std::atomic<float>* pCloud = nullptr;
    std::array<std::array<std::atomic<float>*, ddim::numPtFields>, ddim::maxPoints> pPoint {};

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
    // le feedback et le freeze peuvent faire durer le son : on annonce la longueur du buffer
    double getTailLengthSeconds() const override { return ddim::GrainEngine::bufferSeconds; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::UndoManager undo { 400000, 100 };
    juce::AudioProcessorValueTreeState apvts;
    ddim::PresetManager presets { apvts };

    // ---- comparaison A / B / C / D (thread de l'interface)
    int getSlot() const noexcept { return abSlot; }
    void selectSlot (int slot);
    void copySlotTo (int dest);
    bool slotHasState (int i) const { return i == abSlot || abState[(size_t) juce::jlimit (0, 3, i)].isValid(); }
    void resetAllParameters();   // tout par defaut (annulable)

    // pitch reellement joue (apres paliers), lu par l'interface et par le texte du parametre
    float effectivePitch() const noexcept;

    // ---- points : une operation = une etape d'annulation (thread de l'interface)
    void beginPointEdit (const juce::String& name) { apvts.copyState(); undo.beginNewTransaction (name); }   // ce qui precede reste dans l'etape d'avant
    void endPointEdit() { apvts.copyState(); }   // range tout de suite les valeurs dans l'etape en cours
    ddim::PointPresets pointPresets;
    juce::String pointSetName { "vide" };      // dernier jeu de points charge (affichage)
    float effectivePointPitch (int point) const noexcept;

    // page de l'interface, sauvee avec l'etat
    std::atomic<int> uiPage { 0 };

    ddim::GrainEngine engine;   // lecture seule cote interface (evenements, nombre de grains)

    // ---- mesures pour l'interface (ecrites par le thread audio, lues par l'interface)
    std::atomic<float> inPeak { 0.f }, outPeakL { 0.f }, outPeakR { 0.f };
    std::atomic<float> wetCorr { 1.f }, wetSide { 0.f };   // correlation et part de side du wet
    static constexpr int scopeSize = 512;
    std::array<std::atomic<float>, scopeSize> scopeL {}, scopeR {};
    std::atomic<int> scopeWrite { 0 };
    std::atomic<float> cpuLoad { 0.f };

private:
    void readParams (ddim::GrainParams&) const noexcept;
    void completeState (juce::ValueTree&) const;   // parametres absents (sessions 0.2.0) -> valeur par defaut

    juce::SmoothedValue<float> inGain, outGain, mix, bypassMix;

    juce::AudioBuffer<float> wet, dry;   // alloues dans prepareToPlay
    juce::AudioProcessLoadMeasurer loadMeasurer;
    float corrNum = 0.f, corrL = 0.f, corrR = 0.f, corrCoef = 0.f;
    int scopeDecim = 0;

    std::array<juce::ValueTree, 4> abState;
    int abSlot = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DdimProcessor)
};
