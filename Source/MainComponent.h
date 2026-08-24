#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"
#include "AudioEngine.h"
#include "BrowserPanel.h"
#include "ChannelRack.h"
#include "TransportBar.h"

class MainComponent : public juce::Component,
                      public juce::DragAndDropContainer,
                      private juce::MenuBarModel,
                      private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int topLevelMenuIndex, const juce::String&) override;
    void menuItemSelected (int menuItemID, int topLevelMenuIndex) override;
    void timerCallback() override;

    enum MenuIds
    {
        fileExit = 1,
        editUndo = 10,
        editRedo = 11,
        addChannelRack = 20,
        patternsNewPattern = 30,
        viewToggleBrowser = 40,
        optionsAudio = 50,
        helpAbout = 70
    };

    fltheme::LookAndFeel theme;
    Project project;
    AudioEngine engine;
    BrowserPanel browser;
    ChannelRack rack;
    TransportBar transport;
    juce::MenuBarComponent menuBar;
    juce::Label statusBar;
    bool browserVisible = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
