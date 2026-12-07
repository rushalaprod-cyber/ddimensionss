#include "PluginEditor.h"

using namespace venom;

namespace
{
    const char* tabNames[DdimEditor::numPages] = { "play", "grains", "pitch", "space & tone", "points" };
    constexpr int pointsPage = 4;
    const ddim::PtField inspectorFields[] = { ddim::PtField::pos, ddim::PtField::pitch, ddim::PtField::mix, ddim::PtField::pan,
                                              ddim::PtField::size, ddim::PtField::dens, ddim::PtField::rev };
    constexpr float Y = 306.f, H = 482.f;   // panneaux des pages (gabarit ravenn)

    void setParam (juce::AudioProcessorValueTreeState& s, const juce::String& id, float v)
    {
        if (auto* p = s.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
    }
}

//==============================================================================
double DdimEditor::PitchSlider::snapValue (double v, DragMode)
{
    return ddim::quantizePitch ((float) v, (int) proc.apvts.getRawParameterValue ("pitchMode")->load(),
                                proc.apvts.getRawParameterValue ("pitchStep")->load());
}

void DdimEditor::PitchSlider::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int mode = (int) proc.apvts.getRawParameterValue ("pitchMode")->load();
    if (mode == ddim::pitchContinuous) { FineSlider::mouseWheelMove (e, w); return; }
    // un cran de molette = un palier (demi-ton, octave ou pas libre)
    const float step = mode == ddim::pitchSemitone ? 1.f : (mode == ddim::pitchOctave ? 12.f : proc.apvts.getRawParameterValue ("pitchStep")->load());
    const float dir = (std::abs (w.deltaX) > std::abs (w.deltaY) ? -w.deltaX : w.deltaY) * (w.isReversed ? -1.f : 1.f);
    if (std::abs (dir) < 1.0e-4f) return;
    const float cur = (float) snapValue (getValue(), notDragging);
    setValue (snapValue (juce::jlimit (ddim::pitchMin, ddim::pitchMax, cur + (dir > 0 ? step : -step)), notDragging), juce::sendNotificationSync);
}

//==============================================================================
venom::Knob& DdimEditor::knob (const juce::String& id, const juce::String& title, const juce::String& tip, int pg)
{
    auto* k = knobs.add (new Knob (proc.apvts, id, title, tip));
    place (*k, pg);
    return *k;
}

venom::Knob& DdimEditor::pitchKnob (int pg)
{
    auto* k = knobs.add (new Knob (proc.apvts, "pitch", "pitch",
                                   u8 ("transposition des grains. clic droit : paliers (continu, demi-ton, octave, pas libre) et valeur exacte. double-clic = 0. molette = un palier."),
                                   std::make_unique<PitchSlider> (proc)));
    k->slider.getProperties().set ("snapDisplay", true);
    k->subText = [this] { const auto n = ddim::intervalName (proc.effectivePitch()); return n.isNotEmpty() ? n : u8 ("entre deux demi-tons"); };
    k->slider.extendMenu = [this] (juce::PopupMenu& m)
    {
        const int mode = (int) proc.apvts.getRawParameterValue ("pitchMode")->load();
        m.addItem (100, u8 ("paliers : continu (au centième)"), true, mode == 0);
        m.addItem (101, u8 ("paliers : demi-ton"), true, mode == 1);
        m.addItem (102, u8 ("paliers : octave"), true, mode == 2);
        m.addItem (103, u8 ("paliers : pas libre (") + ddim::pitchText (proc.apvts.getRawParameterValue ("pitchStep")->load()) + ")", true, mode == 3);
        m.addSeparator();
        m.addItem (110, u8 ("retour à 0"));
    };
    k->slider.onMenuResult = [this] (int r)
    {
        if (r >= 100 && r <= 103) setParam (proc.apvts, "pitchMode", (float) (r - 100));
        else if (r == 110) setParam (proc.apvts, "pitch", 0.f);
    };
    pitchKnobs.push_back (k);
    place (*k, pg);
    return *k;
}

void DdimEditor::place (juce::Component& c, int pg)
{
    addChildComponent (c);
    pageOf.push_back ({ &c, pg });
}

