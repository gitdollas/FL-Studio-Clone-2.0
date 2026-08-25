#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"
#include "AudioEngine.h"
#include "BrowserPanel.h"
#include "ChannelRack.h"
#include "Model.h"
#include "PianoRoll.h"
#include "PlaylistPanel.h"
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

    void setPlayMode (int m);
    int rackStepForSong (int globalStep) const;

    void openPianoRoll (int channelIndex);
    void closePianoRoll();

    void newProject();
    void openProject();
    void doSaveProject (bool forceDialog);
    void applyProjectToUi();
    void updateWindowTitle();

    enum MenuIds
    {
        fileNew = 2,
        fileOpen = 3,
        fileSave = 4,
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
    PlaylistPanel playlist;
    std::unique_ptr<PianoRoll> pianoRoll;
    int rollChannel = -1;

    juce::File currentProjectFile;
    std::unique_ptr<juce::FileChooser> projectChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
