#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Presets de ddimensionss : presets d'usine (dans le code, ranges par categorie) + presets
// utilisateur (fichiers .ddim dans Documents/ddimensionss/Presets) + favoris.
// Tout se passe sur le thread de l'interface (jamais dans le traitement audio).
namespace ddim
{
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState&);

    struct Factory
    {
        juce::String name, category, description;
        std::vector<std::pair<juce::String, float>> values;   // parametres differents du defaut
    };

    static juce::StringArray categoryOrder();               // INIT, SUBTLE, ... EXPERIMENTAL
    const std::vector<Factory>& getFactory() const noexcept { return factory; }
    juce::StringArray getFactoryNames() const;
    juce::StringArray getFactoryNamesIn (const juce::String& category) const;
    juce::String categoryOf (const juce::String& name) const;   // "MY PRESETS" pour un preset utilisateur
    juce::String descriptionOf (const juce::String& name) const;
    juce::StringArray getUserNames() const;
    juce::StringArray getAllNames() const;
    bool isFactory (const juce::String& name) const;

    bool load (const juce::String& name);
    bool save (const juce::String& name);
    bool remove (const juce::String& name);
    bool rename (const juce::String& from, const juce::String& to);
    int importFiles (const juce::Array<juce::File>& files);
    void openFolder() const;
    void next();
    void previous();

    juce::String getCurrent() const { return current; }
    void restoreName();          // relit le nom sauve dans l'etat (session, slot A/B)
    bool isModified() const;     // un reglage a bouge depuis le chargement du preset

    bool isFavourite (const juce::String& name) const { return favourites.contains (name); }
    void toggleFavourite (const juce::String& name);
    juce::StringArray getFavourites() const { return favourites; }

    static juce::File getDirectory();
    static juce::File favouritesFile();
    static constexpr const char* userCategory = "MY PRESETS";
    static constexpr const char* fileExtension = ".ddim";

private:
    void setAll (const std::vector<std::pair<juce::String, float>>& values);   // defauts + valeurs donnees
    void snapshot();
    void saveFavourites() const;

    juce::AudioProcessorValueTreeState& state;
    std::vector<Factory> factory;
    juce::String current;
    std::vector<std::pair<juce::RangedAudioParameter*, float>> loaded;   // valeurs au chargement
    juce::StringArray favourites;
};
}
