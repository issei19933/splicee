#include "MainComponent.h"

class RyvenwaySamplesApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "Ryvenway Samples"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override
    {
        window = std::make_unique<MainWindow>();
    }

    void shutdown() override
    {
        window.reset();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

private:
    class MainWindow final : public juce::DocumentWindow
    {
    public:
        MainWindow()
            : DocumentWindow ("Ryvenway Samples", juce::Colour (0xff141417), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new rs::MainComponent(), true);
            setResizable (true, true);
            setResizeLimits (980, 620, 4000, 3000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        void closeButtonPressed() override
        {
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }
    };

    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (RyvenwaySamplesApplication)
