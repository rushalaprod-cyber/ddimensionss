#pragma once
#include "Venom.h"
#include "../PluginProcessor.h"
#include "PointsUI.h"

// Visualisations de ddimensionss. Toutes lisent des donnees reelles du moteur audio
// (evenements de grains, echantillons du wet, crêtes) : aucune animation inventee.

// Espace des grains : chaque point est un grain reellement ne (file sans verrou).
// x = d'ou il est lu (droite = maintenant, gauche = 4 s dans le passe), y = sa transposition reelle,
// taille = sa duree, trait = lu a l'envers, ecart vertical du halo = son panoramique.
class GrainView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit GrainView (DdimProcessor& p) : proc (p) { startTimerHz (60); setInterceptsMouseClicks (true, false); setWantsKeyboardFocus (true); }
    void paint (juce::Graphics&) override;

    // edition des points (nullptr = vue en lecture seule)
    void setController (PointsController* c) { ctrl = c; }
    std::function<void()> onPointClicked;            // l'editeur ouvre la page points
    std::function<void (int point, juce::Point<int>)> onPointMenu;   // clic droit (point = -1 : dans le vide)

    juce::Rectangle<float> plotArea() const;
    juce::Point<float> pointToScreen (float posMs, float pitch) const;
    float posFromX (float x) const;
    float pitchFromY (float y) const;
    int hitPoint (juce::Point<float>) const;         // -1 si aucun

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void updateTip (int hover);
    struct Particle { ddim::GrainEvent e; float life = 0.f; };
    DdimProcessor& proc;
    PointsController* ctrl = nullptr;
    std::array<Particle, 1200> particles {};
    int next = 0, alive = 0;

    // glisser des points
    struct DragStart { int k; float pos, pitch; };
    std::vector<DragStart> dragStart;
    bool dragging = false, moved = false, banding = false;
    juce::Point<float> bandStart, bandEnd;
    juce::Array<int> bandBase;
    int hover = -1, clicked = -1;
    double lastSig = -1.0;
    double lastPaintMsg = 0.0;
};

// Vue stereo du wet : goniometre (500 derniers points), correlation et largeur mesurees.
class StereoView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit StereoView (DdimProcessor& p) : proc (p) { startTimerHz (30); setInterceptsMouseClicks (true, false); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    DdimProcessor& proc;
    float corr = 1.f, side = 0.f;
};

// Crêtes : entree, sortie gauche / droite (avec maintien), nombre de grains actifs.
class Meters : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit Meters (DdimProcessor& p) : proc (p) { startTimerHz (30); setInterceptsMouseClicks (true, false); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    DdimProcessor& proc;
    float in = 0.f, outL = 0.f, outR = 0.f, holdL = 0.f, holdR = 0.f;
    int holdCount = 0;
};

// Regle du pitch : -24 a +24 demi-tons, paliers du mode actif, valeur reellement jouee.
// Cliquer / glisser = regler (cale sur les paliers), double-clic = 0.
class PitchRuler : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit PitchRuler (DdimProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    float pitchAt (float x) const;
    juce::Rectangle<float> scale() const;
    DdimProcessor& proc;
    juce::ParameterAttachment att;
    float shown = 1000.f; int shownMode = -1; float shownStep = -1.f;
};

// Forme de la fenetre active (valeurs de la table du moteur)
class WindowView : public juce::Component, private juce::Timer
{
public:
    explicit WindowView (DdimProcessor& p) : proc (p) { startTimerHz (10); setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { const int w = (int) proc.apvts.getRawParameterValue ("window")->load(); if (w != shown) { shown = w; repaint(); } }
    DdimProcessor& proc;
    int shown = -1;
};
