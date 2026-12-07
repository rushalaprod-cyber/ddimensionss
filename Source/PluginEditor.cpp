#include "PluginEditor.h"

namespace
{
    const char* pageNames[3] = { "easy", "advanced", "experimental" };
}

DdimEditor::DdimEditor (DdimProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      inputKnob (p.apvts, "input", "input"),
      mixKnob (p.apvts, "mix", "mix"),
      outputKnob (p.apvts, "output", "output")
{
    setLookAndFeel (&lnf);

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
    // phase 1 : les pages n'ont pas encore de controles propres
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

    // zone centrale (espace des particules, phase 6) et pied
    venom::drawPanel (g, centreArea.toFloat(), s);
    venom::drawPanel (g, footerArea.toFloat(), s);
    g.setColour (venom::dim.withAlpha (0.6f));
    g.setFont (venom::font (12.f * s, 0.1f));
    g.drawText (venom::lower ("moteur granulaire : phase 2"), centreArea, juce::Justification::centred);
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

    auto f = footerArea.reduced (juce::roundToInt (12.f * s), juce::roundToInt (8.f * s));
    const int kw = juce::roundToInt (96.f * s);
    inputKnob.setBounds (f.removeFromLeft (kw));
    outputKnob.setBounds (f.removeFromRight (kw));
    mixKnob.setBounds (f.removeFromRight (kw));

    skin.applyLayout(); // Ecosysteme, toujours en dernier
}
