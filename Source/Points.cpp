#include "Points.h"
#include "dsp/PitchSteps.h"

namespace ddim
{
const char* fieldKey (PtField f)
{
    switch (f)
    {
        case PtField::on: return "on";       case PtField::pos: return "pos";
        case PtField::pitch: return "pitch"; case PtField::mix: return "mix";
        case PtField::pan: return "pan";     case PtField::size: return "size";
        case PtField::dens: return "dens";   case PtField::rev: return "rev";
        case PtField::mute: return "mute";   case PtField::solo: return "solo";
        case PtField::count: break;
    }
    return "";
}

juce::String pointParamId (int point, PtField f)
{
    return "p" + juce::String (point + 1).paddedLeft ('0', 2) + "_" + fieldKey (f);
}

juce::String pointParamName (int point, PtField f)
{
    static const char* names[] = { "On", "Position", "Pitch", "Mix", "Pan", "Size", "Density", "Reverse", "Mute", "Solo" };
    return "Point " + juce::String (point + 1) + " " + names[(int) f];
}

juce::NormalisableRange<float> pointRange (PtField f)
{
    auto skew = [] (float lo, float hi, float centre) { juce::NormalisableRange<float> r (lo, hi); r.setSkewForCentre (centre); return r; };
    switch (f)
    {
        case PtField::pos:   return { 0.f, 4000.f, 0.1f };   // lineaire : glisser dans la vue = meme echelle
        case PtField::pitch: return { pitchMin, pitchMax, 0.01f };
        case PtField::mix:   return { mixFloorDb, 6.f, 0.1f };
        case PtField::pan:   return { -100.f, 100.f, 0.1f };
        case PtField::size:  return skew (1.f, 2000.f, 120.f);
        case PtField::dens:  return skew (0.5f, 100.f, 8.f);
        case PtField::rev:   return { 0.f, 100.f, 0.1f };
        default:             return { 0.f, 1.f, 1.f };       // on / mute / solo
    }
}

float pointDefault (PtField f) { return defaultPoint().get (f); }

juce::String pointValueText (PtField f, float v)
{
    using juce::String;
    switch (f)
    {
        case PtField::pos:   return v < 1000.f ? String (juce::roundToInt (v)) + " ms" : String (v * 0.001f, 2) + " s";
        case PtField::pitch: return pitchText (v);
        case PtField::mix:   return v <= mixFloorDb + 0.01f ? String ("-inf dB") : (v > 0.04f ? "+" : "") + String (v, 1) + " dB";
        case PtField::pan:   return std::abs (v) < 0.5f ? String ("centre") : (v < 0 ? "g " : "d ") + String (juce::roundToInt (std::abs (v)));
        case PtField::size:  return v < 10.f ? String (v, 1) + " ms" : (v < 1000.f ? String (juce::roundToInt (v)) + " ms" : String (v * 0.001f, 2) + " s");
        case PtField::dens:  return String (v, v < 10.f ? 1 : 0) + " /s";
        case PtField::rev:   return String (juce::roundToInt (v)) + " %";
        default:             return v > 0.5f ? "on" : "off";
    }
}

//==============================================================================
float PointData::get (PtField f) const
{
    switch (f)
    {
        case PtField::on: return on ? 1.f : 0.f;     case PtField::pos: return pos;
        case PtField::pitch: return pitch;           case PtField::mix: return mix;
        case PtField::pan: return pan;               case PtField::size: return size;
        case PtField::dens: return dens;             case PtField::rev: return rev;
        case PtField::mute: return mute ? 1.f : 0.f; case PtField::solo: return solo ? 1.f : 0.f;
        case PtField::count: break;
    }
    return 0.f;
}

void PointData::set (PtField f, float v)
{
    switch (f)
    {
        case PtField::on: on = v > 0.5f; break;      case PtField::pos: pos = v; break;
        case PtField::pitch: pitch = v; break;       case PtField::mix: mix = v; break;
        case PtField::pan: pan = v; break;           case PtField::size: size = v; break;
        case PtField::dens: dens = v; break;         case PtField::rev: rev = v; break;
        case PtField::mute: mute = v > 0.5f; break;  case PtField::solo: solo = v > 0.5f; break;
        case PtField::count: break;
    }
}

void PointData::clampToRanges()
{
    const auto def = defaultPoint();
    for (int i = 0; i < numPtFields; ++i)
    {
        const auto f = (PtField) i;
        float v = get (f);
        if (! std::isfinite (v)) v = def.get (f);
        const auto r = pointRange (f);
        set (f, r.snapToLegalValue (juce::jlimit (r.start, r.end, v)));
    }
}

bool PointData::operator== (const PointData& o) const
{
    for (int i = 0; i < numPtFields; ++i)
        if (std::abs (get ((PtField) i) - o.get ((PtField) i)) > 1.0e-3f) return false;
    return true;
}

PointData defaultPoint() { return {}; }

//==============================================================================
static juce::RangedAudioParameter* param (juce::AudioProcessorValueTreeState& st, int point, PtField f)
{
    return st.getParameter (pointParamId (point, f));
}

PointData readPoint (juce::AudioProcessorValueTreeState& st, int point)
{
    PointData d;
    for (int i = 0; i < numPtFields; ++i)
        if (auto* p = st.getRawParameterValue (pointParamId (point, (PtField) i)))
            d.set ((PtField) i, p->load());
    return d;
}

void writeField (juce::AudioProcessorValueTreeState& st, int point, PtField f, float value)
{
    if (auto* p = param (st, point, f))
    {
        const float v = p->convertTo0to1 (value);
        if (std::abs (p->getValue() - v) < 1.0e-7f) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (v);
        p->endChangeGesture();
    }
}

void writePoint (juce::AudioProcessorValueTreeState& st, int point, const PointData& d)
{
    auto c = d;
    c.clampToRanges();
    for (int i = 0; i < numPtFields; ++i)
        writeField (st, point, (PtField) i, c.get ((PtField) i));
}

int countActive (juce::AudioProcessorValueTreeState& st)
{
    int n = 0;
    for (int k = 0; k < maxPoints; ++k)
        n += st.getRawParameterValue (pointParamId (k, PtField::on))->load() > 0.5f ? 1 : 0;
    return n;
}

int firstFree (juce::AudioProcessorValueTreeState& st, int after)
{
    for (int k = after + 1; k < maxPoints; ++k)
        if (st.getRawParameterValue (pointParamId (k, PtField::on))->load() < 0.5f) return k;
    return -1;
}

//==============================================================================
juce::String pointsToText (const std::vector<PointData>& pts, const juce::String& name)
{
    juce::XmlElement root ("DDIM_POINTS");
    root.setAttribute ("format", pointsFormat);
    root.setAttribute ("version", pointsVersion);
    if (name.isNotEmpty()) root.setAttribute ("name", name);
    for (auto d : pts)
    {
        d.clampToRanges();
        auto* e = root.createNewChildElement ("POINT");
        for (int i = 0; i < numPtFields; ++i)
            e->setAttribute (fieldKey ((PtField) i), juce::String (d.get ((PtField) i), 3).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."));
    }
    return root.toString (juce::XmlElement::TextFormat().singleLine().withoutHeader());
}

bool pointsFromText (const juce::String& text, std::vector<PointData>& out, juce::String& error, juce::String* name)
{
    out.clear();
    auto xml = juce::parseXML (text.trim());
    if (xml == nullptr || ! xml->hasTagName ("DDIM_POINTS") || xml->getStringAttribute ("format") != pointsFormat)
    {
        error = "le presse-papiers ne contient pas de points ddimensionss";
        return false;
    }
    const int version = xml->getIntAttribute ("version", 0);
    if (version < 1 || version > pointsVersion)
    {
        error = "format de points version " + juce::String (version) + " : mets ddimensionss a jour pour le lire";
        return false;
    }
    if (name != nullptr) *name = xml->getStringAttribute ("name");
    for (auto* e : xml->getChildWithTagNameIterator ("POINT"))
    {
        if ((int) out.size() >= maxPoints)
        {
            error = "plus de " + juce::String (maxPoints) + " points : donnees refusees";
            out.clear();
            return false;
        }
        auto d = defaultPoint();
        for (int i = 0; i < numPtFields; ++i)
        {
            const auto key = fieldKey ((PtField) i);
            if (e->hasAttribute (key)) d.set ((PtField) i, (float) e->getStringAttribute (key).getDoubleValue());
        }
        d.on = true;   // un point copie existe toujours
        d.clampToRanges();
        out.push_back (d);
    }
    return true;
}

//==============================================================================
namespace
{
    PointData pt (float pos, float pitch, float mix = 0.f, float pan = 0.f, float size = 160.f, float dens = 8.f, float rev = 0.f)
    {
        PointData d; d.on = true; d.pos = pos; d.pitch = pitch; d.mix = mix; d.pan = pan; d.size = size; d.dens = dens; d.rev = rev;
        return d;
    }
}

std::vector<PointSet> makeFactoryPointSets()
{
    std::vector<PointSet> s;
    s.push_back ({ "vide", "aucun point : seul le nuage joue", {} });
    s.push_back ({ "accord majeur", "fondamentale, tierce majeure et quinte, ouvertes en stereo",
                   { pt (220, 0, -2, 0), pt (300, 4, -5, -45), pt (380, 7, -5, 45) } });
    s.push_back ({ "accord mineur", "fondamentale, tierce mineure et quinte",
                   { pt (220, 0, -2, 0), pt (300, 3, -5, -45), pt (380, 7, -5, 45) } });
    s.push_back ({ "quinte et octave", "puissance sans tierce : quinte et octave au-dessus",
                   { pt (200, 0, -2), pt (320, 7, -6, -35), pt (440, 12, -9, 35) } });
    s.push_back ({ "octaves empilees", "la meme note sur quatre octaves",
                   { pt (240, -12, -6), pt (240, 0, -3), pt (360, 12, -8, -30), pt (480, 24, -14, 30) } });
    s.push_back ({ "sus2 aerien", "seconde et quinte, grains longs et lents",
                   { pt (300, 0, -4, 0, 380, 5), pt (520, 2, -7, -50, 380, 5), pt (740, 7, -7, 50, 380, 5), pt (960, 14, -12, 0, 380, 4) } });
    s.push_back ({ "maj7 doux", "accord de septieme majeure, tres fondu",
                   { pt (260, 0, -5, 0, 300, 7), pt (380, 4, -8, -40, 300, 7), pt (500, 7, -8, 40, 300, 7), pt (620, 11, -11, 0, 300, 6) } });
    s.push_back ({ "echo rythmique", "quatre repetitions qui s'eloignent et s'eteignent",
                   { pt (125, 0, -2, -30, 90, 10), pt (250, 0, -5, 30, 90, 10), pt (375, 0, -8, -30, 90, 10), pt (500, 0, -11, 30, 90, 10) } });
    s.push_back ({ "ping-pong", "deux echos aux extremites gauche et droite",
                   { pt (180, 0, -3, -100, 110, 9), pt (360, 0, -5, 100, 110, 9) } });
    s.push_back ({ "cascade descendante", "des repetitions qui descendent par quartes et octaves",
                   { pt (200, 0, -3), pt (400, -5, -5, -30), pt (600, -12, -7, 30), pt (800, -17, -9, -30), pt (1000, -24, -11, 30) } });
    s.push_back ({ "shimmer", "octave, douzieme et deux octaves au-dessus, en voile",
                   { pt (450, 12, -8, -40, 420, 10), pt (700, 19, -12, 40, 420, 9), pt (950, 24, -15, 0, 420, 8) } });
    s.push_back ({ "sub octave", "une octave en dessous pour epaissir",
                   { pt (180, -12, -3, 0, 220, 9), pt (260, 0, -8, 0, 140, 8) } });
    s.push_back ({ "harmoniques", "octave, douzieme, deux octaves et tierce : harmoniques de plus en plus faibles",
                   { pt (220, 0, -3), pt (300, 12, -7, -25), pt (380, 19, -10, 25), pt (460, 24, -13, -40), pt (540, 16, -16, 40) } });
    s.push_back ({ "a l'envers", "trois points lus a l'envers, effet de souffle inverse",
                   { pt (600, 0, -4, -30, 500, 5, 100), pt (900, 7, -7, 30, 500, 5, 100), pt (1200, 12, -9, 0, 500, 4, 100) } });
    s.push_back ({ "poussiere", "grains minuscules et rapides eparpilles dans l'aigu",
                   { pt (150, 12, -10, -70, 12, 40), pt (320, 19, -12, 70, 10, 45), pt (510, 24, -14, -20, 8, 50), pt (700, 17, -12, 30, 14, 35) } });
    s.push_back ({ "gamme pentatonique", "les 16 points : pentatonique majeure sur trois octaves, a 4 s de profondeur",
                   [] {
                       std::vector<PointData> v;
                       const float steps[] = { -12, -10, -8, -5, -3, 0, 2, 4, 7, 9, 12, 14, 16, 19, 21, 24 };
                       for (int i = 0; i < 16; ++i)
                           v.push_back (pt (150.f + (float) i * 240.f, steps[i], -14.f, (i % 2 == 0 ? -1.f : 1.f) * (float) (20 + (i * 5) % 60), 200.f, 4.f));
                       return v;
                   }() });
    return s;
}

PointPresets::PointPresets() : factory (makeFactoryPointSets()) {}

juce::StringArray PointPresets::getFactoryNames() const
{
    juce::StringArray n;
    for (auto& f : factory) n.add (f.name);
    return n;
}

juce::File PointPresets::getDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("ddimensionss").getChildFile ("Points");
}

juce::StringArray PointPresets::getUserNames() const
{
    juce::StringArray n;
    for (auto& f : getDirectory().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension))
        if (! isFactory (f.getFileNameWithoutExtension())) n.add (f.getFileNameWithoutExtension());
    n.sortNatural();
    return n;
}

