#include <juce_gui_extra/juce_gui_extra.h>
#include "ControlPanel.h"

class RecorderApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "WaveViz Recorder"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override
    {
        mainWindow = std::make_unique<MainWindow>();
    }

    void shutdown() override
    {
        mainWindow.reset();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

private:
    class MainWindow : public juce::DocumentWindow
    {
    public:
        MainWindow()
            : DocumentWindow ("WaveViz Recorder", juce::Colour (0xff141019), DocumentWindow::minimiseButton | DocumentWindow::closeButton)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new ControlPanel(), true);
            setResizable (false, false);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        void closeButtonPressed() override
        {
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }

    private:
        juce::TooltipWindow tooltips { this, 500 };
    };

    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION (RecorderApplication)
