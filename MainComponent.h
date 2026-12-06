#pragma once

#include "Panels.h"
#include "Theme.h"

namespace rs
{

/** Fenêtre principale : 3 onglets et le lecteur en bas. Gère le glisser-déposer vers Cubase. */
class MainComponent final : public juce::Component,
                            public juce::DragAndDropContainer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Appelé par JUCE quand un glisser sort de la fenêtre : on le transforme en vrais fichiers. */
    bool shouldDropFilesWhenDraggedExternally (const juce::DragAndDropTarget::SourceDetails&,
                                                juce::StringArray& files, bool& canMoveFiles) override;

private:
    static juce::PropertiesFile::Options settingsOptions();

    theme::LookAndFeel lookAndFeel;
    juce::PropertiesFile settings { settingsOptions() };
    juce::AudioDeviceManager deviceManager;
    juce::AudioFormatManager formats;
    SampleIndex index;
    FreesoundClient freesound;
    PreviewPlayer player { deviceManager, formats };
    AppContext context { index, freesound, player, settings, deviceManager };

    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    std::unique_ptr<LibraryPanel> library;
    std::unique_ptr<FreesoundPanel> freesoundPanel;
    std::unique_ptr<SettingsPanel> settingsPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

} // namespace rs
