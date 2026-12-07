#include "PointsUI.h"

using ddim::PointData;
using ddim::PtField;

namespace
{
    juce::String& internalClipboard()
    {
        // copie interne partagee par toutes les instances chargees dans le meme processus (l'hote) :
        // sert si le presse-papiers systeme est indisponible ou a ete remplace entre-temps
        static juce::String text;
        return text;
    }
    double now() { return juce::Time::getMillisecondCounterHiRes(); }
    juce::String plural (int n, const char* one, const char* many) { return juce::String (n) + " " + juce::String::fromUTF8 (n > 1 ? many : one); }
}

PointsController::PointsController (DdimProcessor& p) : proc (p) { flashTime.fill (-1.0e9); }

juce::Colour PointsController::colourFor (int k)
{
    // 16 teintes reparties (nombre d'or), depart sur le violet de ravenn ; saturation moderee (charte venom)
    const float hue = std::fmod (0.70f + 0.618034f * (float) k, 1.f);
    return juce::Colour::fromHSV (hue, 0.52f, 0.98f, 1.f);
}

bool PointsController::isOn (int k) const
{
    return k >= 0 && k < ddim::maxPoints && proc.apvts.getRawParameterValue (ddim::pointParamId (k, PtField::on))->load() > 0.5f;
}

float PointsController::pitchStep() const
{
    const int mode = (int) proc.apvts.getRawParameterValue ("pitchMode")->load();
    if (mode == ddim::pitchSemitone) return 1.f;
    if (mode == ddim::pitchOctave) return 12.f;
    if (mode == ddim::pitchCustom) return proc.apvts.getRawParameterValue ("pitchStep")->load();
    return 0.f;
}

float PointsController::quantize (float pitch) const
{
    return ddim::quantizePitch (pitch, (int) proc.apvts.getRawParameterValue ("pitchMode")->load(),
                                proc.apvts.getRawParameterValue ("pitchStep")->load());
}

//==============================================================================
void PointsController::selectOnly (int k) { selection.clearQuick(); if (isOn (k)) { selection.add (k); primary = k; } else primary = -1; changed(); }
void PointsController::toggle (int k)
{
    if (! isOn (k)) return;
    if (selection.contains (k)) { selection.removeFirstMatchingValue (k); if (primary == k) primary = selection.isEmpty() ? -1 : selection.getLast(); }
    else { selection.add (k); primary = k; }
    changed();
}
void PointsController::setSelection (const juce::Array<int>& s)
{
    selection.clearQuick();
    for (int k : s) if (isOn (k)) selection.addIfNotAlreadyThere (k);
    primary = selection.isEmpty() ? -1 : (selection.contains (primary) ? primary : selection.getFirst());
    changed();
}
void PointsController::selectAll() { juce::Array<int> a; for (int k = 0; k < ddim::maxPoints; ++k) if (isOn (k)) a.add (k); setSelection (a); }
void PointsController::clearSelection() { selection.clearQuick(); primary = -1; changed(); }
void PointsController::prune()
{
    bool any = false;
    for (int i = selection.size(); --i >= 0;)
        if (! isOn (selection[i])) { selection.remove (i); any = true; }
    if (primary >= 0 && ! isOn (primary)) { primary = selection.isEmpty() ? -1 : selection.getLast(); any = true; }
    if (any) changed();
}

int PointsController::freeCount() const
{
    int n = 0;
    for (int k = 0; k < ddim::maxPoints; ++k) n += isOn (k) ? 0 : 1;
    return n;
}

std::vector<PointData> PointsController::selectedData() const
{
    auto s = selection;
    s.sort();
    std::vector<PointData> v;
    for (int k : s) v.push_back (ddim::readPoint (proc.apvts, k));
    return v;
}

void PointsController::flash (const juce::Array<int>& pts) { for (int k : pts) flashTime[(size_t) k] = now(); }

void PointsController::message (const juce::String& t, bool ok)
{
    lastMessage = t; lastOk = ok; messageTime = now();
    changed();
}

//==============================================================================
bool PointsController::readClipboard (std::vector<PointData>& out, juce::String& error)
{
    const auto sys = juce::SystemClipboard::getTextFromClipboard();
    if (ddim::pointsFromText (sys, out, error)) return true;
    juce::String err2;
    if (internalClipboard().isNotEmpty() && ddim::pointsFromText (internalClipboard(), out, err2)) return true;
    if (sys.trim().isEmpty() && internalClipboard().isEmpty()) error = juce::String::fromUTF8 ("rien à coller : copie d'abord un ou plusieurs points");
    return false;
}

void PointsController::writeClipboard (const std::vector<PointData>& pts)
{
    const auto t = ddim::pointsToText (pts);
    internalClipboard() = t;
    juce::SystemClipboard::copyTextToClipboard (t);
}

//==============================================================================
int PointsController::addPoint (float posMs, float pitch)
{
    const int k = ddim::firstFree (proc.apvts);
    if (k < 0) { message (juce::String::fromUTF8 ("16 points maximum : supprime un point pour en ajouter un"), false); return -1; }
    begin ("ajouter un point");
    auto d = ddim::defaultPoint();
    d.on = true;
    d.pos = posMs;
    d.pitch = quantize (pitch);
    ddim::writePoint (proc.apvts, k, d);
    end();
    selectOnly (k);
    flash ({ k });
    message (juce::String::fromUTF8 ("point ") + juce::String (k + 1) + juce::String::fromUTF8 (" ajouté"));
    return k;
}

bool PointsController::copyPoint()
{
    if (primary < 0) { message (juce::String::fromUTF8 ("sélectionne un point à copier"), false); return false; }
    writeClipboard ({ ddim::readPoint (proc.apvts, primary) });
    flash ({ primary });
    message (juce::String::fromUTF8 ("point ") + juce::String (primary + 1) + juce::String::fromUTF8 (" copié"));
    return true;
}

bool PointsController::copySelection()
{
    if (selection.isEmpty()) { message (juce::String::fromUTF8 ("aucun point sélectionné"), false); return false; }
    writeClipboard (selectedData());
    flash (selection);
    message (plural (selection.size(), "point copié", "points copiés"));
    return true;
}

bool PointsController::pastePoint()
{
    std::vector<PointData> clip;
    juce::String err;
    if (! readClipboard (clip, err)) { message (err, false); return false; }
    if (clip.empty()) { message (juce::String::fromUTF8 ("le presse-papiers ne contient aucun point"), false); return false; }
    if (selection.isEmpty()) { message (juce::String::fromUTF8 ("sélectionne le point qui doit recevoir les réglages (ou colle la sélection)"), false); return false; }
    begin ("coller sur le point");
    auto d = clip.front();
    d.on = true;
    for (int k : selection) ddim::writePoint (proc.apvts, k, d);
    end();
    flash (selection);
    message (juce::String::fromUTF8 ("réglages collés sur ") + plural (selection.size(), "point", "points")
             + (clip.size() > 1 ? juce::String::fromUTF8 (" (1er des ") + juce::String ((int) clip.size()) + juce::String::fromUTF8 (" points copiés)") : juce::String()));
    return true;
}

bool PointsController::pasteSelection()
{
    std::vector<PointData> clip;
    juce::String err;
    if (! readClipboard (clip, err)) { message (err, false); return false; }
    if (clip.empty()) { message (juce::String::fromUTF8 ("le presse-papiers ne contient aucun point"), false); return false; }
    const int free = freeCount();
    if (free < (int) clip.size())
    {
        // jamais de suppression silencieuse : on ne colle rien et on explique
        message (plural ((int) clip.size(), "point copié", "points copiés") + ", " + plural (free, "place libre", "places libres")
                 + juce::String::fromUTF8 (" : rien n'a été collé. supprime des points ou copie-en moins."), false);
        return false;
    }
    begin ("coller la sélection");
    juce::Array<int> created;
    int k = -1;
    for (auto d : clip)
    {
        k = ddim::firstFree (proc.apvts, k);
        d.on = true;
        ddim::writePoint (proc.apvts, k, d);   // memes positions, pitches et reglages
        created.add (k);
    }
    end();
    setSelection (created);
    flash (created);
    message (plural (created.size(), "point collé", "points collés"));
    return true;
}

