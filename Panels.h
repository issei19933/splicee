#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SampleIndex.h"
#include "FreesoundClient.h"
#include "PreviewPlayer.h"

namespace rs
{

/** Ce que les onglets partagent. */
struct AppContext
{
    SampleIndex& index;
    FreesoundClient& freesound;
    PreviewPlayer& player;
    juce::PropertiesFile& settings;
    juce::AudioDeviceManager& deviceManager;

    juce::File downloadFolder() const;
    void saveFreesoundSettings();
};

//==============================================================================
/** Onglet Bibliothèque : recherche façon Splice dans tes dossiers, favoris, glisser vers Cubase. */
class LibraryPanel final : public juce::Component,
                           private juce::TableListBoxModel,
                           private juce::ChangeListener,
                           private juce::Timer
{
public:
    explicit LibraryPanel (AppContext&);
    ~LibraryPanel() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void refresh();

private:
    int getNumRows() override;
    void paintRowBackground (juce::Graphics&, int row, int w, int h, bool selected) override;
    void paintCell (juce::Graphics&, int row, int col, int w, int h, bool selected) override;
    void cellClicked (int row, int col, const juce::MouseEvent&) override;
    void cellDoubleClicked (int row, int col, const juce::MouseEvent&) override;
    void selectedRowsChanged (int lastRowSelected) override;
    void sortOrderChanged (int columnId, bool forwards) override;
    juce::var getDragSourceDescription (const juce::SparseSet<int>& rows) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void playRow (int row);
    juce::String formatDuration (double) const;

    AppContext& ctx;
    std::vector<SampleInfo> rows;
    juce::TextEditor searchBox, bpmMin, bpmMax;
    juce::ComboBox categoryBox, kindBox, keyBox;
    juce::ToggleButton favouritesButton { "Favoris" };
    juce::TextButton rescanButton { "Rescanner" };
    juce::Label status, bpmLabel { {}, "BPM" };
    juce::TableListBox table { "samples", this };
    bool refreshPending = false;
};

//==============================================================================
/** Onglet Freesound : recherche dans des centaines de milliers de sons gratuits et légaux. */
class FreesoundPanel final : public juce::Component,
                             private juce::TableListBoxModel
{
public:
    explicit FreesoundPanel (AppContext&);

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    int getNumRows() override;
    void paintRowBackground (juce::Graphics&, int row, int w, int h, bool selected) override;
    void paintCell (juce::Graphics&, int row, int col, int w, int h, bool selected) override;
    void selectedRowsChanged (int lastRowSelected) override;
    void cellDoubleClicked (int row, int col, const juce::MouseEvent&) override;

    void runSearch (int page);
    void downloadSelected();
    const FreesoundSound* selected() const;

    AppContext& ctx;
    juce::Component::SafePointer<FreesoundPanel> safeThis { this };
    std::vector<FreesoundSound> results;
    FreesoundQuery lastQuery;
    bool hasNextPage = false;
    int pending = 0;

    juce::TextEditor searchBox;
    juce::TextButton searchButton { "Rechercher" }, prevButton { "<" }, nextButton { ">" };
    juce::ComboBox licenceBox, durationBox, sortBox;
    juce::TextButton downloadButton { juce::String::fromUTF8 ("Télécharger") }, openPageButton { "Voir sur Freesound" };
    juce::Label status, info;
    juce::TableListBox table { "freesound", this };
};

//==============================================================================
/** Onglet Réglages : clé Freesound, connexion pour les originaux, dossiers, sortie audio. */
class SettingsPanel final : public juce::Component,
                            private juce::ListBoxModel
{
public:
    explicit SettingsPanel (AppContext&);

    void resized() override;
    void paint (juce::Graphics&) override;
    void refreshConnectionState();

private:
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;

    void addFolder();
    void chooseDownloadFolder();
    void showAudioSettings();

    AppContext& ctx;
    juce::Component::SafePointer<SettingsPanel> safeThis { this };
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Label apiKeyLabel, clientIdLabel, redirectLabel, codeLabel, connectionStatus;
    juce::TextEditor apiKeyEditor, clientIdEditor, redirectEditor, codeEditor;
    juce::HyperlinkButton applyLink { juce::String::fromUTF8 ("Créer mes identifiants gratuits sur freesound.org"),
                                      juce::URL ("https://freesound.org/apiv2/apply") };
    juce::TextButton connectButton { juce::String::fromUTF8 ("Se connecter (fichiers originaux)") },
                     validateButton { "Valider le code" },
                     disconnectButton { juce::String::fromUTF8 ("Se déconnecter") };

    juce::ListBox folderList { "folders", this };
    juce::TextButton addFolderButton { juce::String::fromUTF8 ("Ajouter un dossier…") },
                     removeFolderButton { "Retirer" },
                     rescanButton { "Rescanner" },
                     downloadFolderButton { juce::String::fromUTF8 ("Changer…") },
                     audioButton { juce::String::fromUTF8 ("Sortie audio…") };
    juce::Label downloadFolderLabel;

    juce::Rectangle<int> freesoundArea, foldersArea;
};

} // namespace rs
