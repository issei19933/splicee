#include "MainComponent.h"

namespace rs
{

juce::PropertiesFile::Options MainComponent::settingsOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Ryvenway Samples";
    o.filenameSuffix = ".settings";
    o.folderName = "Ryvenway Samples";
    o.osxLibrarySubFolder = "Application Support";
    return o;
}

static juce::File appDataFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Ryvenway Samples");
}

MainComponent::MainComponent()
    : index (appDataFolder().getChildFile ("index.json"))
{
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
    formats.registerBasicFormats();
    deviceManager.initialiseWithDefaultDevices (0, 2);

    // Réglages Freesound enregistrés
    freesound.apiKey       = settings.getValue ("fsApiKey");
    freesound.clientId     = settings.getValue ("fsClientId");
    freesound.redirectUri  = settings.getValue ("fsRedirect", FreesoundClient::defaultRedirectUri);
    freesound.accessToken  = settings.getValue ("fsAccessToken");
    freesound.refreshToken = settings.getValue ("fsRefreshToken");
    freesound.tokenExpiry  = settings.getValue ("fsTokenExpiry").getLargeIntValue();

    // Le dossier des téléchargements fait toujours partie de la bibliothèque
    auto folders = index.getFolders();
    folders.addIfNotAlreadyThere (context.downloadFolder().getFullPathName());
    context.downloadFolder().createDirectory();
    index.setFolders (folders);

    library = std::make_unique<LibraryPanel> (context);
    freesoundPanel = std::make_unique<FreesoundPanel> (context);
    settingsPanel = std::make_unique<SettingsPanel> (context);

    freesound.onTokensChanged = [this]
    {
        context.saveFreesoundSettings();
        if (settingsPanel != nullptr)
            settingsPanel->refreshConnectionState();
    };

    tabs.setTabBarDepth (36);
    tabs.setOutline (0);
    tabs.addTab (juce::String::fromUTF8 ("Bibliothèque"), theme::background, library.get(), false);
    tabs.addTab ("Freesound", theme::background, freesoundPanel.get(), false);
    tabs.addTab (juce::String::fromUTF8 ("Réglages"), theme::background, settingsPanel.get(), false);
    if (freesound.apiKey.isEmpty() && index.getNumSamples() == 0)
        tabs.setCurrentTabIndex (2);   // premier lancement : on commence par les réglages

    addAndMakeVisible (tabs);
    addAndMakeVisible (player);

    index.rescan();
    setSize (1240, 780);
}

MainComponent::~MainComponent()
{
    tabs.clearTabs();
    library.reset();
    freesoundPanel.reset();
    settingsPanel.reset();
    settings.saveIfNeeded();
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

bool MainComponent::shouldDropFilesWhenDraggedExternally (const juce::DragAndDropTarget::SourceDetails& details,
                                                           juce::StringArray& files, bool& canMoveFiles)
{
    if (auto* list = details.description.getArray())
        for (const auto& v : *list)
            if (juce::File (v.toString()).existsAsFile())
                files.add (v.toString());

    canMoveFiles = false;   // on copie toujours : tes samples restent à leur place
    return ! files.isEmpty();
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
    auto header = getLocalBounds().removeFromTop (52).reduced (16, 0);
    g.setColour (theme::text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("RYVENWAY SAMPLES", header, juce::Justification::centredLeft);
    g.setColour (theme::textDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("Tes sons + des sons gratuits et légaux, au même endroit"),
                header.withTrimmedLeft (250), juce::Justification::centredLeft);
    g.setColour (theme::accent);
    g.fillRect (16, 46, 110, 2);
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (52);
    player.setBounds (area.removeFromBottom (84));
    tabs.setBounds (area);
}

} // namespace rs