bool PointsController::duplicate()
{
    if (selection.isEmpty()) { message (juce::String::fromUTF8 ("sélectionne un point à dupliquer"), false); return false; }
    const auto src = selectedData();
    if (freeCount() < (int) src.size())
    {
        message (juce::String::fromUTF8 ("pas assez de places libres pour dupliquer ") + plural ((int) src.size(), "point", "points")
                 + juce::String::fromUTF8 (" : rien n'a été fait"), false);
        return false;
    }
    begin ("dupliquer");
    juce::Array<int> created;
    int k = -1;
    for (auto d : src)
    {
        k = ddim::firstFree (proc.apvts, k);
        // meme reglage, decale de 80 ms dans le passe pour etre visible et attrapable a la souris
        d.pos = d.pos + 80.f <= 4000.f ? d.pos + 80.f : d.pos - 80.f;
        ddim::writePoint (proc.apvts, k, d);
        created.add (k);
    }
    end();
    setSelection (created);
    flash (created);
    message (plural (created.size(), juce::String::fromUTF8 ("point dupliqué").toRawUTF8(), juce::String::fromUTF8 ("points dupliqués").toRawUTF8()) + juce::String::fromUTF8 (" (décalés de 80 ms)"));
    return true;
}

bool PointsController::deleteSelected()
{
    if (selection.isEmpty()) { message (juce::String::fromUTF8 ("aucun point sélectionné"), false); return false; }
    const int n = selection.size();
    begin ("supprimer");
    for (int k : selection) ddim::writePoint (proc.apvts, k, ddim::defaultPoint());   // emplacement remis a neuf, eteint
    end();
    clearSelection();
    message (plural (n, juce::String::fromUTF8 ("point supprimé").toRawUTF8(), juce::String::fromUTF8 ("points supprimés").toRawUTF8()) + juce::String::fromUTF8 (" (annulable)"));
    return true;
}

bool PointsController::resetSelected()
{
    if (selection.isEmpty()) { message (juce::String::fromUTF8 ("aucun point sélectionné"), false); return false; }
    begin ("reset point");
    for (int k : selection)
    {
        const auto cur = ddim::readPoint (proc.apvts, k);
        auto d = ddim::defaultPoint();
        d.on = true; d.pos = cur.pos; d.pitch = cur.pitch;   // le point reste ou il est, le reste revient par defaut
        ddim::writePoint (proc.apvts, k, d);
    }
    end();
    flash (selection);
    message (juce::String::fromUTF8 ("réglages par défaut (position et pitch gardés)"));
    return true;
}

bool PointsController::deleteAll()
{
    const int n = ddim::maxPoints - freeCount();
    if (n == 0) { message ("aucun point", false); return false; }
    begin ("effacer les points");
    for (int k = 0; k < ddim::maxPoints; ++k) ddim::writePoint (proc.apvts, k, ddim::defaultPoint());
    end();
    clearSelection();
    message (plural (n, juce::String::fromUTF8 ("point effacé").toRawUTF8(), juce::String::fromUTF8 ("points effacés").toRawUTF8()) + juce::String::fromUTF8 (" (annulable)"));
    return true;
}

bool PointsController::randomizeSelected()
{
    if (selection.isEmpty()) { message (juce::String::fromUTF8 ("sélectionne un point (ou utilise random points)"), false); return false; }
    auto& r = juce::Random::getSystemRandom();
    auto logRand = [&] (float lo, float hi) { return lo * std::pow (hi / lo, r.nextFloat()); };
    static const float intervals[] = { -12, -7, -5, 0, 3, 4, 5, 7, 7, 12, 12, 19 };
    begin ("random point");
    for (int k : selection)
    {
        auto d = ddim::readPoint (proc.apvts, k);
        // variation autour de la position actuelle, hauteur consonante, niveaux prudents
        d.pos = juce::jlimit (20.f, 4000.f, d.pos * logRand (0.6f, 1.6f));
        d.pitch = quantize (intervals[r.nextInt ((int) std::size (intervals))]);
        d.mix = -2.f - 10.f * r.nextFloat();
        d.pan = (r.nextFloat() * 2.f - 1.f) * 80.f;
        d.size = logRand (40.f, 700.f);
        d.dens = logRand (2.f, 20.f);
        d.rev = r.nextFloat() < 0.75f ? 0.f : 50.f + 50.f * r.nextFloat();
        ddim::writePoint (proc.apvts, k, d);
    }
    end();
    flash (selection);
    message (juce::String::fromUTF8 ("hasard sur ") + plural (selection.size(), "point", "points"));
    return true;
}

