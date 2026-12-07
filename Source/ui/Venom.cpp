#include "Venom.h"
#include <BinaryData.h>

namespace venom
{
juce::String lower (const juce::String& s)
{
    juce::String out;
    out.preallocateBytes (s.getNumBytesAsUTF8() + 4);
    for (auto p = s.getCharPointer(); ! p.isEmpty();)
    {
        auto c = p.getAndAdvance();
        if (c >= 'A' && c <= 'Z') c += 32;
        else if (c >= 0xC0 && c <= 0xDE && c != 0xD7) c += 32;
        else if (c == 0x152) c = 0x153;
        else if (c == 0x178) c = 0xFF;
        out += juce::String::charToString (c);
    }
    return out;
}

static juce::Typeface::Ptr aldine()
{
    static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor (BinaryData::aldine_otf, BinaryData::aldine_otfSize);
    return tf;
}

juce::Font font (float h, float kerning)
{
    if (auto tf = aldine())
        return juce::Font (juce::FontOptions (tf).withHeight (juce::jmax (6.f, h * 0.98f)).withKerningFactor (kerning * 0.6f));
    return juce::Font (juce::FontOptions (juce::jmax (6.f, h)).withKerningFactor (kerning));
}

void drawKnob (juce::Graphics& g, juce::Rectangle<float> b, float pos, float zero, float a0, float a1, juce::Colour acc, float glow, float zoom)
{
    using namespace juce;
    const float r = b.getWidth() * 0.5f;
    const auto c = b.getCentre();
    const float lw = jmax (1.6f, r * 0.05f);
    const float tr = r * 0.92f;
    Path trk; trk.addCentredArc (c.x, c.y, tr, tr, 0.f, a0, a1, true);
    g.setColour (track);
    g.strokePath (trk, PathStrokeType (lw, PathStrokeType::curved, PathStrokeType::rounded));
    const float az = a0 + zero * (a1 - a0), ap = a0 + pos * (a1 - a0);
    if (std::abs (ap - az) > 0.002f)
    {
        Path v; v.addCentredArc (c.x, c.y, tr, tr, 0.f, jmin (az, ap), jmax (az, ap), true);
        if (glow > 0.f)
        {
            g.setColour (acc.withAlpha (0.16f * glow));
            g.strokePath (v, PathStrokeType (lw * 3.2f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (acc);
        g.strokePath (v, PathStrokeType (lw, PathStrokeType::curved, PathStrokeType::rounded));
    }
    const float kr = r * 0.72f * zoom;
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillEllipse (Rectangle<float> (kr * 2.f, kr * 2.f).withCentre (c.translated (0, kr * 0.08f)));
    g.setGradientFill (ColourGradient (Colour (0xff3a3a42).brighter (0.12f * glow), c.x - kr * 0.2f, c.y - kr * 0.44f, Colour (0xff0c0c0e), c.x + kr * 0.5f, c.y + kr, true));
    g.fillEllipse (Rectangle<float> (kr * 2.f, kr * 2.f).withCentre (c));
    g.setColour (Colour (0xff2c2c33));
    g.drawEllipse (Rectangle<float> (kr * 2.f, kr * 2.f).withCentre (c), 1.f);
    g.setColour (Colours::black.withAlpha (0.45f));
    for (int i = 0; i < 48; ++i)
    {
        const float a = (float) i * MathConstants<float>::twoPi / 48.f;
        g.drawLine ({ c.getPointOnCircumference (kr * 0.97f, a), c.getPointOnCircumference (kr * 0.86f, a) }, jmax (0.6f, r * 0.016f));
    }
    const float cr = kr * 0.75f;
    g.setColour (Colour (0xff16161a));
    g.fillEllipse (Rectangle<float> (cr * 2.f, cr * 2.f).withCentre (c));
    g.setColour (Colour (0xff26262c));
    g.drawEllipse (Rectangle<float> (cr * 2.f, cr * 2.f).withCentre (c), 1.f);
    const auto dp = c.getPointOnCircumference (cr * 0.78f, ap);
    g.setColour (acc);
    g.fillEllipse (Rectangle<float> (r * 0.09f, r * 0.09f).withCentre (dp));
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> a, float s)
{
    const float rad = 10.f * s;
    g.setColour (panel.withAlpha (0.96f));
    g.fillRoundedRectangle (a, rad);
    g.setColour (edge);
    g.drawRoundedRectangle (a.reduced (0.5f), rad, 1.f);
}

void drawBackground (juce::Graphics& g, juce::Rectangle<float> a, juce::Point<float> vp, float s)
{
    using namespace juce;
    g.setColour (bg);
    g.fillRect (a);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.022f), vp.x, vp.y, Colours::transparentWhite, vp.x + a.getWidth() * 0.4f, vp.y, true));
    g.fillRect (a);
    const float floorY = vp.y + a.getHeight() * 0.17f, ceilY = vp.y - a.getHeight() * 0.17f;
    for (int i = -12; i <= 12; ++i)
    {
        const float bx = vp.x + (float) i * a.getWidth() * 0.094f;
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.0f), 0, floorY, Colours::white.withAlpha (0.04f), 0, a.getBottom(), false));
        g.drawLine (vp.x + (float) i * 14.f * s, floorY, bx, a.getBottom(), 1.f);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.0f), 0, ceilY, Colours::white.withAlpha (0.018f), 0, a.getY(), false));
        g.drawLine (vp.x + (float) i * 14.f * s, ceilY, bx, a.getY(), 1.f);
    }
    for (int j = 1; j <= 9; ++j)
    {
        const float z = std::pow ((float) j / 9.f, 2.2f);
        g.setColour (Colours::white.withAlpha (0.006f + 0.018f * z));
        g.drawHorizontalLine (roundToInt (floorY + (a.getBottom() - floorY) * z), a.getX(), a.getRight());
        g.setColour (Colours::white.withAlpha (0.004f + 0.01f * z));
        g.drawHorizontalLine (roundToInt (ceilY - (ceilY - a.getY()) * z), a.getX(), a.getRight());
    }
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, dim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::textColourOffId, dim);
    setColour (juce::TextButton::textColourOnId, text);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, edge);
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::outlineColourId, edge);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, dim);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const float d = (float) juce::jmin (w, h);
    auto b = juce::Rectangle<float> (d, d).withCentre (juce::Rectangle<int> (x, y, w, h).toFloat().getCentre());
    // zero : position "neutre" du parametre (ex. pitch 0) pour un arc bipolaire
    const auto& props = s.getProperties();
    const float zero = props.contains ("zero") ? (float) props["zero"] : 0.f;
    const float glow = s.isMouseButtonDown() ? 1.f : (s.isMouseOverOrDragging() ? 0.5f : 0.f);
    drawKnob (g, b, pos, zero, a0, a1, accentColour, glow);   // charte ravenn : pas de zoom au survol
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? accentColour.withAlpha (0.14f) : panel);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? accentColour.withAlpha (0.8f) : (over ? edge.brighter (0.4f) : edge));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.f);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? text : dim);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawText (lower (b.getButtonText()), b.getLocalBounds(), juce::Justification::centred);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setJustificationType (juce::Justification::centred);
    return l;
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& lbl)
    : paramId (id), label (lower (lbl)), attachment (state, id, slider)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setName (label);
    // arc bipolaire seulement pour les parametres qui passent par 0 (gain en dB, pitch...)
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id)))
    {
        const auto& range = p->getNormalisableRange();
        if (range.start < 0.f && range.end > 0.f)
            slider.getProperties().set ("zero", p->convertTo0to1 (0.f));
    }
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
    setName (label);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (juce::roundToInt ((float) getHeight() * 0.3f));
    slider.setBounds (r);
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto t = r.removeFromBottom (r.getHeight() * 0.3f);
    const float h = t.getHeight() * 0.42f;
    g.setColour (text);
    g.setFont (font (h, 0.06f));
    g.drawText (label, t.removeFromTop (t.getHeight() * 0.5f), juce::Justification::centred);
    g.setColour (dim);
    g.setFont (font (h * 0.9f, 0.04f));
    g.drawText (lower (slider.getTextFromValue (slider.getValue())), t, juce::Justification::centredTop);
}
}
