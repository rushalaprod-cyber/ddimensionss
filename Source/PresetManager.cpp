#include "PresetManager.h"

namespace ddim
{
std::vector<PresetManager::Factory> makeFactoryPresets();

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : state (s)
{
    factory = makeFactoryPresets();
    current = factory.front().name;
    juce::StringArray fav;
    fav.addLines (favouritesFile().loadFileAsString());
    fav.removeEmptyStrings();
    favourites = fav;
}

juce::StringArray PresetManager::categoryOrder()
{
    return { "INIT", "SUBTLE", "WIDE", "ULTRA WIDE", "DEPTH", "SPACE", "SHIMMER", "PITCH", "VOCALS",
             "LEAD", "KEYS", "PADS", "BASS", "DRUMS", "FX", "EXPERIMENTAL" };
}

juce::File PresetManager::getDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("ddimensionss").getChildFile ("Presets");
}

juce::File PresetManager::favouritesFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("ddimensionss").getChildFile ("favourites.txt");
}

juce::StringArray PresetManager::getFactoryNames() const
{
    juce::StringArray n;
    for (auto& f : factory) n.add (f.name);
    return n;
}

juce::StringArray PresetManager::getFactoryNamesIn (const juce::String& category) const
{
    juce::StringArray n;
    for (auto& f : factory) if (f.category == category) n.add (f.name);
    return n;
}

juce::String PresetManager::categoryOf (const juce::String& name) const
{
    for (auto& f : factory) if (f.name == name) return f.category;
    return userCategory;
}

juce::String PresetManager::descriptionOf (const juce::String& name) const
{
    for (auto& f : factory) if (f.name == name) return f.description;
    return juce::String::fromUTF8 ("preset utilisateur");
}

juce::StringArray PresetManager::getUserNames() const
{
    juce::StringArray names;
    for (auto& f : getDirectory().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension))
        if (! isFactory (f.getFileNameWithoutExtension()))
            names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

juce::StringArray PresetManager::getAllNames() const
{
    auto all = getFactoryNames();
    all.addArray (getUserNames());
    return all;
}

bool PresetManager::isFactory (const juce::String& name) const
{
    for (auto& f : factory) if (f.name == name) return true;
    return false;
}

void PresetManager::setAll (const std::vector<std::pair<juce::String, float>>& values)
{
    for (auto* p : state.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            if (rp->getParameterID() == "bypass") continue;   // un preset ne touche jamais au bypass
            float v = rp->getDefaultValue();
            for (auto& [id, val] : values)
                if (id == rp->getParameterID()) v = rp->convertTo0to1 (val);
            if (std::abs (rp->getValue() - v) > 1.0e-6f)
            {
                rp->beginChangeGesture();
                rp->setValueNotifyingHost (v);
                rp->endChangeGesture();
            }
        }
}

void PresetManager::snapshot()
{
    loaded.clear();
    for (auto* p : state.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->getParameterID() != "bypass")
                loaded.push_back ({ rp, rp->getValue() });
}

bool PresetManager::isModified() const
{
    for (auto& [p, v] : loaded)
        if (std::abs (p->getValue() - v) > 1.0e-4f) return true;
    return false;
}

bool PresetManager::load (const juce::String& name)
{
    for (auto& f : factory)
        if (f.name == name)
        {
            setAll (f.values);
            current = name;
            state.state.setProperty ("preset", current, nullptr);
            snapshot();
            return true;
        }

    auto file = getDirectory().getChildFile (name + fileExtension);
    auto xml = juce::parseXML (file);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return false;
    // on relit chaque parametre (pas replaceState) : annulable, et le bypass ne bouge pas
    std::vector<std::pair<juce::String, float>> vals;
    for (auto* c : xml->getChildWithTagNameIterator ("PARAM"))
        vals.push_back ({ c->getStringAttribute ("id"), (float) c->getDoubleAttribute ("value") });
    setAll (vals);
    current = name;
    state.state.setProperty ("preset", current, nullptr);
    snapshot();
    return true;
}

bool PresetManager::save (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty() || isFactory (name)) return false;
    auto dir = getDirectory();
    if (! dir.createDirectory()) return false;
    auto st = state.copyState();
    st.setProperty ("preset", name, nullptr);
    if (auto xml = st.createXml())
        if (xml->writeTo (dir.getChildFile (name + fileExtension)))
        {
            current = name;
            state.state.setProperty ("preset", current, nullptr);
            snapshot();
            return true;
        }
    return false;
}

bool PresetManager::remove (const juce::String& name)
{
    if (isFactory (name)) return false;
    auto file = getDirectory().getChildFile (name + fileExtension);
    // corbeille si le systeme en a une (sinon suppression : certains Linux n'ont pas de corbeille)
    if (! file.existsAsFile() || ! (file.moveToTrash() || file.deleteFile())) return false;
    if (favourites.contains (name)) toggleFavourite (name);
    if (current == name) current = factory.front().name;
    return true;
}

bool PresetManager::rename (const juce::String& from, const juce::String& rawTo)
{
    const auto to = juce::File::createLegalFileName (rawTo.trim());
    if (isFactory (from) || to.isEmpty() || isFactory (to)) return false;
    auto src = getDirectory().getChildFile (from + fileExtension);
    auto dst = getDirectory().getChildFile (to + fileExtension);
    if (! src.existsAsFile() || dst.exists() || ! src.moveFileTo (dst)) return false;
    if (favourites.contains (from)) { favourites.removeString (from); favourites.add (to); saveFavourites(); }
    if (current == from) { current = to; state.state.setProperty ("preset", current, nullptr); }
    return true;
}

int PresetManager::importFiles (const juce::Array<juce::File>& files)
{
    auto dir = getDirectory();
    dir.createDirectory();
    int n = 0;
    for (auto& f : files)
    {
        auto xml = juce::XmlDocument::parse (f);
        if (xml == nullptr || ! xml->hasTagName (state.state.getType())) continue;   // pas un preset ddimensionss
        auto dest = dir.getNonexistentChildFile (f.getFileNameWithoutExtension(), fileExtension, false);
        if (f.copyFileTo (dest)) ++n;
    }
    return n;
}

void PresetManager::openFolder() const
{
    auto dir = getDirectory();
    dir.createDirectory();
    dir.startAsProcess();
}

void PresetManager::next()
{
    auto all = getAllNames();
    if (all.isEmpty()) return;
    load (all[(all.indexOf (current) + 1) % all.size()]);
}

void PresetManager::previous()
{
    auto all = getAllNames();
    if (all.isEmpty()) return;
    const int i = all.indexOf (current);
    load (all[(i <= 0 ? all.size() : i) - 1]);
}

void PresetManager::restoreName()
{
    const auto n = state.state.getProperty ("preset").toString();
    current = n.isNotEmpty() ? n : factory.front().name;
    // l'etat restaure devient la reference : pas d'asterisque a l'ouverture d'une session
    snapshot();
}

void PresetManager::toggleFavourite (const juce::String& name)
{
    if (favourites.contains (name)) favourites.removeString (name);
    else favourites.add (name);
    saveFavourites();
}

void PresetManager::saveFavourites() const
{
    auto f = favouritesFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText (favourites.joinIntoString ("\n"));
}
}
