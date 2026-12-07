#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <eco_skin/eco_skin.h>
#include "PluginProcessor.h"
#include "ui/Venom.h"
#include "ui/Views.h"
#include "ui/PresetBrowser.h"

// Interface ddimensionss : charte VENOM de ravenn, meme gabarit (1240 x 880, en-tete 70 px,
// visualisations en haut, panneaux de la page au centre, aide et onglets en bas).
class DdimEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DdimEditor (DdimProcessor&);
    ~DdimEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { mouseMove (e); }
    void mouseExit (const juce::MouseEvent&) override {}

    static constexpr float baseW = 1240.f, baseH = 880.f;
    static constexpr int numPages = 5;
    void setPage (int page);
    void randomize();                     // public : utilise par les tests
    PointsController& points() { return pointsCtrl; }   // public : utilise par les tests
    GrainView& getGrainView() { return grainView; }

private:
    // potard du pitch : se cale sur les paliers du mode actif (son et affichage), molette = un palier
    struct PitchSlider : venom::FineSlider
    {
        explicit PitchSlider (DdimProcessor& p) : proc (p) {}
        double snapValue (double v, DragMode) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        DdimProcessor& proc;
    };

    struct Panel { juce::String title; int page; juce::Rectangle<int> area; juce::String help; juce::StringArray ids; };

    void timerCallback() override;
    venom::Knob& knob (const juce::String& id, const juce::String& title, const juce::String& tip, int page);
    venom::Knob& pitchKnob (int page);
    void place (juce::Component&, int page);
    void resetSection (const Panel&);
    void savePreset();
    void importPresets();
    void showLookMenu();
    void applyColours();
    void updatePitchSteps();
    void buildBackground (float pxScale);
    void updateInspector();
    void showPointMenu (int point, juce::Point<int> where);
    void showPointSetMenu();
    void savePointSet();

    DdimProcessor& proc;
    venom::LookAndFeel lnf;
    eco::Skin skin { "ddimensionss", "ddimensionss", JucePlugin_VersionString };
    juce::TooltipWindow tooltips { this, 700 };

    // en-tete (positions de ravenn)
    juce::TextButton undoBtn, redoBtn, resetBtn { "reset" }, prevBtn { "<" }, presetNameBtn, nextBtn { ">" },
                     saveBtn { "save" }, folderBtn { "folder" }, importBtn { "import" }, randomBtn { "random" }, copyBtn;
    venom::Pill bypass;
    juce::OwnedArray<juce::TextButton> slotBtns, tabs, sectionResets, quickPitch;
    juce::TextButton lookBtn { "look" };

    // visualisations (donnees reelles)
    GrainView grainView;
    StereoView stereoView;
    Meters meters;
    PitchRuler ruler;
    WindowView windowView;
    venom::HelpLine help;

    // controles des pages
    juce::OwnedArray<venom::Knob> knobs;
    juce::OwnedArray<venom::Segmented> segs;
    juce::OwnedArray<venom::Pill> pills;
    std::vector<std::pair<juce::Component*, int>> pageOf;   // page de chaque controle (-1 = toutes)
    std::vector<Panel> panels;
    venom::Knob* mixK = nullptr; venom::Knob* inK = nullptr; venom::Knob* outK = nullptr;
    std::vector<venom::Knob*> pitchKnobs, stepKnobs;

    // ---- points (page 4) : inspecteur du point selectionne, actions, jeux de points dans l'en-tete de la vue
    PointsController pointsCtrl { proc };
    std::vector<venom::Knob*> ptKnobs;           // position, pitch, mix, pan, size, density, reverse
    venom::Pill* ptMute = nullptr; venom::Pill* ptSolo = nullptr;
    juce::OwnedArray<juce::TextButton> ptActions, ptGlobal;
    juce::TextButton setPrev { "<" }, setName, setNext { ">" }, setSave { "save" };
    int boundPoint = -1;
    double shownMsgTime = -1.0e9;

    PresetBrowser browser;
    juce::Rectangle<int> header, logoArea, tabArea;
    juce::Image background;
    int bgPage = -1; float bgScale = 0.f;
    int page = 0;
    juce::String shownPreset; bool shownModified = false;
    float lastPitch = 1000.f; int lastMode = -1; float lastStep = -1.f, flash = 0.f;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DdimEditor)
};
