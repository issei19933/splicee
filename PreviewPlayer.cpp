#include "PreviewPlayer.h"
#include "Theme.h"

namespace rs
{

PreviewPlayer::PreviewPlayer (juce::AudioDeviceManager& dm, juce::AudioFormatManager& fm)
    : deviceManager (dm), formats (fm)
{
    readAhead.startThread (juce::Thread::Priority::normal);
    sourcePlayer.setSource (&transport);
    deviceManager.addAudioCallback (&sourcePlayer);
    thumbnail.addChangeListener (this);
    transport.addChangeListener (this);

    playButton.onClick = [this] { togglePlay(); };
    autoPlayButton.setToggleState (true, juce::dontSendNotification);
    loopButton.onClick = [this] { if (readerSource) readerSource->setLooping (loopButton.getToggleState()); };

    volume.setRange (0.0, 1.0);
    volume.setValue (0.8);
    volume.onValueChange = [this] { transport.setGain ((float) (volume.getValue() * volume.getValue())); };
    transport.setGain (0.64f);

    for (auto* c : std::initializer_list<juce::Component*> { &playButton, &autoPlayButton, &loopButton, &volume })
        addAndMakeVisible (c);

    startTimerHz (30);
}

PreviewPlayer::~PreviewPlayer()
{
    stopTimer();
    transport.setSource (nullptr);
    sourcePlayer.setSource (nullptr);
    deviceManager.removeAudioCallback (&sourcePlayer);
}

void PreviewPlayer::play (const juce::File& file, const juce::String& newTitle)
{
    transport.stop();
    transport.setSource (nullptr);
    readerSource.reset();

    currentFile = file;
    title = newTitle;
    thumbnail.clear();

    if (auto* reader = formats.createReaderFor (file))
    {
        const double rate = reader->sampleRate;
        readerSource = std::make_unique<juce::AudioFormatReaderSource> (reader, true);
        readerSource->setLooping (loopButton.getToggleState());
        transport.setSource (readerSource.get(), 32768, &readAhead, rate);
        thumbnail.setSource (new juce::FileInputSource (file));
        transport.setPosition (0.0);
        transport.start();
    }
    else
    {
        title = juce::String::fromUTF8 ("Format illisible : ") + file.getFileName();
    }
    repaint();
}

void PreviewPlayer::togglePlay()
{
    if (readerSource == nullptr)
        return;
    if (transport.isPlaying())
        transport.stop();
    else
    {
        if (transport.getCurrentPosition() >= transport.getLengthInSeconds() - 0.01)
            transport.setPosition (0.0);
        transport.start();
    }
}

void PreviewPlayer::stop()
{
    transport.stop();
}

void PreviewPlayer::changeListenerCallback (juce::ChangeBroadcaster*)
{
    playButton.setButtonText (transport.isPlaying() ? juce::String::fromUTF8 ("■") : juce::String::fromUTF8 ("▶"));
    repaint();
}

void PreviewPlayer::timerCallback()
{
    if (transport.isPlaying())
        repaint (waveArea());
}

juce::Rectangle<int> PreviewPlayer::waveArea() const
{
    return getLocalBounds().reduced (10, 8).withTrimmedLeft (56).withTrimmedRight (300).withTrimmedTop (18);
}

void PreviewPlayer::mouseDown (const juce::MouseEvent& e)
{
    const auto area = waveArea();
    if (area.contains (e.getPosition()) && readerSource != nullptr)
    {
        transport.setPosition (transport.getLengthInSeconds() * (e.x - area.getX()) / (double) area.getWidth());
        if (! transport.isPlaying())
            transport.start();
    }
}

void PreviewPlayer::mouseDrag (const juce::MouseEvent& e)
{
    mouseDown (e);
}

void PreviewPlayer::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);
    g.setColour (theme::edge);
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());

    auto area = waveArea();
    g.setColour (theme::textDim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (title.isEmpty() ? juce::String::fromUTF8 ("Sélectionne un son pour l'écouter") : title,
                area.getX(), area.getY() - 18, area.getWidth(), 16, juce::Justification::centredLeft, true);

    g.setColour (theme::panelLight);
    g.fillRoundedRectangle (area.toFloat(), 4.0f);

    if (thumbnail.getTotalLength() > 0.0)
    {
        g.setColour (theme::accent.withAlpha (0.85f));
        thumbnail.drawChannels (g, area.reduced (2), 0.0, thumbnail.getTotalLength(), 1.0f);

        const double len = transport.getLengthInSeconds();
        if (len > 0.0)
        {
            const float x = (float) area.getX() + (float) area.getWidth() * (float) (transport.getCurrentPosition() / len);
            g.setColour (theme::text);
            g.drawLine (x, (float) area.getY(), x, (float) area.getBottom(), 1.5f);
        }
    }
}

void PreviewPlayer::resized()
{
    auto area = getLocalBounds().reduced (10, 8);
    playButton.setBounds (area.removeFromLeft (46).withSizeKeepingCentre (46, 36));
    auto right = area.removeFromRight (290);
    volume.setBounds (right.removeFromRight (110).withSizeKeepingCentre (110, 24));
    right.removeFromRight (6);
    loopButton.setBounds (right.removeFromRight (76).withSizeKeepingCentre (76, 24));
    autoPlayButton.setBounds (right.removeFromRight (100).withSizeKeepingCentre (100, 24));
}

} // namespace rs
