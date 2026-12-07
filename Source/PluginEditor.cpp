#include "PluginEditor.h"

namespace
{
    const char* pageNames[3] = { "easy", "advanced", "experimental" };
}

DdimEditor::DdimEditor (DdimProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      inputKnob (p.apvts, "input", "input"),
      mixKnob (p.apvts, "mix", "mix"),
      outputKnob (p.apvts, "output", "output"),
      grainView (p.engine)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (grainView);

    auto addKnob = [this] (const char* id, const char* label, int page)
    {
        auto k = std::make_unique<venom::Knob> (proc.apvts, id, label);
        addChildComponent (*k);
        controls.push_back ({ std::move (k), page, id });
    };
    addKnob ("size", "size", 0);
    addKnob ("density", "density", 0);
    addKnob ("position", "position", 0);
    addKnob ("pitch", "pitch", 0);
    addKnob ("spray", "spray", 1);
    addKnob ("jitter", "jitter", 1);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("window")))
        for (int i = 0; i < choice->choices.size(); ++i)
            windowBox.addItem (venom::lower (choice->choices[i]), i + 1);
    windowBox.setName ("window");
    windowAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "window", windowBox);
    addChildComponent (windowBox);

    for (int i = 0; i < 3; ++i)
    {
        auto& b = pageButtons[i];
        b.setButtonText (pageNames[i]);
        b.setClickingTogglesState (false);
        b.onClick = [this, i] { showPage (i); };
        addAndMakeVisible (b);
    }
    for (auto* k : { &inputKnob, &mixKnob, &outputKnob })
        addAndMakeVisible (*k);

    // ---- ecosysteme : couleurs, police, controles
    skin.addColour ("accent", "Accent", venom::accent (0));
    skin.addColour ("background", "Fond", venom::bg);
    skin.addColour ("text", "Texte", venom::text);
    skin.addFont ("main", "Police");
    for (int i = 0; i < 3; ++i)
        skin.registerControl (pageButtons[i], "header.page" + juce::String (i), {}, juce::String::fromUTF8 ("En-tête"));
    // controles presents sur toutes les pages (pied de fenetre)
    skin.registerControl (inputKnob, "io.input", "Input", "Sortie", eco::canMove | eco::canHide);
    skin.registerControl (mixKnob, "io.mix", "Mix", "Sortie", eco::canMove | eco::canHide);
    skin.registerControl (outputKnob, "io.output", "Output", "Sortie", eco::canMove | eco::canHide);
    // controles des pages : id p<premiere page>.<parametre> (le hub ne montre que ceux de la page ouverte)
    for (auto& c : controls)
        skin.registerControl (*c.comp, "p" + juce::String (c.firstPage) + "." + c.paramId, {}, pageNames[c.firstPage], eco::canMove | eco::canHide);
    skin.registerControl (windowBox, "p1.window", "Window", pageNames[1], eco::canMove | eco::canHide);
    skin.registerControl (grainView, "view.grains", "Espace des grains", "Affichage", eco::canMove | eco::canHide);
    skin.onChange = [this] { applySkinColours(); };
    skin.attach (*this);
    applySkinColours();

    showPage (proc.uiPage.load());
    setResizable (true, true);
    setResizeLimits (baseW * 3 / 4, baseH * 3 / 4, baseW * 2, baseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseW / (double) baseH);
    const auto ws = skin.windowSize (baseW, baseH);
    setSize (ws.getWidth(), ws.getHeight());
}

DdimEditor::~DdimEditor()
{
    setLookAndFeel (nullptr);
}

void DdimEditor::applySkinColours()
{
    lnf.accentColour = skin.colour ("accent");
    grainView.accent = lnf.accentColour;
    for (auto& c : controls) c.comp->repaint();
    bgTint = skin.colour ("background");
    textColour = skin.colour ("text");
    repaint();
}

void DdimEditor::showPage (int page)
{
    page = juce::jlimit (0, 2, page);
    proc.uiPage = page;
    for (int i = 0; i < 3; ++i)
        pageButtons[i].setToggleState (i == page, juce::dontSendNotification);
    // une page montre ses controles et ceux des pages plus simples
    for (auto& c : controls)
        c.comp->setVisible (c.firstPage <= page);
    windowBox.setVisible (page >= 1);
    resized();
    repaint();
}

