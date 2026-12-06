#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <set>
#include <vector>

namespace rs
{

/** Ce qu'on sait d'un sample : lu dans son nom, son dossier et son en-tête audio. */
struct SampleInfo
{
    juce::String path;
    juce::String name;          // nom de fichier sans extension
    juce::String folder;        // dossier parent (affichage)
    juce::String category;      // Kick, Pad, Strings… (vide si inconnu)
    juce::String key;           // « A min », « C# maj »… (vide si inconnue)
    juce::String source;        // « Freesound » ou vide
    juce::String searchText;    // nom + dossiers + tags, en minuscules
    double duration = 0.0;
    int bpm = 0;
    bool isLoop = false;
    juce::int64 modified = 0;
};

/** Analyse d'un nom de fichier (fonctions pures, testées dans tests/). */
namespace NameAnalysis
{
    juce::StringArray tokenise (const juce::String& text);
    int findBpm (const juce::StringArray& tokens);              // 0 si absent
    juce::String findKey (const juce::StringArray& tokens);     // "" si absente, sinon « A min » / « F# maj »
    juce::String findCategory (const juce::StringArray& tokens);
    const juce::StringArray& categories();
    const juce::StringArray& keys();                            // les 24 tonalités, pour le filtre
}

/** Critères de recherche de l'onglet Bibliothèque. */
struct SearchQuery
{
    juce::String text;
    juce::String category;      // vide = toutes
    juce::String key;           // vide = toutes
    int kind = 0;               // 0 tout, 1 boucles, 2 one-shots
    int bpmMin = 0, bpmMax = 0; // 0 = pas de limite
    bool favouritesOnly = false;
};

/**
    Index des samples : parcourt les dossiers choisis dans un thread séparé, garde un cache
    sur disque (un fichier déjà vu n'est pas relu) et répond aux recherches.
    Les auditeurs (ChangeListener) sont prévenus pendant et après le scan.
*/
class SampleIndex final : public juce::ChangeBroadcaster,
                          private juce::Thread
{
public:
    explicit SampleIndex (juce::File cacheFile);
    ~SampleIndex() override;

    void setFolders (const juce::StringArray& folders);
    juce::StringArray getFolders() const;
    void rescan();
    void addFile (const juce::File& file, const juce::String& source);  // après un téléchargement

    bool isScanning() const noexcept { return isThreadRunning(); }
    int getNumSamples() const;

    std::vector<SampleInfo> search (const SearchQuery&) const;

    bool isFavourite (const juce::String& path) const;
    void setFavourite (const juce::String& path, bool shouldBe);

    static SampleInfo analyse (const juce::File&, juce::AudioFormatManager&, const juce::String& source);

private:
    void run() override;
    void load();
    void save() const;

    juce::File cacheFile;
    juce::AudioFormatManager formats;
    mutable juce::CriticalSection lock;
    std::vector<SampleInfo> samples;
    std::set<juce::String> favourites;
    juce::StringArray folders;
};

} // namespace rs
