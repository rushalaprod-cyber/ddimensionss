#include "PresetBrowser.h"

using namespace venom;

namespace
{
    const char* favCategory = "FAVORIS";
    // tuile : clic gauche = charger, clic droit = menu (le bouton ne recoit que le clic gauche)
    struct Tile : juce::TextButton
    {
        std::function<void()> onRightClick;
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; }
            juce::TextButton::mouseDown (e);
        }
    };
}

PresetBrowser::PresetBrowser (DdimProcessor& p) : proc (p)
{
    search.setTextToShowWhenEmpty (u8 ("rechercher un preset…"), dim);
    search.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0e0e11));
    search.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff2e2e35));
    search.setFont (font (15.f));
    search.setIndents (12, 8);
    search.onTextChange = [this] { rebuildTiles(); };
    search.onEscapeKey = [this] { if (search.isEmpty()) { if (onClose) onClose(); } else search.clear(); };
    addAndMakeVisible (search);
    closeBtn.setButtonText ("fermer");
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    saveBtn.onClick = [this] { if (onSave) onSave(); };
    importBtn.onClick = [this] { if (onImport) onImport(); };
    folderBtn.onClick = [this] { proc.presets.openFolder(); };
    saveBtn.setTooltip (u8 ("enregistre le réglage actuel comme preset (documents/ddimensionss/presets)."));
    importBtn.setTooltip (u8 ("importe des fichiers .ddim dans ton dossier de presets."));
    folderBtn.setTooltip (u8 ("ouvre le dossier des presets."));
    for (auto* b : { &closeBtn, &saveBtn, &importBtn, &folderBtn }) addAndMakeVisible (b);
    closeBtn.setColour (juce::TextButton::buttonOnColourId, cyan);
    closeBtn.setToggleState (true, juce::dontSendNotification);
    refresh();
}

void PresetBrowser::syncSelection()
{
    const auto cur = proc.presets.getCurrent();
    for (auto* t : tiles) t->setToggleState (t->getProperties()["name"].toString() == cur, juce::dontSendNotification);
}

void PresetBrowser::refresh()
{
    catBtns.clear();
    juce::StringArray cats { "all" };
    if (! proc.presets.getFavourites().isEmpty()) cats.add (favCategory);
    cats.addArray (ddim::PresetManager::categoryOrder());
    if (! proc.presets.getUserNames().isEmpty()) cats.add (ddim::PresetManager::userCategory);
    if (! cats.contains (category)) category = "all";
    for (auto& c : cats)
    {
        auto* b = catBtns.add (new juce::TextButton (c == favCategory ? u8 ("★ favoris") : c));
        b->getProperties().set ("tab", true);
        b->getProperties().set ("cat", c);
        b->setToggleState (c == category, juce::dontSendNotification);
        b->onClick = [this, c]
        {
            category = c;
            // (pas de refresh() ici : il detruirait le bouton en cours de clic)
            for (auto* x : catBtns) x->setToggleState (x->getProperties()["cat"].toString() == c, juce::dontSendNotification);
            rebuildTiles();
        };
        addAndMakeVisible (b);
    }
    rebuildTiles();
}

void PresetBrowser::rebuildTiles()
{
    tiles.clear();
    scrollY = 0;
    const auto q = search.getText().trim().toLowerCase();
    auto& pm = proc.presets;
    auto addTile = [&] (const juce::String& name)
    {
        const auto cat = pm.categoryOf (name);
        if (category == favCategory) { if (! pm.isFavourite (name)) return; }
        else if (category != "all" && category != cat) return;
        if (q.isNotEmpty() && ! name.toLowerCase().contains (q) && ! cat.toLowerCase().contains (q)) return;
        auto* t = new Tile();
        t->setButtonText ((pm.isFavourite (name) ? u8 ("★ ") : juce::String()) + name);
        t->getProperties().set ("name", name);
        t->setColour (juce::TextButton::buttonOnColourId, cyan);
        t->setToggleState (name == pm.getCurrent(), juce::dontSendNotification);
        t->setTooltip (lower (cat) + " : " + pm.descriptionOf (name) + u8 ("  (clic droit : favori, renommer, supprimer)"));
        t->onClick = [this, name]
        {
            proc.undo.beginNewTransaction ("preset");
            proc.presets.load (name);
            syncSelection();
        };
        juce::Component::SafePointer<Tile> safe (t);
        t->onRightClick = [this, name, safe] { if (safe != nullptr) tileMenu (name, *safe); };
        tiles.add (t);
        addAndMakeVisible (t);
    };
    for (auto& n : pm.getAllNames()) addTile (n);
    resized();
    repaint();
}