void DdimEditor::paint (juce::Graphics& g)
{
    const float s = (float) getWidth() / (float) baseW;
    auto all = getLocalBounds().toFloat();
    venom::drawBackground (g, all, centreArea.toFloat().getCentre(), s);
    if (bgTint != venom::bg)
    {
        g.setColour (bgTint.withAlpha (0.35f));
        g.fillRect (all);
    }

    // en-tete : nom du plugin
    g.setColour (textColour);
    g.setFont (venom::font (26.f * s, 0.08f));
    g.drawText ("ddimensionss", juce::Rectangle<float> (24.f * s, 0, 300.f * s, 64.f * s), juce::Justification::centredLeft);
    g.setColour (venom::dim);
    g.setFont (venom::font (11.f * s, 0.1f));
    g.drawText (venom::lower ("granular space  v" + juce::String (JucePlugin_VersionString)),
                juce::Rectangle<float> (26.f * s, 42.f * s, 300.f * s, 16.f * s), juce::Justification::centredLeft);

    // zone centrale (espace des grains) et pied
    venom::drawPanel (g, centreArea.toFloat(), s);
    venom::drawPanel (g, footerArea.toFloat(), s);
    if (pageButtons[1].getToggleState() || pageButtons[2].getToggleState())
    {
        g.setColour (venom::dim);
        g.setFont (venom::font (11.f * s, 0.08f));
        g.drawText ("window", windowBox.getBounds().translated (0, -juce::roundToInt (16.f * s)).withHeight (juce::roundToInt (14.f * s)), juce::Justification::centred);
    }
}

void DdimEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    auto r = getLocalBounds();
    auto header = r.removeFromTop (juce::roundToInt (64.f * s));
    auto tabs = header.withTrimmedLeft (header.getWidth() / 2 - juce::roundToInt (180.f * s)).withWidth (juce::roundToInt (360.f * s))
                      .withSizeKeepingCentre (juce::roundToInt (360.f * s), juce::roundToInt (28.f * s));
    const int tw = tabs.getWidth() / 3;
    for (auto& b : pageButtons)
        b.setBounds (tabs.removeFromLeft (tw).reduced (juce::roundToInt (3.f * s), 0));

    r.reduce (juce::roundToInt (16.f * s), juce::roundToInt (8.f * s));
    footerArea = r.removeFromBottom (juce::roundToInt (130.f * s));
    r.removeFromBottom (juce::roundToInt (12.f * s));
    centreArea = r;
    grainView.setBounds (centreArea.reduced (juce::roundToInt (2.f * s)));

    auto f = footerArea.reduced (juce::roundToInt (12.f * s), juce::roundToInt (8.f * s));
    const int kw = juce::roundToInt (96.f * s);
    inputKnob.setBounds (f.removeFromLeft (kw));
    outputKnob.setBounds (f.removeFromRight (kw));
    mixKnob.setBounds (f.removeFromRight (kw));
    f.reduce (juce::roundToInt (20.f * s), 0);
    controlsArea = f;

    // controles visibles, centres dans le pied
    std::vector<juce::Component*> vis;
    for (auto& c : controls)
        if (c.comp->isVisible()) vis.push_back (c.comp.get());
    const int extra = windowBox.isVisible() ? 1 : 0;
    const int total = (int) vis.size() + extra;
    const int cw = juce::jmin (kw, f.getWidth() / juce::jmax (1, total));
    auto row = f.withSizeKeepingCentre (total * cw, f.getHeight());
    for (auto* c : vis)
        c->setBounds (row.removeFromLeft (cw).withSizeKeepingCentre (cw, juce::roundToInt ((float) f.getHeight() * (float) cw / (float) kw)));
    if (extra)
        windowBox.setBounds (row.removeFromLeft (cw).withSizeKeepingCentre (cw - juce::roundToInt (8.f * s), juce::roundToInt (26.f * s)));

    skin.applyLayout(); // Ecosysteme, toujours en dernier
}
