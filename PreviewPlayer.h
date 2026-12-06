#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

namespace rs
{

/**
    Lecteur d'écoute en bas de la fenêtre : forme d'onde cliquable, lecture/arrêt, volume,
    lecture en boucle. Partagé par la bibliothèque et l'onglet Freesound.
*/
class PreviewPlayer final : public juce::Component,
                            private juce::ChangeListener,
                            private juce::Timer
{
public:
    PreviewPlayer (juce::AudioDeviceManager&, juce::AudioFormatManager&);
    ~PreviewPlayer() override;

    void play (const juce::File& file, const juce::String& title);
    void togglePlay();
    void stop();

    bool autoPlay() const { return autoPlayButton.getToggleState(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    juce::Rectangle<int> waveArea() const;

    juce::AudioDeviceManager& deviceManager;
    juce::AudioFormatManager& formats;
    juce::AudioSourcePlayer sourcePlayer;
    juce::AudioTransportSource transport;
    std::unique_ptr<juce::AudioFormatReaderSource> readerSource;
    juce::TimeSliceThread readAhead { "Ryvenway preview" };
    juce::AudioThumbnailCache thumbCache { 64 };
    juce::AudioThumbnail thumbnail { 512, formats, thumbCache };

    juce::TextButton playButton { juce::String::fromUTF8 ("▶") };
    juce::ToggleButton autoPlayButton { juce::String::fromUTF8 ("Écoute auto") }, loopButton { "Boucle" };
    juce::Slider volume { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::String title;
    juce::File currentFile;
};

} // namespace rs