bool PointsController::randomizePoints()
{
    // jeu musical : un accord (ou des quintes / octaves), 3 a 6 points etales dans le passe,
    // niveaux decroissants avec la distance, panoramiques alternes
    auto& r = juce::Random::getSystemRandom();
    auto logRand = [&] (float lo, float hi) { return lo * std::pow (hi / lo, r.nextFloat()); };
    static const std::vector<std::vector<int>> chords = { { 0, 4, 7 }, { 0, 3, 7 }, { 0, 7, 12 }, { 0, 5, 7 }, { 0, 4, 7, 11 },
                                                          { 0, 3, 7, 10 }, { 0, 2, 7 }, { 0, 7, 14, 19 }, { 0, 12, 19, 24 } };
    static const int roots[] = { -12, -5, 0, 0, 0, 7 };
    const auto& ch = chords[(size_t) r.nextInt ((int) chords.size())];
    const int root = roots[r.nextInt ((int) std::size (roots))];
    const int n = 3 + r.nextInt (4);
    std::vector<float> pos;
    for (int i = 0; i < n; ++i) pos.push_back (logRand (80.f, 2000.f));
    std::sort (pos.begin(), pos.end());
    const float size = logRand (60.f, 600.f), dens = logRand (3.f, 16.f);
    begin ("random points");
    for (int k = 0; k < ddim::maxPoints; ++k)
    {
        auto d = ddim::defaultPoint();
        if (k < n)
        {
            d.on = true;
            d.pos = pos[(size_t) k];
            int st = root + ch[(size_t) k % ch.size()] + 12 * (k / (int) ch.size());
            while (st > 24) st -= 12;
            d.pitch = quantize ((float) st);
            d.mix = -2.f - 9.f * (float) k / (float) n - 2.f * r.nextFloat();
            d.pan = (k % 2 == 0 ? -1.f : 1.f) * (k == 0 ? 0.f : 20.f + 60.f * r.nextFloat());
            d.size = size * logRand (0.7f, 1.4f);
            d.dens = dens * logRand (0.7f, 1.4f);
            d.rev = r.nextFloat() < 0.15f ? 100.f : 0.f;
        }
        ddim::writePoint (proc.apvts, k, d);
    }
    end();
    proc.pointSetName = "random";
    juce::Array<int> all;
    for (int k = 0; k < n; ++k) all.add (k);
    setSelection ({});
    flash (all);
    message (juce::String::fromUTF8 ("nouveau jeu au hasard : ") + plural (n, "point", "points") + " (annulable)");
    return true;
}

bool PointsController::loadSet (const juce::String& name)
{
    std::vector<PointData> pts;
    if (! proc.pointPresets.get (name, pts)) { message (juce::String::fromUTF8 ("jeu de points illisible : ") + name, false); return false; }
    begin ("jeu de points");
    for (int k = 0; k < ddim::maxPoints; ++k)
    {
        auto d = k < (int) pts.size() ? pts[(size_t) k] : ddim::defaultPoint();
        if (k < (int) pts.size()) d.on = true;
        ddim::writePoint (proc.apvts, k, d);
    }
    end();
    proc.pointSetName = name;
    clearSelection();
    juce::Array<int> all;
    for (int k = 0; k < (int) pts.size(); ++k) all.add (k);
    flash (all);
    message (juce::String::fromUTF8 ("jeu « ") + name + juce::String::fromUTF8 (" » chargé (annulable)"));
    return true;
}

bool PointsController::saveSet (const juce::String& name)
{
    std::vector<PointData> pts;
    for (int k = 0; k < ddim::maxPoints; ++k)
        if (isOn (k)) pts.push_back (ddim::readPoint (proc.apvts, k));
    if (! proc.pointPresets.save (name, pts)) { message (juce::String::fromUTF8 ("nom vide ou déjà pris par un jeu d'usine"), false); return false; }
    proc.pointSetName = juce::File::createLegalFileName (name.trim());
    message (juce::String::fromUTF8 ("jeu « ") + proc.pointSetName + juce::String::fromUTF8 (" » enregistré (") + plural ((int) pts.size(), "point", "points") + ")");
    return true;
}

void PointsController::nudge (float dPos, int steps)
{
    if (selection.isEmpty()) return;
    const float st = pitchStep() > 0.f ? pitchStep() : 0.1f;
    begin ("nudge");
    for (int k : selection)
    {
        auto d = ddim::readPoint (proc.apvts, k);
        d.pos = juce::jlimit (0.f, 4000.f, d.pos + dPos);
        d.pitch = quantize (juce::jlimit (ddim::pitchMin, ddim::pitchMax, d.pitch + st * (float) steps));
        ddim::writePoint (proc.apvts, k, d);
    }
    end();
    changed();
}