void PresetBrowser::tileMenu (const juce::String& name, juce::Component& target)
{
    auto& pm = proc.presets;
    juce::PopupMenu m;
    m.addSectionHeader (name);
    m.addItem (1, pm.isFavourite (name) ? u8 ("retirer des favoris") : u8 ("ajouter aux favoris ★"));
    const bool user = ! pm.isFactory (name);
    m.addItem (2, "renommer", user);
    m.addItem (3, "supprimer", user);
    juce::Component::SafePointer<PresetBrowser> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target), [safe, name] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& pm2 = safe->proc.presets;
        if (r == 1) { pm2.toggleFavourite (name); safe->refresh(); }
        else if (r == 2)
        {
            auto* w = new juce::AlertWindow ("renommer", "nouveau nom :", juce::MessageBoxIconType::NoIcon, safe.getComponent());
            w->addTextEditor ("n", name);
            w->addButton ("ok", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, name] (int res)
            {
                if (res == 1 && safe != nullptr && safe->proc.presets.rename (name, w->getTextEditorContents ("n"))) safe->refresh();
            }), true);
        }
        else if (r == 3)
        {
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("supprimer")
                                              .withMessage (u8 ("mettre « ") + name + u8 (" » à la corbeille ?"))
                                              .withButton ("supprimer").withButton ("annuler").withAssociatedComponent (safe.getComponent()),
                                          [safe, name] (int res) { if (res == 1 && safe != nullptr && safe->proc.presets.remove (name)) safe->refresh(); });
        }
    });
}

void PresetBrowser::resized()
{
    const float s = (float) getWidth() / 1240.f;
    auto px = [s] (float v) { return juce::roundToInt (v * s); };
    panel = getLocalBounds().reduced (px (60), px (24));
    auto a = panel.reduced (px (18)).withTrimmedTop (px (26));
    auto top = a.removeFromTop (px (36));
    closeBtn.setBounds (top.removeFromRight (px (100)));
    top.removeFromRight (px (8));
    folderBtn.setBounds (top.removeFromRight (px (84)));
    importBtn.setBounds (top.removeFromRight (px (80)));
    saveBtn.setBounds (top.removeFromRight (px (70)));
    top.removeFromRight (px (12));
    search.setBounds (top.reduced (0, px (3)));
    a.removeFromTop (px (12));
    auto left = a.removeFromLeft (px (200));
    const int ch = juce::jmin (px (34), (left.getHeight() - px (2) * catBtns.size()) / juce::jmax (1, catBtns.size()));
    for (auto* b : catBtns) { b->setBounds (left.removeFromTop (ch)); left.removeFromTop (px (2)); }
    a.removeFromLeft (px (16));
    tileArea = a.withTrimmedBottom (px (20));
    const int cols = 3, th = px (38), gap = px (8);
    const int tw = (tileArea.getWidth() - gap * (cols - 1)) / cols;
    const int rows = (tiles.size() + cols - 1) / cols;
    maxScroll = juce::jmax (0, rows * (th + gap) - gap - tileArea.getHeight());
    scrollY = juce::jlimit (0, maxScroll, scrollY);
    for (int i = 0; i < tiles.size(); ++i)
    {
        const juce::Rectangle<int> r (tileArea.getX() + (i % cols) * (tw + gap), tileArea.getY() + (i / cols) * (th + gap) - scrollY, tw, th);
        tiles[i]->setBounds (r);
        tiles[i]->setVisible (tileArea.contains (r));
    }
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    const float s = (float) getWidth() / 1240.f;
    drawPanel (g, panel.toFloat(), s);
    drawPanelTitle (g, panel.toFloat(), "presets", s);
    if (maxScroll > 0)
    {
        const auto ta = tileArea.toFloat();
        const float total = ta.getHeight() + (float) maxScroll, frac = ta.getHeight() / total;
        auto trk = juce::Rectangle<float> (ta.getRight() + 5.f * s, ta.getY(), 3.f * s, ta.getHeight());
        g.setColour (track); g.fillRoundedRectangle (trk, 1.5f * s);
        g.setColour (cyan.withAlpha (0.8f));
        g.fillRoundedRectangle (trk.withHeight (trk.getHeight() * frac).withY (ta.getY() + (ta.getHeight() - trk.getHeight() * frac) * (float) scrollY / (float) maxScroll), 1.5f * s);
    }
    g.setColour (dim);
    g.setFont (font (12.f * s));
    const auto foot = juce::Rectangle<int> (tileArea.getX(), tileArea.getBottom() + juce::roundToInt (4 * s), tileArea.getWidth(), juce::roundToInt (16 * s));
    if (tiles.isEmpty())
        g.drawText (u8 ("aucun preset ne correspond."), tileArea, juce::Justification::centredTop);
    else
        g.drawText (juce::String (tiles.size()) + " presets  ·  clic = charger  ·  clic droit = favori / renommer / supprimer", foot, juce::Justification::centredLeft);
}
