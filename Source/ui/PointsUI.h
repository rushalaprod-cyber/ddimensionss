#pragma once
#include "Venom.h"
#include "../PluginProcessor.h"

// Edition des points de grains (thread de l'interface) : selection, copier / coller (presse-papiers
// systeme + copie interne, format texte versionne et valide), dupliquer, supprimer, reinitialiser,
// hasard, jeux de points. Chaque operation = une etape d'annulation.
class PointsController
{
public:
    explicit PointsController (DdimProcessor&);

    static juce::Colour colourFor (int point);   // couleur du point et de ses grains

    // ---- selection
    const juce::Array<int>& getSelection() const noexcept { return selection; }
    int getPrimary() const noexcept { return primary; }
    bool isSelected (int k) const { return selection.contains (k); }
    bool isOn (int k) const;
    void selectOnly (int k);
    void setPrimary (int k) { if (selection.contains (k)) { primary = k; changed(); } }
    void toggle (int k);
    void setSelection (const juce::Array<int>&);
    void selectAll();
    void clearSelection();
    void prune();                                 // retire les points eteints (undo, preset...)

    // ---- operations (une etape d'annulation chacune) ; renvoient false + message si rien n'a ete fait
    int addPoint (float posMs, float pitch);      // -1 si les 16 places sont prises
    bool copyPoint();
    bool copySelection();
    bool pastePoint();                            // reglages copies -> point(s) selectionne(s)
    bool pasteSelection();                        // nouveaux points, memes positions / pitches / reglages
    bool duplicate();
    bool deleteSelected();
    bool resetSelected();
    bool deleteAll();
    bool randomizeSelected();
    bool randomizePoints();                       // nouveau jeu musical (remplace les points, annulable)
    bool loadSet (const juce::String& name);
    bool saveSet (const juce::String& name);
    void nudge (float dPosMs, int pitchSteps);    // fleches du clavier

    // ---- presse-papiers
    static bool readClipboard (std::vector<ddim::PointData>&, juce::String& error);
    static void writeClipboard (const std::vector<ddim::PointData>&);

    // ---- retour visuel
    void message (const juce::String& text, bool ok = true);
    juce::String lastMessage;
    bool lastOk = true;
    double messageTime = -1.0e9;                  // Time::getMillisecondCounterHiRes
    std::array<double, ddim::maxPoints> flashTime {};
    std::function<void()> onChange;               // selection ou points modifies (repeindre, inspecteur)

    float pitchStep() const;                      // palier actuel (0 = continu)
    float quantize (float pitch) const;
    DdimProcessor& proc;

private:
    void begin (const juce::String& name) { proc.beginPointEdit (name); }
    void end() { proc.endPointEdit(); }
    void flash (const juce::Array<int>& pts);
    int freeCount() const;
    std::vector<ddim::PointData> selectedData() const;
    void changed() { if (onChange) onChange(); }

    juce::Array<int> selection;
    int primary = -1;
};