DdimEditor::DdimEditor (DdimProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      bypass (p.apvts, "bypass", "bypass", u8 ("coupe l'effet avec un fondu de 20 ms (le son original passe)")),
      grainView (p), stereoView (p), meters (p), ruler (p), windowView (p), browser (p)
{
    loadLook();
    lnf.applyColours();
    setLookAndFeel (&lnf);

    // ---- textes d'aide (nom, explication)
    const auto tSize = u8 ("durée de chaque grain. court = texture, granuleux ; long = morceaux reconnaissables.");
    const auto tDens = u8 ("nombre de grains par seconde. peu = rythmique ; beaucoup = nappe continue.");
    const auto tPos = u8 ("à quelle distance dans le passé les grains sont lus (0 = tout de suite, 4 s max).");
    const auto tJit = u8 ("irrégularité des naissances. à 0 les grains sont réguliers (son métallique), plus haut c'est naturel.");
    const auto tSpray = u8 ("éparpille la position de chaque grain autour de position (± ms).");
    const auto tRev = u8 ("part des grains lus à l'envers (0 % = aucun, 100 % = tous).");
    const auto tWidth = u8 ("largeur stéréo du son traité. 0 % = mono, 100 % = inchangé, 200 % = très large.");
    const auto tSpread = u8 ("place chaque grain au hasard dans la stéréo (0 % = tous au centre).");
    const auto tFb = u8 ("renvoie le son traité dans le moteur : répétitions, nappes, shimmer avec le pitch. limité à 95 %, saturé en douceur.");
    const auto tStep = u8 ("taille du palier en mode pas libre (ex. 0,5 = quart de ton).");
    const auto tRnd = u8 ("hauteur au hasard pour chaque grain (± demi-tons) : chorus, nuage de notes.");
    const auto tLc = u8 ("coupe les graves du son traité (et de ses répétitions).");
    const auto tHc = u8 ("coupe les aigus du son traité : plus loin, plus sombre.");
    const auto tFreeze = u8 ("fige ce qui est dans le moteur : les grains continuent de jouer la matière figée, sans fin.");

    // ---- page 0 : play (l'essentiel)
    knob ("size", "size", tSize, 0); knob ("density", "density", tDens, 0);
    knob ("position", "position", tPos, 0); knob ("jitter", "jitter", tJit, 0);
    pitchKnob (0);
    {
        auto* sg = segs.add (new Segmented (p.apvts, "pitchMode", u8 ("comment le pitch se cale : continu (au centième), demi-ton, octave ou pas libre. s'applique au son."),
                                            { "continu", "demi-ton", "octave", "pas libre" }));
        place (*sg, 0);
        stepKnobs.push_back (&knob ("pitchStep", "pas", tStep, 0));
    }
    for (auto v : { -12, 0, 12 })
    {
        auto* b = quickPitch.add (new juce::TextButton (v == 0 ? juce::String ("0") : (v > 0 ? "+" : "") + juce::String (v)));
        b->setTooltip (v == 0 ? u8 ("remet le pitch à 0") : u8 ("une octave ") + (v > 0 ? u8 ("au-dessus") : u8 ("en dessous")));
        b->getProperties().set ("title", "pitch");
        b->onClick = [this, v] { setParam (proc.apvts, "pitch", (float) v); };
        place (*b, 0);
    }
    knob ("width", "width", tWidth, 0); knob ("spread", "spread", tSpread, 0);
    knob ("feedback", "feedback", tFb, 0);
    place (*pills.add (new Pill (p.apvts, "freeze", "freeze", tFreeze)), 0);

    // ---- page 1 : grains
    knob ("density", "density", tDens, 1); knob ("jitter", "jitter", tJit, 1); knob ("size", "size", tSize, 1);
    knob ("position", "position", tPos, 1); knob ("spray", "spray", tSpray, 1); knob ("reverse", "reverse", tRev, 1);
    place (*segs.add (new Segmented (p.apvts, "window", u8 ("forme de chaque grain : hann (doux, polyvalent), gauss (très doux), hamming, blackman (net), rect (dur, haché)."),
                                     { "hann", "gauss", "hamming", "blackman", "rect" })), 1);
    place (windowView, 1);

    // ---- page 2 : pitch
    pitchKnob (2);
    place (*segs.add (new Segmented (p.apvts, "pitchMode", u8 ("comment le pitch se cale : continu (au centième), demi-ton, octave ou pas libre. s'applique au son."),
                                     { "continu", "demi-ton", "octave", "pas libre" })), 2);
    stepKnobs.push_back (&knob ("pitchStep", "pas", tStep, 2));
    for (auto v : { -12, -7, -5, 0, 5, 7, 12 })
    {
        auto* b = quickPitch.add (new juce::TextButton (v == 0 ? juce::String ("0") : (v > 0 ? "+" : "") + juce::String (v)));
        b->setTooltip (v == 0 ? u8 ("remet le pitch à 0") : ddim::pitchText ((float) v) + " : " + ddim::intervalName ((float) v));
        b->getProperties().set ("title", "pitch");
        b->onClick = [this, v] { setParam (proc.apvts, "pitch", (float) v); };
        place (*b, 2);
    }
    place (ruler, 2);
    knob ("pitchRandom", "random", tRnd, 2);

    // ---- page 3 : space & tone
    knob ("width", "width", tWidth, 3); knob ("spread", "spread", tSpread, 3);
    knob ("feedback", "feedback", tFb, 3);
    place (*pills.add (new Pill (p.apvts, "freeze", "freeze", tFreeze)), 3);
    knob ("lowCut", "low cut", tLc, 3); knob ("highCut", "high cut", tHc, 3);

    // ---- page 4 : points (inspecteur du point selectionne)
    {
        const char* titles[] = { "position", "pitch", "mix", "pan", "size", "density", "reverse" };
        const juce::String tips[] = {
            u8 ("où le point lit dans le passé (0 = maintenant, 4 s max). se règle aussi en glissant le point vers la gauche / droite."),
            u8 ("transposition du point, calée sur les paliers du pitch global. se règle aussi en glissant le point vers le haut / bas."),
            u8 ("volume du point (-inf à +6 dB). molette sur le point dans la vue = ±0,5 dB."),
            u8 ("place du point dans la stéréo (spread ajoute de l'aléatoire autour)."),
            u8 ("durée des grains de ce point."),
            u8 ("nombre de grains par seconde pour ce point."),
            u8 ("part des grains de ce point lus à l'envers.") };
        for (int i = 0; i < 7; ++i)
        {
            const auto id = ddim::pointParamId (0, inspectorFields[i]);
            Knob* k = nullptr;
            if (inspectorFields[i] == ddim::PtField::pitch)
            {
                k = knobs.add (new Knob (p.apvts, id, titles[i], tips[i], std::make_unique<PitchSlider> (proc)));
                k->slider.getProperties().set ("snapDisplay", true);
                k->subText = [this] { const int pk = pointsCtrl.getPrimary(); const auto n = pk >= 0 ? ddim::intervalName (proc.effectivePointPitch (pk)) : juce::String();
                                      return n.isNotEmpty() ? n : u8 ("entre deux demi-tons"); };
                place (*k, pointsPage);
            }
            else k = &knob (id, titles[i], tips[i], pointsPage);
            if (inspectorFields[i] == ddim::PtField::pan) k->slider.getProperties().set ("zeroAt", 0.5);
            ptKnobs.push_back (k);
        }
        ptMute = pills.add (new Pill (p.apvts, ddim::pointParamId (0, ddim::PtField::mute), "mute", u8 ("coupe ce point (ses grains s'éteignent en douceur).")));
        ptSolo = pills.add (new Pill (p.apvts, ddim::pointParamId (0, ddim::PtField::solo), "solo", u8 ("n'écoute que les points en solo (le nuage se tait).")));
        place (*ptMute, pointsPage);
        place (*ptSolo, pointsPage);

        struct Act { const char* text; const char* tip; std::function<void()> fn; };
        const std::vector<Act> acts = {
            { "copier", "copie tous les réglages du point sélectionné (ctrl/cmd + c). marche aussi vers une autre instance ou un autre projet.", [this] { pointsCtrl.copyPoint(); } },
            { "coller", "applique les réglages copiés au(x) point(s) sélectionné(s) (ctrl/cmd + maj + v). les autres points ne bougent pas.", [this] { pointsCtrl.pastePoint(); } },
            { "dupliquer", "crée une copie du point (ctrl/cmd + d), décalée de 80 ms pour rester visible.", [this] { pointsCtrl.duplicate(); } },
            { "reset", "remet les réglages du point par défaut (position et pitch gardés).", [this] { pointsCtrl.resetSelected(); } },
            { "supprimer", "supprime le point (suppr). annulable.", [this] { pointsCtrl.deleteSelected(); } },
            { "random", "hasard musical sur le point sélectionné : hauteur consonante, niveau prudent.", [this] { pointsCtrl.randomizeSelected(); } } };
        for (auto& a : acts)
        {
            auto* b = ptActions.add (new juce::TextButton (a.text));
            b->setTooltip (juce::String::fromUTF8 (a.tip));
            b->getProperties().set ("title", "point");
            b->onClick = a.fn;
            place (*b, pointsPage);
        }
        const std::vector<Act> glob = {
            { "copier la sélection", "copie tous les points sélectionnés (positions, pitches et réglages).", [this] { pointsCtrl.copySelection(); } },
            { "coller la sélection", "recrée les points copiés à leurs positions et pitches (ctrl/cmd + v). s'il manque des places, rien n'est collé.", [this] { pointsCtrl.pasteSelection(); } },
            { "tout sélectionner", "sélectionne tous les points (ctrl/cmd + a).", [this] { pointsCtrl.selectAll(); } },
            { "random points", "nouveau jeu de points au hasard, musical (accord, quintes, octaves). remplace les points, annulable.", [this] { pointsCtrl.randomizePoints(); } },
            { "effacer tout", "supprime tous les points. annulable.", [this] { pointsCtrl.deleteAll(); } } };
        for (auto& a : glob)
        {
            auto* b = ptGlobal.add (new juce::TextButton (juce::String::fromUTF8 (a.text)));
            b->setTooltip (juce::String::fromUTF8 (a.tip));
            b->getProperties().set ("title", "points");
            b->onClick = a.fn;
            place (*b, pointsPage);
        }
        knob ("cloud", "cloud", u8 ("niveau du nuage (les grains réglés par les potards globaux). 0 % = seuls les points jouent."), pointsPage);
    }

    // ---- sortie (toujours visible)
    mixK = &knob ("mix", "mix", u8 ("dosage entre le son original et le son traité (0 % = original seul)."), -1);
    inK = &knob ("input", "input", u8 ("gain avant le moteur granulaire."), -1);
    outK = &knob ("output", "output", u8 ("gain de sortie."), -1);
    for (auto* c : std::initializer_list<juce::Component*> { &grainView, &stereoView, &meters, &help })
        addAndMakeVisible (c);
    stereoView.setTooltip (u8 ("le son traité vu en stéréo (mesuré en direct) : vertical = centre, horizontal = côtés. corrélation 1 = mono, 0 = très large, négatif = risque d'annulation en mono."));
    meters.setTooltip (u8 ("niveaux crête : entrée, sortie gauche / droite (rouge au-dessus de 0 dB)."));
    grainView.getProperties().set ("title", "grains");
    stereoView.getProperties().set ("title", u8 ("stéréo"));
    meters.getProperties().set ("title", "levels");
    grainView.setTooltip (u8 ("chaque point est un grain réellement joué : à droite = maintenant, à gauche = 4 s dans le passé ; hauteur = transposition ; taille = durée ; trait = lu à l'envers."));

    // ---- panneaux (titre, page, aide, parametres remis a zero par ↺)
    panels = {
        { "grains", 0, {}, u8 ("size = durée · density = grains / s · position = où l'on lit dans le passé · jitter = irrégularité"), { "size", "density", "position", "jitter" } },
        { "pitch", 0, {}, u8 ("la valeur s'aligne sur les paliers choisis, au son comme à l'affichage"), { "pitch", "pitchMode", "pitchStep" } },
        { "space", 0, {}, u8 ("width = largeur · spread = grains dispersés · feedback = répétitions"), { "width", "spread", "feedback", "freeze" } },
        { "timing", 1, {}, u8 ("quand et combien de grains naissent"), { "density", "jitter", "size" } },
        { "source", 1, {}, u8 ("où les grains sont pris dans les 4 dernières secondes, et dans quel sens"), { "position", "spray", "reverse" } },
        { "window", 1, {}, u8 ("enveloppe de chaque grain (forme réelle utilisée par le moteur)"), { "window" } },
        { "pitch", 2, {}, u8 ("clic droit sur le potard : paliers et valeur exacte · molette = un palier · double-clic = 0"), { "pitch", "pitchMode", "pitchStep" } },
        { "random", 2, {}, u8 ("chaque grain reçoit sa propre hauteur au hasard autour du pitch"), { "pitchRandom" } },
        { "stereo", 3, {}, u8 ("largeur mesurée en direct dans la vue stéréo en haut"), { "width", "spread" } },
        { "feedback", 3, {}, u8 ("freeze fige la matière ; le feedback la fait vivre"), { "feedback", "freeze" } },
        { "filter", 3, {}, u8 ("filtres du son traité, dans la boucle de feedback"), { "lowCut", "highCut" } },
        { "point", pointsPage, {}, u8 ("double-clic dans la vue = ajouter · glisser = déplacer (alt = fin) · maj + clic = sélection multiple · clic droit = menu"), {} },
        { "points", pointsPage, {}, u8 ("cloud dose le nuage ; les points s'y ajoutent"), { "cloud" } },
    };
    for (size_t i = 0; i < panels.size(); ++i)
    {
        auto* b = sectionResets.add (new juce::TextButton (juce::String::fromUTF8 ("\xe2\x86\xba")));
        b->setTooltip (u8 ("remet cette partie à zéro (annulable)."));
        b->getProperties().set ("title", "reset " + panels[i].title);
        b->onClick = [this, i] { resetSection (panels[i]); };
        place (*b, panels[i].page);
    }

    // ---- en-tete
    undoBtn.getProperties().set ("icon", "undo"); undoBtn.setTooltip ("annuler (undo)");
    redoBtn.getProperties().set ("icon", "redo"); redoBtn.setTooltip (u8 ("rétablir (redo)"));
    undoBtn.onClick = [this] { proc.undo.undo(); pointsCtrl.prune(); };
    redoBtn.onClick = [this] { proc.undo.redo(); pointsCtrl.prune(); };
    resetBtn.setTooltip (u8 ("remet tous les réglages par défaut (preset init). annulable."));
    resetBtn.onClick = [this] { proc.resetAllParameters(); };
    prevBtn.setTooltip (u8 ("preset précédent")); nextBtn.setTooltip ("preset suivant");
    prevBtn.onClick = [this] { proc.undo.beginNewTransaction ("preset"); proc.presets.previous(); };
    nextBtn.onClick = [this] { proc.undo.beginNewTransaction ("preset"); proc.presets.next(); };
    presetNameBtn.setTooltip (u8 ("ouvre la page des presets (catégories, recherche, favoris). * = modifié depuis le chargement."));
    presetNameBtn.onClick = [this] { browser.refresh(); browser.setVisible (! browser.isVisible()); browser.toFront (false); };
    saveBtn.setTooltip (u8 ("enregistre le réglage actuel comme preset."));
    saveBtn.onClick = [this] { savePreset(); };
    folderBtn.setTooltip ("ouvre le dossier des presets (documents/ddimensionss/presets)");
    folderBtn.onClick = [this] { proc.presets.openFolder(); };
    importBtn.setTooltip (u8 ("importe des fichiers .ddim"));
    importBtn.onClick = [this] { importPresets(); };
    randomBtn.setTooltip (u8 ("tire un réglage au hasard, dans des limites musicales (mix, gains et bypass gardés). annulable."));
    randomBtn.onClick = [this] { randomize(); };
    for (int i = 0; i < 4; ++i)
    {
        auto* b = slotBtns.add (new juce::TextButton (juce::String::charToString ((juce::juce_wchar) ('A' + i))));
        b->getProperties().set ("cyan", true);
        b->setTooltip (u8 ("slots de comparaison a / b / c / d : chaque slot garde ses propres réglages."));
        b->onClick = [this, i] { proc.selectSlot (i); };
        addAndMakeVisible (b);
    }
    copyBtn.setButtonText (juce::String::fromUTF8 ("\xe2\x86\x92"));
    copyBtn.setTooltip (u8 ("copie les réglages actuels dans un autre slot"));
    copyBtn.onClick = [this]
    {
        const int cur = proc.getSlot();
        juce::PopupMenu m;
        m.addSectionHeader ("copy " + juce::String::charToString ((juce::juce_wchar) ('A' + cur)) + " to");
        for (int i = 0; i < 4; ++i)
            if (i != cur) m.addItem (i + 1, juce::String::charToString ((juce::juce_wchar) ('A' + i)) + (proc.slotHasState (i) ? u8 ("  (remplace)") : juce::String()));
        m.addSeparator();
        m.addItem (10, "all other slots");
        juce::Component::SafePointer<DdimEditor> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&copyBtn), [safe, cur] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 10) { for (int i = 0; i < 4; ++i) if (i != cur) safe->proc.copySlotTo (i); }
            else safe->proc.copySlotTo (r - 1);
        });
    };
    lookBtn.setTooltip (u8 ("couleur de l'interface : les 12 looks venom de la suite (comme ravenn)."));
    lookBtn.onClick = [this] { showLookMenu(); };
    for (auto* c : std::initializer_list<juce::Component*> { &undoBtn, &redoBtn, &resetBtn, &prevBtn, &presetNameBtn, &nextBtn, &saveBtn,
                                                             &folderBtn, &importBtn, &randomBtn, &bypass, &copyBtn, &lookBtn })
        addAndMakeVisible (c);

    for (int i = 0; i < numPages; ++i)
    {
        auto* t = tabs.add (new juce::TextButton (tabNames[i]));
        t->getProperties().set ("tab", true);
        t->onClick = [this, i] { setPage (i); };
        addAndMakeVisible (t);
    }

    // ---- points : vue editable, jeux de points dans l'en-tete de la vue des grains
    grainView.setController (&pointsCtrl);
    grainView.onPointClicked = [this] { if (page != pointsPage) setPage (pointsPage); };
    grainView.onPointMenu = [this] (int k, juce::Point<int> at) { showPointMenu (k, at); };
    pointsCtrl.onChange = [this] { updateInspector(); };
    setPrev.setTooltip (u8 ("jeu de points précédent (remplace les points, annulable)"));
    setNext.setTooltip (u8 ("jeu de points suivant (remplace les points, annulable)"));
    setName.setTooltip (u8 ("jeux de points : usine et les tiens. charger remplace les points actuels (annulable)."));
    setSave.setTooltip (u8 ("enregistre les points actuels comme jeu (documents/ddimensionss/points)."));
    setPrev.onClick = [this] { pointsCtrl.loadSet (proc.pointPresets.neighbour (proc.pointSetName, -1)); };
    setNext.onClick = [this] { pointsCtrl.loadSet (proc.pointPresets.neighbour (proc.pointSetName, 1)); };
    setName.onClick = [this] { showPointSetMenu(); };
    setSave.onClick = [this] { savePointSet(); };
    for (auto* b : { &setPrev, &setName, &setNext, &setSave })
    {
        b->getProperties().set ("title", "jeux de points");
        addAndMakeVisible (b);
    }

    addChildComponent (browser);
    browser.onClose = [this] { browser.setVisible (false); };
    browser.onSave = [this] { savePreset(); };
    browser.onImport = [this] { importPresets(); };
    addMouseListener (this, true);

    // ---- ecosysteme : couleurs (par-dessus le look), police, controles
    skin.addColour ("accent", "Accent", accent);
    skin.addColour ("background", "Fond", bg);
    skin.addColour ("text", "Texte", text);
    skin.addFont ("main", "Police");
    const auto hdr = juce::String::fromUTF8 ("En-tête");
    skin.registerControl (undoBtn, "header.undo", "Undo", hdr);
    skin.registerControl (redoBtn, "header.redo", "Redo", hdr);
    skin.registerControl (resetBtn, "header.reset", {}, hdr);
    skin.registerControl (presetNameBtn, "header.preset", "Preset", hdr);
    skin.registerControl (saveBtn, "header.save", {}, hdr);
    skin.registerControl (randomBtn, "header.random", {}, hdr);
    skin.registerControl (bypass, "header.bypass", "Bypass", hdr);
    skin.registerControl (lookBtn, "footer.look", "Look", "Pied");
    skin.registerControl (grainView, "view.grains", "Espace des grains", "Affichage", eco::canMove | eco::canHide);
    skin.registerControl (stereoView, "view.stereo", u8 ("Vue stéréo"), "Affichage", eco::canMove | eco::canHide);
    skin.registerControl (meters, "view.meters", u8 ("Crêtes"), "Affichage", eco::canMove | eco::canHide);
    skin.registerControl (setName, "view.pointsets", "Jeux de points", "Affichage");
    for (auto* k : knobs)
    {
        int pg = -1;
        for (auto& [c, pp] : pageOf) if (c == k) pg = pp;
        const auto id = pg < 0 ? "io." + k->paramId : "p" + juce::String (pg) + "." + k->paramId;
        skin.registerControl (*k, id, k->title, pg < 0 ? juce::String ("Sortie") : juce::String (tabNames[pg]), eco::canMove | eco::canHide);
    }
    skin.onChange = [this] { applyColours(); };
    skin.attach (*this);

    setResizable (true, true);
    setResizeLimits (930, 660, 1860, 1320);
    getConstrainer()->setFixedAspectRatio ((double) baseW / (double) baseH);
    const auto ws = skin.windowSize ((int) baseW, (int) baseH);
    setSize (ws.getWidth(), ws.getHeight());
    applyColours();
    setPage (proc.uiPage.load());
    startTimerHz (15);
}

