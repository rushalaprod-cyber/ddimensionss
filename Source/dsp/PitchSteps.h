#pragma once
#include <juce_core/juce_core.h>
#include <cmath>

// Paliers du pitch (STEP / SNAP). La quantification est appliquee AU SON (processeur) et a
// l'interface (le potard se cale sur les memes valeurs) : ce que l'on voit est ce que l'on entend.
namespace ddim
{
enum PitchMode { pitchContinuous = 0, pitchSemitone, pitchOctave, pitchCustom };

constexpr float pitchMin = -24.f, pitchMax = 24.f;

inline float quantizePitch (float st, int mode, float customStep) noexcept
{
    float q = st;
    switch (mode)
    {
        case pitchSemitone: q = std::round (st); break;
        case pitchOctave:   q = 12.f * std::round (st / 12.f); break;
        case pitchCustom:
        {
            // pas arrondi au centieme : 0.5 vaut exactement 0.5 (le parametre est stocke en normalise)
            const float step = juce::jlimit (0.01f, 24.f, std::round (customStep * 100.f) / 100.f);
            q = step * std::round (st / step);
            // un palier qui depasse la plage retombe sur le dernier palier valide
            while (q > pitchMax + 1.0e-4f) q -= step;
            while (q < pitchMin - 1.0e-4f) q += step;
            break;
        }
        default: break;
    }
    return juce::jlimit (pitchMin, pitchMax, q);
}

// nom de l'intervalle (francais, minuscules), vide si la valeur n'est pas un nombre entier de demi-tons
inline juce::String intervalName (float st)
{
    const float r = std::round (st);
    if (std::abs (st - r) > 0.005f) return {};
    const int n = std::abs ((int) r);
    static const char* names[12] = { "unisson", "seconde mineure", "seconde majeure", "tierce mineure", "tierce majeure",
                                     "quarte", "triton", "quinte", "sixte mineure", "sixte majeure", "septième mineure", "septième majeure" };
    const int oct = n / 12, rem = n % 12;
    juce::String s;
    if (oct == 1) s = "octave";
    else if (oct > 1) s = juce::String (oct) + " octaves";
    if (rem != 0 || oct == 0) s += (s.isEmpty() ? juce::String() : juce::String (" + ")) + juce::String::fromUTF8 (names[rem]);
    return s;
}

// texte du pitch : "+7 st" / "-0.35 st"
inline juce::String pitchText (float st)
{
    const float r = std::round (st);
    const bool whole = std::abs (st - r) < 0.005f;
    const juce::String v = whole ? juce::String ((int) r) : juce::String (st, 2);
    return (st > 0.0049f ? "+" : "") + v + " st";
}
}
