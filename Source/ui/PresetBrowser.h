#pragma once
#include "Venom.h"
#include "../PluginProcessor.h"

// Page des presets (ravenn PresetBrowser) : categories a gauche, recherche, tuiles.
// + favoris (etoile), clic droit sur une tuile : favori, renommer, supprimer (presets utilisateur).
class PresetBrowser : public juce::Component
{
public:
    explicit PresetBrowser (DdimProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        scrollY = juce::jlimit (0, maxScroll, scrollY - juce::roundToInt (w.deltaY * 220.f));
        resized(); repaint();
    }
    void refresh();
    void syncSelection();
    std::function<void()> onClose, onSave, onImport;

private:
    void rebuildTiles();
    void tileMenu (const juce::String& name, juce::Component& target);
    DdimProcessor& proc;
    juce::TextEditor search;
    juce::TextButton closeBtn, saveBtn { "save" }, importBtn { "import" }, folderBtn { "folder" };
    juce::OwnedArray<juce::TextButton> catBtns, tiles;
    juce::String category { "all" };
    juce::Rectangle<int> panel, tileArea;
    int scrollY = 0, maxScroll = 0;
};
