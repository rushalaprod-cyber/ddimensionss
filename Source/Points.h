#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/GrainEngine.h"

// Points de grains places a la main : identifiants des parametres, valeurs par defaut, lecture / ecriture
// (thread de l'interface uniquement), format texte versionne pour le presse-papiers et les presets de points.
namespace ddim
{
enum class PtField { on = 0, pos, pitch, mix, pan, size, dens, rev, mute, solo, count };
constexpr int numPtFields = (int) PtField::count;

const char* fieldKey (PtField);                       // "on", "pos", "pitch"...
juce::String pointParamId (int point, PtField);       // point 0 -> "p01_pitch"
juce::String pointParamName (int point, PtField);     // "Point 1 Pitch"
juce::NormalisableRange<float> pointRange (PtField);
float pointDefault (PtField);
juce::String pointValueText (PtField, float);         // texte affiche (dB, %, ms, st...)

constexpr float mixFloorDb = -60.f;                   // -60 dB = silence (-inf)
inline float mixDbToGain (float db) { return db <= mixFloorDb + 0.01f ? 0.f : juce::Decibels::decibelsToGain (db); }

struct PointData
{
    bool on = false, mute = false, solo = false;
    float pos = 250.f, pitch = 0.f, mix = 0.f, pan = 0.f, size = 120.f, dens = 8.f, rev = 0.f;

    float get (PtField) const;
    void set (PtField, float);
    void clampToRanges();
    bool operator== (const PointData&) const;
};
PointData defaultPoint();

// ---- acces aux parametres (thread de l'interface)
PointData readPoint (juce::AudioProcessorValueTreeState&, int point);
void writePoint (juce::AudioProcessorValueTreeState&, int point, const PointData&);   // gestes + notification de l'hote
void writeField (juce::AudioProcessorValueTreeState&, int point, PtField, float value);
int countActive (juce::AudioProcessorValueTreeState&);
int firstFree (juce::AudioProcessorValueTreeState&, int after = -1);

// ---- format texte (presse-papiers, fichiers .ddpts)
// <DDIM_POINTS format="ddimensionss-points" version="1"><POINT on="1" pos="250" .../></DDIM_POINTS>
constexpr const char* pointsFormat = "ddimensionss-points";
constexpr int pointsVersion = 1;
juce::String pointsToText (const std::vector<PointData>&, const juce::String& name = {});
// valide et borne les valeurs ; renvoie false (avec un message en francais) si le texte n'est pas un jeu de points valide
bool pointsFromText (const juce::String&, std::vector<PointData>& out, juce::String& error, juce::String* name = nullptr);

// ---- jeux de points : usine + fichiers .ddpts dans Documents/ddimensionss/Points
struct PointSet { juce::String name, description; std::vector<PointData> points; };
std::vector<PointSet> makeFactoryPointSets();

class PointPresets
{
public:
    PointPresets();
    juce::StringArray getFactoryNames() const;
    juce::StringArray getUserNames() const;
    juce::StringArray getAllNames() const;
    bool isFactory (const juce::String&) const;
    juce::String descriptionOf (const juce::String&) const;
    bool get (const juce::String& name, std::vector<PointData>& out) const;
    bool save (const juce::String& name, const std::vector<PointData>&);
    bool remove (const juce::String& name);
    juce::String neighbour (const juce::String& current, int delta) const;
    static juce::File getDirectory();
    static constexpr const char* fileExtension = ".ddpts";
private:
    std::vector<PointSet> factory;
};
}
