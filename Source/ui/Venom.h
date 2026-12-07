#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Style VENOM de la suite, repris tel quel de ravenn 2.7 (Source/Views22.cpp, PluginEditor.h) :
// noir pur, un seul accent, textes en minuscules, police Aldine.
// But : un dossier que chaque plugin de la suite copie pour avoir exactement le meme rendu.
namespace venom
{
    // ---- couleurs (valeurs de ravenn)
    inline const juce::Colour bg      { 0xff000000 };
    inline const juce::Colour panel   { 0xff070708 };
    inline const juce::Colour edge    { 0xff1c1c21 };
    inline const juce::Colour track   { 0xff1f1f25 };
    inline const juce::Colour text    { 0xffe9eef3 };
    inline const juce::Colour dim     { 0xff738191 };

    // 8 accents VENOM : raven (violet profond, defaut), silver, blood, venom, abyss, ember, gold, ice
    constexpr int numAccents = 8;
    inline juce::Colour accent (int i)
    {
        static const juce::uint32 c[numAccents] = { 0xff8163ea, 0xffdcdce4, 0xffd8333c, 0xff86f25a,
                                                    0xff4a7dff, 0xffff7a3c, 0xffd6b26c, 0xff8fe0ff };
        return juce::Colour (c[juce::jlimit (0, numAccents - 1, i)]);
    }
    inline const char* accentName (int i)
    {
        static const char* n[numAccents] = { "raven", "silver", "blood", "venom", "abyss", "ember", "gold", "ice" };
        return n[juce::jlimit (0, numAccents - 1, i)];
    }

    // minuscules partout, accents compris (É -> é), quel que soit le systeme
    juce::String lower (const juce::String& s);
    inline juce::String lower (const char* s) { return lower (juce::String::fromUTF8 (s)); }

    // police Aldine embarquee, repli systeme
    juce::Font font (float height, float kerning = 0.f);

    void drawKnob (juce::Graphics&, juce::Rectangle<float> bounds, float pos, float zeroPos,
                   float startAngle, float endAngle, juce::Colour accent, float glow = 0.f, float zoom = 1.f);
    void drawPanel (juce::Graphics&, juce::Rectangle<float>, float scale);
    void drawBackground (juce::Graphics&, juce::Rectangle<float> area, juce::Point<float> vanishing, float scale);

    //==========================================================================
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        juce::Colour accentColour { accent (0) };

        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
        juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font ((float) h * 0.5f, 0.06f); }
        juce::Font getLabelFont (juce::Label& l) override { return font (l.getFont().getHeight(), 0.04f); }
        juce::Font getComboBoxFont (juce::ComboBox& b) override { return font ((float) b.getHeight() * 0.5f, 0.05f); }
        juce::Font getPopupMenuFont() override { return font (15.f, 0.05f); }
        juce::Label* createSliderTextBox (juce::Slider&) override;
    };

    //==========================================================================
    // Bouton rotatif VENOM : molette + nom et valeur ecrits dessous, en minuscules.
    // Double-clic = valeur par defaut, shift = reglage fin (comportement JUCE).
    class Knob : public juce::Component
    {
    public:
        Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
        void resized() override;
        void paint (juce::Graphics&) override;
        juce::Slider slider;
        const juce::String paramId;
    private:
        juce::String label;
        juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    };
}