DdimEditor::~DdimEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void DdimEditor::applyColours()
{
    setLook (currentLook());
    overrideColours (skin.hasColour ("accent") ? skin.colour ("accent") : juce::Colour(),
                     skin.hasColour ("background") ? skin.colour ("background") : juce::Colour(),
                     skin.hasColour ("text") ? skin.colour ("text") : juce::Colour());
    lnf.applyColours();
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
    {
        if (auto* s = dynamic_cast<juce::Slider*> (&c)) s->setColour (juce::Slider::rotarySliderFillColourId, accent);
        if (auto* b = dynamic_cast<juce::TextButton*> (&c)) b->setColour (juce::TextButton::buttonOnColourId, b->getProperties().contains ("cyan") ? cyan : accent);
        for (auto* ch : c.getChildren()) walk (*ch);
    };
    walk (*this);
    background = {};
    repaint();
}

void DdimEditor::showLookMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("look");
    for (int i = 0; i < numLooks; ++i) m.addItem (i + 1, lookName (i), true, i == currentLook());
    juce::Component::SafePointer<DdimEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&lookBtn), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        setLook (r - 1);
        saveLook();
        safe->applyColours();
    });
}

void DdimEditor::setPage (int pg)
{
    page = juce::jlimit (0, numPages - 1, pg);
    proc.uiPage = page;
    for (auto& [c, pp] : pageOf) c->setVisible (pp < 0 || pp == page);
    for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == page, juce::dontSendNotification);
    updatePitchSteps();
    updateInspector();
    resized();
    repaint();
}

void DdimEditor::updateInspector()
{
    // l'inspecteur suit le point principal de la selection ; rien d'affiche sans selection
    const int k = pointsCtrl.getPrimary();
    if (k >= 0 && k != boundPoint)
    {
        for (size_t i = 0; i < ptKnobs.size(); ++i) ptKnobs[i]->rebind (proc.apvts, ddim::pointParamId (k, inspectorFields[i]));
        ptMute->rebind (proc.apvts, ddim::pointParamId (k, ddim::PtField::mute));
        ptSolo->rebind (proc.apvts, ddim::pointParamId (k, ddim::PtField::solo));
        boundPoint = k;
    }
    const bool show = page == pointsPage && k >= 0;
    for (auto* c : ptKnobs) c->setVisible (show);
    for (auto* c : { (juce::Component*) ptMute, (juce::Component*) ptSolo }) c->setVisible (show);
    for (auto* b : ptActions) b->setVisible (show);
    if (page == pointsPage) repaint();
}

void DdimEditor::updatePitchSteps()
{
    // graduations des paliers sur les potards du pitch + potard "pas" visible seulement en pas libre
    const int mode = (int) proc.apvts.getRawParameterValue ("pitchMode")->load();
    const float step = proc.apvts.getRawParameterValue ("pitchStep")->load();
    juce::Array<juce::var> steps;
    if (mode != ddim::pitchContinuous)
    {
        const float st = mode == ddim::pitchSemitone ? 1.f : (mode == ddim::pitchOctave ? 12.f : juce::jlimit (0.1f, 24.f, step));
        if (48.f / st <= 49.f)
            for (float v = -std::floor (24.f / st) * st; v <= 24.001f; v += st)
                steps.add ((double) ((v - ddim::pitchMin) / (ddim::pitchMax - ddim::pitchMin)));
    }
    for (auto* k : pitchKnobs) { k->slider.getProperties().set ("steps", steps); k->repaint(); }
    for (auto* k : stepKnobs)
    {
        int pg = -1;
        for (auto& [c, pp] : pageOf) if (c == k) pg = pp;
        k->setVisible (pg == page && mode == ddim::pitchCustom);
    }
    lastMode = mode; lastStep = step;
}

void DdimEditor::resetSection (const Panel& pn)
{
    if (pn.title == "point") { pointsCtrl.resetSelected(); return; }
    proc.undo.beginNewTransaction ("reset " + pn.title);
    for (auto& id : pn.ids)
        if (auto* prm = proc.apvts.getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->getDefaultValue());
            prm->endChangeGesture();
        }
}

void DdimEditor::randomize()
{
    // hasard "musical" : grandeurs tirees en echelle log, recouvrement des grains entre 0,5 et 8,
    // pitch pris parmi des intervalles consonants, feedback limite. Mix, gains et bypass ne bougent pas.
    auto& r = juce::Random::getSystemRandom();
    auto logRand = [&] (float lo, float hi) { return lo * std::pow (hi / lo, r.nextFloat()); };
    proc.undo.beginNewTransaction ("random");
    const float size = logRand (15.f, 900.f);
    const float overlap = logRand (0.5f, 8.f);
    const float density = juce::jlimit (0.5f, 400.f, overlap * 1000.f / size);
    setParam (proc.apvts, "size", size);
    setParam (proc.apvts, "density", density);
    setParam (proc.apvts, "position", logRand (10.f, 2500.f));
    setParam (proc.apvts, "spray", r.nextFloat() < 0.25f ? 0.f : logRand (5.f, 600.f));
    setParam (proc.apvts, "jitter", 30.f + 70.f * r.nextFloat());
    setParam (proc.apvts, "window", (float) r.nextInt (4));   // jamais rect au hasard (trop dur)
    setParam (proc.apvts, "reverse", r.nextFloat() < 0.6f ? 0.f : 100.f * r.nextFloat());
    static const int intervals[] = { -12, -7, -5, 0, 0, 0, 0, 5, 7, 12, 12 };
    setParam (proc.apvts, "pitchMode", 1.f);
    setParam (proc.apvts, "pitch", (float) intervals[r.nextInt ((int) std::size (intervals))]);
    setParam (proc.apvts, "pitchRandom", r.nextFloat() < 0.6f ? 0.f : logRand (0.05f, 5.f));
    setParam (proc.apvts, "spread", 100.f * r.nextFloat());
    setParam (proc.apvts, "width", 60.f + 120.f * r.nextFloat());
    setParam (proc.apvts, "feedback", r.nextFloat() < 0.4f ? 0.f : 60.f * r.nextFloat());
    setParam (proc.apvts, "lowCut", r.nextFloat() < 0.5f ? 20.f : logRand (40.f, 600.f));
    setParam (proc.apvts, "highCut", r.nextFloat() < 0.5f ? 20000.f : logRand (2500.f, 16000.f));
}

void DdimEditor::savePreset()
{
    auto* w = new juce::AlertWindow ("sauvegarder le preset", "nom du preset :", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presets.isFactory (proc.presets.getCurrent()) ? juce::String() : proc.presets.getCurrent());
    w->addButton ("ok", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<DdimEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (r != 1 || safe == nullptr) return;
        const auto name = w->getTextEditorContents ("name");
        if (safe->proc.presets.save (name)) safe->browser.refresh();
        else juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("preset non enregistré")
                                               .withMessage (u8 ("nom vide ou déjà pris par un preset d'usine.")).withButton ("ok")
                                               .withAssociatedComponent (safe.getComponent()), nullptr);
    }), true);
}

void DdimEditor::showPointMenu (int k, juce::Point<int> at)
{
    juce::PopupMenu m;
    const int nSel = pointsCtrl.getSelection().size();
    const auto cmd = juce::String ((juce::SystemStats::getOperatingSystemType() & juce::SystemStats::MacOSX) != 0 ? "cmd" : "ctrl");
    if (k >= 0)
    {
        const auto d = ddim::readPoint (proc.apvts, k);
        m.addSectionHeader ("point " + juce::String (k + 1));
        m.addItem (1, "copy point  (" + cmd + " + c)");
        m.addItem (2, "paste point  (" + cmd + u8 (" + maj + v)"));
        m.addItem (3, "duplicate point  (" + cmd + " + d)");
        m.addItem (4, "reset point");
        m.addItem (5, "delete point  (suppr)");
        m.addSeparator();
        m.addItem (6, "mute", true, d.mute);
        m.addItem (7, "solo", true, d.solo);
        m.addItem (8, "random");
        m.addSeparator();
        m.addItem (9, "copy selection  (" + juce::String (nSel) + ")", nSel > 0);
    }
    else
    {
        m.addSectionHeader ("points");
        m.addItem (20, u8 ("ajouter un point ici"));
        m.addItem (21, "select all  (" + cmd + " + a)");
        m.addItem (22, "random points");
        m.addItem (23, "effacer tout");
    }
    m.addItem (10, "paste selection  (" + cmd + " + v)");
    const auto local = at.toFloat();
    juce::Component::SafePointer<DdimEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ grainView.localPointToGlobal (at), grainView.localPointToGlobal (at) }),
                     [safe, k, local] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& c = safe->pointsCtrl;
        switch (r)
        {
            case 1: c.copyPoint(); break;
            case 2: c.pastePoint(); break;
            case 3: c.duplicate(); break;
            case 4: c.resetSelected(); break;
            case 5: c.deleteSelected(); break;
            case 6: case 7:
            {
                const auto f = r == 6 ? ddim::PtField::mute : ddim::PtField::solo;
                safe->proc.beginPointEdit (r == 6 ? "mute" : "solo");
                const bool v = ddim::readPoint (safe->proc.apvts, k).get (f) < 0.5f;
                for (int s : c.getSelection()) ddim::writeField (safe->proc.apvts, s, f, v ? 1.f : 0.f);
                safe->proc.endPointEdit();
                break;
            }
            case 8: c.randomizeSelected(); break;
            case 9: c.copySelection(); break;
            case 10: c.pasteSelection(); break;
            case 20: if (c.addPoint (safe->grainView.posFromX (local.x), safe->grainView.pitchFromY (local.y)) >= 0) safe->setPage (pointsPage); break;
            case 21: c.selectAll(); break;
            case 22: c.randomizePoints(); break;
            case 23: c.deleteAll(); break;
            default: break;
        }
    });
}

void DdimEditor::showPointSetMenu()
{
    juce::PopupMenu m;
    auto& pp = proc.pointPresets;
    const auto factory = pp.getFactoryNames(), user = pp.getUserNames();
    m.addSectionHeader (u8 ("jeux d'usine"));
    for (int i = 0; i < factory.size(); ++i) m.addItem (1 + i, factory[i], true, factory[i] == proc.pointSetName);
    if (! user.isEmpty())
    {
        m.addSectionHeader ("mes jeux");
        for (int i = 0; i < user.size(); ++i) m.addItem (1000 + i, user[i], true, user[i] == proc.pointSetName);
    }
    m.addSeparator();
    m.addItem (5000, u8 ("enregistrer les points…"));
    if (user.contains (proc.pointSetName)) m.addItem (5001, u8 ("supprimer « ") + proc.pointSetName + u8 (" »"));
    m.addItem (5002, u8 ("ouvrir le dossier des jeux"));
    juce::Component::SafePointer<DdimEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&setName), [safe, factory, user] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r >= 1 && r <= factory.size()) safe->pointsCtrl.loadSet (factory[r - 1]);
        else if (r >= 1000 && r < 1000 + user.size()) safe->pointsCtrl.loadSet (user[r - 1000]);
        else if (r == 5000) safe->savePointSet();
        else if (r == 5001)
        {
            const auto n = safe->proc.pointSetName;
            if (safe->proc.pointPresets.remove (n)) { safe->pointsCtrl.message (u8 ("jeu « ") + n + u8 (" » supprimé")); safe->proc.pointSetName = "vide"; }
        }
        else if (r == 5002)
        {
            auto dir = ddim::PointPresets::getDirectory();
            dir.createDirectory();
            dir.startAsProcess();
        }
    });
}

void DdimEditor::savePointSet()
{
    auto* w = new juce::AlertWindow ("enregistrer les points", "nom du jeu de points :", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.pointPresets.isFactory (proc.pointSetName) ? juce::String() : proc.pointSetName);
    w->addButton ("ok", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<DdimEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (r != 1 || safe == nullptr) return;
        safe->pointsCtrl.saveSet (w->getTextEditorContents ("name"));
    }), true);
}

void DdimEditor::importPresets()
{
    chooser = std::make_unique<juce::FileChooser> ("importer des presets", juce::File::getSpecialLocation (juce::File::userHomeDirectory), "*.ddim");
    juce::Component::SafePointer<DdimEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                          [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        if (safe->proc.presets.importFiles (fc.getResults()) > 0) safe->browser.refresh();
    });
}

//==============================================================================
void DdimEditor::mouseMove (const juce::MouseEvent& e)
{
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
    {
        if (auto* k = dynamic_cast<Knob*> (c))
        {
            auto v = k->slider.getTextFromValue (k->slider.getValue());
            if (k->subText) v += "  " + k->subText();
            help.show (k->title, v, k->slider.getTooltip());
            return;
        }
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (c))
        {
            const auto tip = tc->getTooltip();
            if (tip.isEmpty()) continue;
            juce::String title = c->getProperties()["title"].toString();
            if (title.isEmpty())
                if (auto* b = dynamic_cast<juce::Button*> (c)) title = b->getButtonText();
            help.show (title, {}, tip);
            return;
        }
    }
}

void DdimEditor::timerCallback()
{
    // nom du preset (+ * si modifie)
    const bool mod = proc.presets.isModified();
    if (proc.presets.getCurrent() != shownPreset || mod != shownModified)
    {
        shownPreset = proc.presets.getCurrent();
        shownModified = mod;
        presetNameBtn.setButtonText (shownPreset + (mod ? " *" : "") + juce::String::fromUTF8 ("  \xe2\x96\xbe"));
        browser.syncSelection();
    }
    const int slot = proc.getSlot();
    for (int i = 0; i < slotBtns.size(); ++i)
    {
        slotBtns[i]->setToggleState (i == slot, juce::dontSendNotification);
        slotBtns[i]->setAlpha (proc.slotHasState (i) ? 1.f : 0.5f);
    }
    // points : selection a jour (undo, automation, preset), nom du jeu, messages dans l'aide
    pointsCtrl.prune();
    setName.setButtonText (proc.pointSetName + juce::String::fromUTF8 ("  \xe2\x96\xbe"));
    if (pointsCtrl.messageTime != shownMsgTime)
    {
        shownMsgTime = pointsCtrl.messageTime;
        help.show ("points", {}, pointsCtrl.lastMessage);
    }
    if (page == pointsPage) repaint (panels[panels.size() - 2].area.withHeight (juce::roundToInt (40.f * (float) getWidth() / baseW)));
    undoBtn.setEnabled (proc.undo.canUndo());
    redoBtn.setEnabled (proc.undo.canRedo());

    // paliers du pitch : graduations, et eclair quand la valeur jouee change de palier
    const int mode = (int) proc.apvts.getRawParameterValue ("pitchMode")->load();
    const float step = proc.apvts.getRawParameterValue ("pitchStep")->load();
    if (mode != lastMode || step != lastStep) updatePitchSteps();
    const float ep = proc.effectivePitch();
    if (ep != lastPitch)
    {
        if (lastPitch < 999.f && mode != ddim::pitchContinuous) flash = 1.f;
        lastPitch = ep;
        for (auto* k : pitchKnobs) k->repaint();
    }
    if (flash > 0.f)
    {
        flash = juce::jmax (0.f, flash - 0.2f);
        for (auto* k : pitchKnobs) { k->slider.getProperties().set ("flash", flash); k->slider.repaint(); }
    }
    // valeur dans l'aide pendant un reglage
    for (auto* k : knobs)
        if (k->slider.isMouseButtonDown())
        {
            auto v = k->slider.getTextFromValue (k->slider.getValue());
            if (k->subText) v += "  " + k->subText();
            help.show (k->title, v, k->slider.getTooltip());
        }
    repaint (header);
    const bool byp = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    if (byp != (bool) getProperties()["byp"]) { getProperties().set ("byp", byp); repaint(); }
}

//==============================================================================
void DdimEditor::buildBackground (float pxScale)
{
    using namespace juce;
    const int w = jmax (1, getWidth()), h = jmax (1, getHeight());
    background = Image (Image::ARGB, jmax (1, roundToInt ((float) w * pxScale)), jmax (1, roundToInt ((float) h * pxScale)), true);
    bgScale = pxScale;
    bgPage = page;
    Graphics g (background);
    g.addTransform (AffineTransform::scale (pxScale));
    const float s = (float) w / baseW;
    drawBackground (g, Rectangle<float> (0, 0, (float) w, (float) h), { (float) w * 0.4f, (float) h * 0.45f }, s);
    auto frame = [&] (Component& c, const String& title)
    {
        auto a = c.getBounds().toFloat();
        drawPanel (g, a, s);
        drawPanelTitle (g, a, title, s);
    };
    frame (grainView, "grains");
    frame (stereoView, u8 ("stéréo"));
    frame (meters, "levels");
    for (auto& pn : panels)
    {
        if (pn.page != page || pn.area.isEmpty()) continue;
        drawPanel (g, pn.area.toFloat(), s);
        drawPanelTitle (g, pn.area.toFloat(), pn.title, s);
        auto hr = pn.area.toFloat().reduced (16.f * s, 10.f * s).removeFromBottom (30.f * s);
        g.setColour (dim);
        g.setFont (font (10.f * s));
        g.drawFittedText (lower (pn.help), hr.toNearestInt(), Justification::bottomLeft, 3, 0.85f);
    }
    auto out = Rectangle<float> (1000.f * s, 528.f * s, 228.f * s, 260.f * s);
    drawPanel (g, out, s);
    drawPanelTitle (g, out, "output", s);
}

void DdimEditor::paint (juce::Graphics& g)
{
    using namespace juce;
    const float s = (float) getWidth() / baseW;
    const float pxs = jlimit (1.f, 4.f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (background.isNull() || bgPage != page || bgScale != pxs
        || background.getWidth() != roundToInt ((float) getWidth() * pxs) || background.getHeight() != roundToInt ((float) getHeight() * pxs))
        buildBackground (pxs);
    g.drawImage (background, getLocalBounds().toFloat());

    if (g.getClipBounds().intersects (header.expanded (2)))
    {
        auto hb = header.toFloat();
        g.setColour (Colours::black);
        g.fillRect (hb);
        g.setColour (edge);
        g.fillRect (Rectangle<float> (0, hb.getBottom() - 1.f, (float) getWidth(), 1.f));
        g.fillRect (Rectangle<float> (0, (float) tabArea.getY() - 6.f * s, (float) getWidth(), 1.f));

        // nom du plugin + logo (r) en exposant + version (ravenn 2.5b)
        auto full = logoArea.toFloat();
        g.setColour (text);
        const auto tf = font (24.f * s, false, 0.1f);
        g.setFont (tf);
        g.drawFittedText ("ddimensionss", full.toNearestInt(), Justification::centredLeft, 1, 0.8f);
        const float nameW = GlyphArrangement::getStringWidth (tf, "ddimensionss");
        const auto rm = rMark();
        const float ms = tf.getHeight() * 0.36f;
        g.setColour (Colours::white);
        g.fillPath (rm, rm.getTransformToScaleToFit (Rectangle<float> (full.getX() + nameW + 2.f * s, full.getCentreY() - tf.getHeight() * 0.42f, ms, ms), true));
        g.setColour (dim);
        g.setFont (font (10.5f * s));
        g.drawText (String ("v") + JucePlugin_VersionString, full.withTrimmedLeft (nameW + ms + 8.f * s).translated (0, 4.f * s), Justification::centredLeft);

        // cpu + latence (a gauche de bypass, comme ravenn)
        auto ir = Rectangle<float> (908.f * s, 18.f * s, 62.f * s, 34.f * s);
        const float cpu = proc.cpuLoad.load() * 100.f;
        g.setFont (font (10.5f * s));
        g.setColour (cpu > 60.f ? Colour (0xffd8333c) : dim);
        g.drawText ("cpu " + String (roundToInt (cpu)) + " %", ir.removeFromTop (ir.getHeight() * 0.5f), Justification::centredRight);
        g.setColour (dim);
        g.drawText ("lat 0.0 ms", ir, Justification::centredRight);
    }
    // libelles au-dessus de certains controles
    auto tag = [&] (Component& c, const String& t)
    {
        if (! c.isVisible()) return;
        auto r = c.getBounds().toFloat().translated (0, -14.f * s).withHeight (13.f * s);
        g.setColour (dim);
        g.setFont (font (9.5f * s, true, 0.3f));
        g.drawText (lower (t), r, Justification::centred);
    };
    for (auto* sg : segs) tag (*sg, sg->buttons.size() == 5 ? "window" : "pitch step");
    if (quickPitch.size() > 3 && quickPitch[3]->isVisible())
    {
        auto u = quickPitch[3]->getBounds();
        for (int i = 4; i < quickPitch.size(); ++i) u = u.getUnion (quickPitch[i]->getBounds());
        g.setColour (dim);
        g.setFont (font (9.5f * s, true, 0.3f));
        g.drawText (u8 ("intervalles"), u.toFloat().translated (0, -14.f * s).withHeight (13.f * s), Justification::centred);
    }
    if (page == pointsPage)
    {
        // en-tete de l'inspecteur : couleur + numero du point, ou mode d'emploi s'il n'y a pas de selection
        const auto& pa = panels[panels.size() - 2].area;
        const int k = pointsCtrl.getPrimary();
        auto hr = pa.toFloat().reduced (16.f * s, 10.f * s).withHeight (20.f * s).withTrimmedLeft (60.f * s).withTrimmedRight (40.f * s);
        g.setFont (font (11.f * s));
        if (k >= 0)
        {
            const auto col = PointsController::colourFor (k);
            g.setColour (col);
            g.fillEllipse (hr.removeFromLeft (14.f * s).withSizeKeepingCentre (12.f * s, 12.f * s));
            hr.removeFromLeft (6.f * s);
            g.setColour (text);
            const int n = pointsCtrl.getSelection().size();
            g.drawText (lower ("point " + String (k + 1) + (n > 1 ? u8 ("  ·  ") + String (n) + u8 (" sélectionnés (l'inspecteur règle le point ") + String (k + 1) + ")" : String())),
                        hr, Justification::centredLeft);
        }
        else
        {
            auto body = pa.toFloat().reduced (40.f * s, 80.f * s);
            g.setColour (dim);
            g.setFont (font (13.f * s));
            g.drawFittedText (lower (u8 ("aucun point sélectionné.\n\ndouble-clic dans la vue des grains pour ajouter un point,\nou charge un jeu de points dans l'en-tête de la vue.")),
                              body.toNearestInt(), Justification::centred, 6, 0.9f);
        }
        const auto& pb = panels.back().area;
        int on = 0;
        for (int i = 0; i < ddim::maxPoints; ++i) on += pointsCtrl.isOn (i) ? 1 : 0;
        auto cr = pb.toFloat().reduced (16.f * s, 0).withY ((float) pb.getY() + 36.f * s + 170.f * s).withHeight (28.f * s);
        g.setColour (text);
        g.setFont (font (12.f * s));
        g.drawText (String (on) + " / " + String (ddim::maxPoints) + " points", cr, Justification::centred);
    }
    if (getProperties()["byp"])
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRect (getLocalBounds().withTrimmedTop (header.getBottom()));
    }
}

void DdimEditor::resized()
{
    using namespace juce;
    const float s = (float) getWidth() / baseW;
    uiScale = s;
    auto R = [s] (float x, float y, float w, float h) { return Rectangle<int> (roundToInt (x * s), roundToInt (y * s), roundToInt (w * s), roundToInt (h * s)); };
    auto px = [s] (float v) { return roundToInt (v * s); };

    // ---- en-tete (memes positions que ravenn)
    header = R (0, 0, baseW, 70);
    logoArea = R (14, 6, 236, 58);
    undoBtn.setBounds (R (254, 18, 46, 34));
    redoBtn.setBounds (R (302, 18, 46, 34));
    resetBtn.setBounds (R (350, 18, 54, 34));
    prevBtn.setBounds (R (410, 18, 28, 34));
    presetNameBtn.setBounds (R (440, 18, 150, 34));
    nextBtn.setBounds (R (592, 18, 28, 34));
    saveBtn.setBounds (R (624, 18, 56, 34));
    folderBtn.setBounds (R (682, 18, 72, 34));
    importBtn.setBounds (R (756, 18, 66, 34));
    randomBtn.setBounds (R (826, 18, 80, 34));
    bypass.setBounds (R (974, 18, 86, 34));
    for (int i = 0; i < slotBtns.size(); ++i) slotBtns[i]->setBounds (R (1066 + 30.f * (float) i, 18, 30, 34));
    copyBtn.setBounds (R (1188, 18, 40, 34));
    browser.setBounds (getLocalBounds().withTrimmedTop (px (70)));

    // ---- zones fixes
    grainView.setBounds (R (12, 82, 770, 214));
    stereoView.setBounds (R (792, 82, 196, 214));
    meters.setBounds (R (1000, 82, 228, 434));
    {
        auto a = R (1000, 528, 228, 260).reduced (px (12)).withTrimmedTop (px (22));
        const int mh = a.getHeight() * 58 / 100;
        mixK->setBounds (a.removeFromTop (mh).withSizeKeepingCentre (px (120), mh));
        inK->setBounds (a.removeFromLeft (a.getWidth() / 2).reduced (px (6), 0));
        outK->setBounds (a.reduced (px (6), 0));
    }
    tabArea = R (12, 840, 1216, 32);
    {
        auto t = tabArea;
        const int w = t.getWidth() / tabs.size();
        for (auto* b : tabs) b->setBounds (t.removeFromLeft (w).reduced (px (3), 0));
    }
    help.setBounds (R (12, 796, 1100, 36));
    lookBtn.setBounds (R (1120, 798, 108, 32));

    // ---- panneaux de la page
    auto area = [&] (const String& title, int pg) -> Rectangle<int>&
    {
        for (auto& pn : panels) if (pn.title == title && pn.page == pg) return pn.area;
        jassertfalse;
        return panels.front().area;
    };
    auto inner = [&] (Rectangle<int> a) { return a.reduced (px (14)).withTrimmedTop (px (22)).withTrimmedBottom (px (26)); };
    auto visibleOn = [&] (int pg, std::function<bool (Component*)> pred) -> Component*
    {
        for (auto& [c, pp] : pageOf) if (pp == pg && pred (c)) return c;
        return nullptr;
    };
    auto knobOn = [&] (int pg, const String& id) -> Knob*
    {
        return dynamic_cast<Knob*> (visibleOn (pg, [&] (Component* c) { auto* k = dynamic_cast<Knob*> (c); return k != nullptr && k->paramId == id; }));
    };
    auto quad = [&] (Rectangle<int> a, std::initializer_list<Knob*> ks)
    {
        // 2 x 2 (ou 3 : deux en haut, un centre en bas)
        const int rh = a.getHeight() / 2, cw = a.getWidth() / 2;
        std::vector<Knob*> v (ks);
        auto top = a.removeFromTop (rh);
        if (v.size() > 0 && v[0]) v[0]->setBounds (top.removeFromLeft (cw).reduced (px (6)));
        if (v.size() > 1 && v[1]) v[1]->setBounds (top.reduced (px (6)));
        if (v.size() == 3 && v[2]) v[2]->setBounds (a.withSizeKeepingCentre (cw, a.getHeight()).reduced (px (6)));
        if (v.size() == 4)
        {
            if (v[2]) v[2]->setBounds (a.removeFromLeft (cw).reduced (px (6)));
            if (v[3]) v[3]->setBounds (a.reduced (px (6)));
        }
    };
    auto pitchKnobOn = [&] (int pg) -> Knob* { for (auto* k : pitchKnobs) for (auto& [c, pp] : pageOf) if (c == k && pp == pg) return k; return nullptr; };
    auto stepKnobOn = [&] (int pg) -> Knob* { for (auto* k : stepKnobs) for (auto& [c, pp] : pageOf) if (c == k && pp == pg) return k; return nullptr; };
    auto segOn = [&] (int pg) -> Segmented* { for (auto* sg : segs) for (auto& [c, pp] : pageOf) if (c == sg && pp == pg) return sg; return nullptr; };
    auto pillOn = [&] (int pg) -> Pill* { for (auto* pl : pills) for (auto& [c, pp] : pageOf) if (c == pl && pp == pg) return pl; return nullptr; };
    std::vector<TextButton*> qp0, qp2;
    for (auto* b : quickPitch) for (auto& [c, pp] : pageOf) if (c == b) (pp == 0 ? qp0 : qp2).push_back (b);

    // page 0 : play
    area ("grains", 0) = R (12, Y, 300, H);
    area ("pitch", 0) = R (324, Y, 340, H);
    area ("space", 0) = R (676, Y, 312, H);
    quad (inner (area ("grains", 0)), { knobOn (0, "size"), knobOn (0, "density"), knobOn (0, "position"), knobOn (0, "jitter") });
    {
        auto a = inner (area ("pitch", 0));
        auto bottom = a.removeFromBottom (px (34));
        a.removeFromBottom (px (22));
        auto modeRow = a.removeFromBottom (px (30));
        a.removeFromBottom (px (10));
        if (auto* k = pitchKnobOn (0)) k->setBounds (a.withSizeKeepingCentre (jmin (a.getWidth(), px (200)), a.getHeight()));
        if (auto* sg = segOn (0)) sg->setBounds (modeRow);
        auto qb = bottom.removeFromLeft (px (170));
        const int bw = qb.getWidth() / jmax (1, (int) qp0.size());
        for (auto* b : qp0) b->setBounds (qb.removeFromLeft (bw));
        if (auto* k = stepKnobOn (0)) k->setBounds (Rectangle<int> (bottom.getRight() - px (110), bottom.getY() - px (70), px (110), px (104)));
    }
    {
        auto a = inner (area ("space", 0));
        auto pr = a.removeFromBottom (px (34));
        a.removeFromBottom (px (8));
        quad (a, { knobOn (0, "width"), knobOn (0, "spread"), knobOn (0, "feedback") });
        if (auto* pl = pillOn (0)) pl->setBounds (pr.withSizeKeepingCentre (px (140), pr.getHeight()));
    }

    // page 1 : grains
    area ("timing", 1) = R (12, Y, 300, H);
    area ("source", 1) = R (324, Y, 340, H);
    area ("window", 1) = R (676, Y, 312, H);
    quad (inner (area ("timing", 1)), { knobOn (1, "density"), knobOn (1, "jitter"), knobOn (1, "size") });
    quad (inner (area ("source", 1)), { knobOn (1, "position"), knobOn (1, "spray"), knobOn (1, "reverse") });
    {
        auto a = inner (area ("window", 1));
        auto row = a.removeFromBottom (px (34));
        a.removeFromBottom (px (24));
        windowView.setBounds (a.reduced (px (6), px (20)));
        if (auto* sg = segOn (1)) sg->setBounds (row);
    }

    // page 2 : pitch
    area ("pitch", 2) = R (12, Y, 652, H);
    area ("random", 2) = R (676, Y, 312, H);
    {
        auto a = inner (area ("pitch", 2));
        ruler.setBounds (a.removeFromBottom (px (86)));
        a.removeFromBottom (px (10));
        auto left = a.removeFromLeft (px (270));
        if (auto* k = pitchKnobOn (2)) k->setBounds (left.reduced (px (6)));
        a.removeFromLeft (px (16));
        a.removeFromTop (px (30));
        if (auto* sg = segOn (2)) sg->setBounds (a.removeFromTop (px (34)));
        a.removeFromTop (px (34));
        auto qr = a.removeFromTop (px (32));
        const int bw = qr.getWidth() / jmax (1, (int) qp2.size());
        for (auto* b : qp2) b->setBounds (qr.removeFromLeft (bw));
        a.removeFromTop (px (12));
        if (auto* k = stepKnobOn (2)) k->setBounds (a.withSizeKeepingCentre (px (130), jmin (a.getHeight(), px (130))));
    }
    if (auto* k = knobOn (2, "pitchRandom")) { auto a = inner (area ("random", 2)); k->setBounds (a.withSizeKeepingCentre (jmin (a.getWidth(), px (200)), jmin (a.getHeight(), px (240)))); }

    // page 3 : space & tone
    area ("stereo", 3) = R (12, Y, 300, H);
    area ("feedback", 3) = R (324, Y, 340, H);
    area ("filter", 3) = R (676, Y, 312, H);
    {
        auto a = inner (area ("stereo", 3));
        const int hh = a.getHeight() / 2;
        if (auto* k = knobOn (3, "width")) k->setBounds (a.removeFromTop (hh).withSizeKeepingCentre (px (150), hh).reduced (px (4)));
        if (auto* k = knobOn (3, "spread")) k->setBounds (a.withSizeKeepingCentre (px (150), a.getHeight()).reduced (px (4)));
    }
    {
        auto a = inner (area ("feedback", 3));
        auto pr = a.removeFromBottom (px (40));
        if (auto* pl = pillOn (3)) pl->setBounds (pr.withSizeKeepingCentre (px (160), px (36)));
        if (auto* k = knobOn (3, "feedback")) k->setBounds (a.withSizeKeepingCentre (jmin (a.getWidth(), px (200)), jmin (a.getHeight(), px (250))));
    }
    {
        auto a = inner (area ("filter", 3));
        const int hh = a.getHeight() / 2;
        if (auto* k = knobOn (3, "lowCut")) k->setBounds (a.removeFromTop (hh).withSizeKeepingCentre (px (150), hh).reduced (px (4)));
        if (auto* k = knobOn (3, "highCut")) k->setBounds (a.withSizeKeepingCentre (px (150), a.getHeight()).reduced (px (4)));
    }

    // page 4 : points
    area ("point", pointsPage) = R (12, Y, 652, H);
    area ("points", pointsPage) = R (676, Y, 312, H);
    {
        auto a = inner (area ("point", pointsPage));
        auto acts = a.removeFromBottom (px (34));
        a.removeFromBottom (px (14));
        const int rh = a.getHeight() / 2;
        auto row1 = a.removeFromTop (rh), row2 = a;
        const int cw = row1.getWidth() / 4;
        for (int i = 0; i < 4; ++i) ptKnobs[(size_t) i]->setBounds (row1.removeFromLeft (cw).reduced (px (6)));
        for (int i = 4; i < 7; ++i) ptKnobs[(size_t) i]->setBounds (row2.removeFromLeft (cw).reduced (px (6)));
        auto ms = row2.reduced (px (10), 0);
        const int ph = px (34);
        auto pills2 = ms.withSizeKeepingCentre (ms.getWidth(), ph * 2 + px (12));
        ptMute->setBounds (pills2.removeFromTop (ph));
        pills2.removeFromTop (px (12));
        ptSolo->setBounds (pills2.removeFromTop (ph));
        const int bw = acts.getWidth() / ptActions.size();
        for (auto* b : ptActions) b->setBounds (acts.removeFromLeft (bw).reduced (px (3), 0));
    }
    {
        auto a = inner (area ("points", pointsPage));
        if (auto* k = knobOn (pointsPage, "cloud")) k->setBounds (a.removeFromTop (px (170)).withSizeKeepingCentre (px (140), px (170)));
        a.removeFromTop (px (34));   // nombre de points (dessine)
        for (auto* b : ptGlobal)
        {
            b->setBounds (a.removeFromTop (px (32)).reduced (px (8), 0));
            a.removeFromTop (px (8));
        }
    }

    // jeux de points : dans l'en-tete de la vue des grains
    setPrev.setBounds (R (460, 86, 26, 24));
    setName.setBounds (R (490, 86, 180, 24));
    setNext.setBounds (R (674, 86, 26, 24));
    setSave.setBounds (R (704, 86, 70, 24));

    // resets par partie (↺ en haut a droite de chaque panneau)
    for (size_t i = 0; i < panels.size(); ++i)
        sectionResets[(int) i]->setBounds (panels[i].area.getRight() - px (30), panels[i].area.getY() + px (6), px (22), px (20));

    background = {};
    skin.applyLayout();   // ecosysteme : toujours en dernier
}
