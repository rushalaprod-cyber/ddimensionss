#pragma once
#include "Venom.h"
#include "../dsp/GrainEngine.h"

// Espace des grains : chaque point est un grain reellement ne dans le moteur audio
// (evenements lus dans la file sans verrou). x = position dans le buffer (droite = maintenant,
// gauche = passe), y = transposition, taille = duree du grain, eclat = amplitude.
// Phase 6 : passage en particules 3D ; les donnees restent celles du moteur.
class GrainView : public juce::Component, private juce::Timer
{
public:
    explicit GrainView (ddim::GrainEngine& e) : engine (e) { startTimerHz (60); setInterceptsMouseClicks (false, false); }
    juce::Colour accent { venom::accent (0) };

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (18.f, 14.f);
        // graduations du temps (0 a 4 s derriere la tete d'ecriture)
        g.setFont (venom::font (11.f, 0.08f));
        for (int s = 0; s <= 4; ++s)
        {
            const float x = r.getRight() - r.getWidth() * (float) s / 4.f;
            g.setColour (venom::edge);
            g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom() - 14.f);
            g.setColour (venom::dim.withAlpha (0.7f));
            g.drawText (s == 0 ? juce::String ("now") : "-" + juce::String (s) + " s", juce::Rectangle<float> (x - 30.f, r.getBottom() - 12.f, 60.f, 12.f), juce::Justification::centred);
        }
        g.setColour (venom::edge);
        g.drawHorizontalLine (juce::roundToInt (yForPitch (r, 0.f)), r.getX(), r.getRight());
        g.setColour (venom::dim.withAlpha (0.7f));
        for (int st : { 24, 12, 0, -12, -24 })
            g.drawText ((st > 0 ? "+" : "") + juce::String (st) + " st", juce::Rectangle<float> (r.getX() + 4.f, yForPitch (r, (float) st) - 7.f, 60.f, 14.f), juce::Justification::centredLeft);

        for (const auto& p : particles)
        {
            if (p.life <= 0.f) continue;
            const float x = r.getRight() - r.getWidth() * p.e.position01;
            const float y = yForPitch (r, p.e.pitchSemis);
            const float rad = juce::jlimit (1.5f, 14.f, 1.2f + std::sqrt (p.e.sizeMs) * 0.55f);
            const float a = p.life * juce::jlimit (0.25f, 1.f, p.e.amp * 1.4f);
            g.setColour (accent.withAlpha (a * 0.18f));
            g.fillEllipse (juce::Rectangle<float> (rad * 4.f, rad * 4.f).withCentre ({ x, y }));
            g.setColour (accent.brighter (0.4f).withAlpha (a));
            g.fillEllipse (juce::Rectangle<float> (rad * 2.f, rad * 2.f).withCentre ({ x, y }));
        }

        g.setColour (venom::dim);
        g.setFont (venom::font (12.f, 0.08f));
        g.drawText (juce::String (engine.activeGrains()) + " grains", getLocalBounds().reduced (18, 10), juce::Justification::topRight);
    }

private:
    static float yForPitch (juce::Rectangle<float> r, float st)
    {
        const float h = r.getHeight() - 20.f;
        return r.getY() + h * 0.5f - (st / 24.f) * h * 0.46f;
    }

    void timerCallback() override
    {
        ddim::GrainEvent buf[256];
        int n;
        while ((n = engine.readEvents (buf, 256)) > 0)
            for (int i = 0; i < n; ++i)
            {
                auto& p = particles[(size_t) next];
                next = (next + 1) % (int) particles.size();
                p.e = buf[i];
                p.life = 1.f;
            }
        for (auto& p : particles)
            if (p.life > 0.f)
                p.life -= 1.f / 40.f;   // trace qui s'eteint en 2/3 s (aucun mouvement invente)
        repaint();
    }

    struct Particle { ddim::GrainEvent e; float life = 0.f; };
    ddim::GrainEngine& engine;
    std::array<Particle, 600> particles {};
    int next = 0;
};
