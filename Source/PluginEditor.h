#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <eco_skin/eco_skin.h>
#include "PluginProcessor.h"
#include "ui/Venom.h"
#include "ui/GrainView.h"

// Interface ddimensionss, style VENOM. Trois niveaux : easy / advanced / experimental.
// Phase 1 : cadre, en-tete, pages et boutons d'entree / mix / sortie. La zone centrale
// recevra la visualisation des grains (phase 6), alimentee par les donnees reelles du moteur.
class DdimEditor : public juce::AudioProcessorEditor
{
public:
    explicit DdimEditor (DdimProcessor&);
    ~DdimEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseW = 980, baseH = 640;

private:
    void showPage (int page);
    void applySkinColours();

    DdimProcessor& proc;
    venom::LookAndFeel lnf;
    eco::Skin skin { "ddimensionss", "ddimensionss", JucePlugin_VersionString };

    juce::TextButton pageButtons[3];
    venom::Knob inputKnob, mixKnob, outputKnob;
    GrainView grainView;

    // controles du moteur, et premiere page ou ils apparaissent (0 easy, 1 advanced, 2 experimental)
    struct PageControl { std::unique_ptr<juce::Component> comp; int firstPage; juce::String paramId; };
    std::vector<PageControl> controls;
    juce::ComboBox windowBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> windowAttachment;
    juce::Rectangle<int> controlsArea;
    juce::Rectangle<int> centreArea, footerArea;
    juce::Colour bgTint { venom::bg }, textColour { venom::text };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DdimEditor)
};