juce::StringArray PointPresets::getAllNames() const
{
    auto n = getFactoryNames();
    n.addArray (getUserNames());
    return n;
}

bool PointPresets::isFactory (const juce::String& name) const { return getFactoryNames().contains (name); }

juce::String PointPresets::descriptionOf (const juce::String& name) const
{
    for (auto& f : factory) if (f.name == name) return f.description;
    return isFactory (name) ? juce::String() : juce::String ("jeu de points utilisateur");
}

bool PointPresets::get (const juce::String& name, std::vector<PointData>& out) const
{
    for (auto& f : factory)
        if (f.name == name) { out = f.points; return true; }
    auto file = getDirectory().getChildFile (name + fileExtension);
    juce::String err;
    return file.existsAsFile() && pointsFromText (file.loadFileAsString(), out, err);
}

bool PointPresets::save (const juce::String& rawName, const std::vector<PointData>& pts)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty() || isFactory (name)) return false;
    auto dir = getDirectory();
    return dir.createDirectory() && dir.getChildFile (name + fileExtension).replaceWithText (pointsToText (pts, name));
}

bool PointPresets::remove (const juce::String& name)
{
    if (isFactory (name)) return false;
    auto f = getDirectory().getChildFile (name + fileExtension);
    return f.existsAsFile() && (f.moveToTrash() || f.deleteFile());
}

juce::String PointPresets::neighbour (const juce::String& current, int delta) const
{
    const auto all = getAllNames();
    if (all.isEmpty()) return {};
    const int i = all.indexOf (current);
    const int n = all.size();
    return all[((i < 0 ? 0 : i + delta) % n + n) % n];
}
}
