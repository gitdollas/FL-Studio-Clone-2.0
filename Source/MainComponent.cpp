#include "MainComponent.h"
#include "ProjectIO.h"

MainComponent::MainComponent()
    : browser (engine, [this] (const juce::String& s) { statusBar.setText (s, juce::dontSendNotification); }),
      rack (project, engine,
            [this] { return browser.getSelectedFile(); },
            [this] (const juce::String& s) { statusBar.setText (s, juce::dontSendNotification); },
            [this] (int ch) { openPianoRoll (ch); }),
      transport (project, engine,
                 [this]
                 {
                     rack.rebuild();

                     if (pianoRoll != nullptr && rollChannel >= 0)
                         pianoRoll->setChannel (rollChannel);
                 },
                 [this] (int m) { setPlayMode (m); }),
      playlist (project, engine,
                [this] { rack.rebuild(); transport.refresh(); },
                [this] (const juce::String& s) { statusBar.setText (s, juce::dontSendNotification); })
{
    setLookAndFeel (&theme);

    addAndMakeVisible (menuBar);
    menuBar.setModel (this);

    addAndMakeVisible (transport);
    addAndMakeVisible (browser);
    addAndMakeVisible (rack);
    addAndMakeVisible (playlist);

    statusBar.setText ("Ready", juce::dontSendNotification);
    statusBar.setColour (juce::Label::textColourId, fltheme::dimText);
    statusBar.setJustificationType (juce::Justification::centredRight);
    statusBar.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (statusBar);

    auto err = engine.init();

    if (! err.isEmpty())
        statusBar.setText ("Audio init failed: " + err, juce::dontSendNotification);

    engine.setBpm (project.bpm);
    engine.sync (project);
    rack.rebuild();

    startTimerHz (30);
    setSize (1280, 800);
}

MainComponent::~MainComponent()
{
    stopTimer();
    menuBar.setModel (nullptr);
    setLookAndFeel (nullptr);
}

void MainComponent::resized()
{
    auto b = getLocalBounds();

    statusBar.setBounds (b.removeFromBottom (22));
    menuBar.setBounds (b.removeFromTop (26));
    transport.setBounds (b.removeFromTop (52));

    if (browserVisible)
    {
        browser.setVisible (true);
        browser.setBounds (b.removeFromLeft (280));
    }
    else
    {
        browser.setVisible (false);
    }

    const bool rollOpen = pianoRoll != nullptr && rollChannel >= 0;

    if (project.playMode == 1)
    {
        const int topH = juce::jlimit (180,
                                       juce::jmax (180, b.getHeight() - 140),
                                       (int) ((float) b.getHeight() * 0.55f));
        playlist.setVisible (true);
        playlist.setBounds (b.removeFromTop (topH));

        if (rollOpen)
        {
            rack.setVisible (false);
            pianoRoll->setBounds (b);
        }
        else
        {
            rack.setVisible (true);
            rack.setBounds (b);
        }
    }
    else
    {
        playlist.setVisible (false);

        if (rollOpen)
        {
            rack.setVisible (false);
            pianoRoll->setBounds (b);
        }
        else
        {
            rack.setVisible (true);
            rack.setBounds (b);
        }
    }
}

void MainComponent::openPianoRoll (int channelIndex)
{
    if (channelIndex < 0 || channelIndex >= (int) project.channels.size())
        return;

    if (pianoRoll == nullptr)
    {
        pianoRoll = std::make_unique<PianoRoll> (
            project, engine,
            [this] { closePianoRoll(); },
            [this] (const juce::String& s) { statusBar.setText (s, juce::dontSendNotification); });
        addAndMakeVisible (*pianoRoll);
    }

    rollChannel = channelIndex;
    pianoRoll->setVisible (true);
    pianoRoll->setChannel (channelIndex);
    resized();

    if (! engine.isPlaying())
    {
        const int step = engine.currentStep();
        pianoRoll->setPlayColumn (step >= 0 ? step : -1);
    }

    statusBar.setText ("piano roll: " + project.channels[(size_t) channelIndex].name,
                       juce::dontSendNotification);
}

void MainComponent::closePianoRoll()
{
    rollChannel = -1;

    if (pianoRoll != nullptr)
        pianoRoll->setVisible (false);

    resized();
    statusBar.setText ("Ready", juce::dontSendNotification);
}

void MainComponent::newProject()
{
    const bool hasContent = ! project.channels.empty()
                            || project.patterns.size() > 1
                            || ! project.playlist.clips.empty();

    auto doReset = [this]
    {
        project = Project();
        currentProjectFile = juce::File();
        applyProjectToUi();

        if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
            w->setName ("FL Studio Clone");

        statusBar.setText ("New project", juce::dontSendNotification);
    };

    if (! hasContent)
    {
        doReset();
        return;
    }

    auto* aw = new juce::AlertWindow ("New project",
                                      "Discard the current project?", juce::AlertWindow::NoIcon);
    aw->addButton ("Discard", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    aw->enterModalState (true,
        juce::ModalCallbackFunction::create (
            [sp = juce::Component::SafePointer<juce::AlertWindow> (aw), doReset] (int res)
            {
                if (res == 1 && sp != nullptr)
                    doReset();
            }),
        true);
}

void MainComponent::openProject()
{
    auto startDir = currentProjectFile.existsAsFile()
                        ? currentProjectFile.getParentDirectory()
                        : juce::File::getSpecialLocation (juce::File::userHomeDirectory);

    projectChooser = std::make_unique<juce::FileChooser> ("Open project", startDir, "*.flclone");
    projectChooser->launchAsync (juce::FileBrowserComponent::openMode
                                   | juce::FileBrowserComponent::canSelectFiles,
                                 [this] (const juce::FileChooser& fc)
                                 {
                                     auto f = fc.getResult();

                                     if (! f.existsAsFile())
                                         return;

                                     auto res = ProjectIO::loadProject (project, engine, f);

                                     if (res.error.isNotEmpty())
                                     {
                                         statusBar.setText (res.error, juce::dontSendNotification);
                                         return;
                                     }

                                     currentProjectFile = f;
                                     applyProjectToUi();
                                     statusBar.setText (res.warning.isEmpty()
                                                            ? "opened: " + f.getFileName()
                                                            : "opened: " + f.getFileName()
                                                                  + "  (" + res.warning + ")",
                                                        juce::dontSendNotification);
                                 });
}

void MainComponent::doSaveProject (bool forceDialog)
{
    if (! forceDialog && currentProjectFile.existsAsFile())
    {
        auto res = ProjectIO::saveProject (project, currentProjectFile);
        statusBar.setText (res.error.isEmpty() ? "saved: " + currentProjectFile.getFileName()
                                               : res.error,
                           juce::dontSendNotification);
        return;
    }

    auto startFile = currentProjectFile.existsAsFile()
                         ? currentProjectFile
                         : juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                               .getChildFile ("untitled.flclone");

    projectChooser = std::make_unique<juce::FileChooser> ("Save project", startFile, "*.flclone");
    projectChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                   | juce::FileBrowserComponent::canSelectFiles,
                                 [this] (const juce::FileChooser& fc)
                                 {
                                     auto f = fc.getResult();

                                     if (f.getFileName().isEmpty())
                                         return;

                                     if (! f.hasFileExtension (".flclone"))
                                         f = f.withFileExtension ("flclone");

                                     auto res = ProjectIO::saveProject (project, f);

                                     if (res.error.isNotEmpty())
                                     {
                                         statusBar.setText (res.error, juce::dontSendNotification);
                                         return;
                                     }

                                     currentProjectFile = f;
                                     updateWindowTitle();
                                     statusBar.setText ("saved: " + f.getFileName(),
                                                        juce::dontSendNotification);
                                 });
}

void MainComponent::applyProjectToUi()
{
    engine.stopPreview();
    engine.stop();
    closePianoRoll();
    engine.setBpm (project.bpm);
    engine.sync (project);
    transport.setPlayModeDisplay (project.playMode);
    transport.refresh();
    rack.rebuild();
    playlist.resetForProject();
    updateWindowTitle();
    resized();
}

void MainComponent::updateWindowTitle()
{
    if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
    {
        auto name = juce::String ("FL Studio Clone");

        if (currentProjectFile.existsAsFile())
            name += " - " + currentProjectFile.getFileName();

        w->setName (name);
    }
}

void MainComponent::setPlayMode (int m)
{
    m = juce::jlimit (0, 1, m);

    if (m == project.playMode)
        return;

    project.playMode = m;
    engine.sync (project);
    transport.setPlayModeDisplay (m);
    transport.refresh();
    resized();
    statusBar.setText (m == 1 ? "SONG mode" : "PATTERN mode", juce::dontSendNotification);
}

int MainComponent::rackStepForSong (int globalStep) const
{
    if (globalStep < 0 || project.currentPattern < 0
        || project.currentPattern >= (int) project.patterns.size())
        return -1;

    for (const auto& c : project.playlist.clips)
    {
        if (c.patternIndex != project.currentPattern)
            continue;

        const int start = c.bar * 16;
        const int len = project.patterns[(size_t) c.patternIndex].numSteps;

        if (globalStep >= start && globalStep < start + len)
            return (globalStep - start) % len;
    }

    return -1;
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    if (key.getModifiers().isCommandDown())
    {
        switch (key.getKeyCode())
        {
            case 'n':
            case 'N':
                newProject();
                return true;

            case 'o':
            case 'O':
                openProject();
                return true;

            case 's':
            case 'S':
                doSaveProject (false);
                return true;

            default:
                break;
        }
    }

    if (key == juce::KeyPress::escapeKey)
    {
        engine.stopPreview();

        if (pianoRoll != nullptr && rollChannel >= 0)
        {
            closePianoRoll();
            return true;
        }

        engine.stop();
        transport.refresh();
        statusBar.setText ("Ready", juce::dontSendNotification);
        return true;
    }

    if (key == juce::KeyPress::spaceKey)
    {
        if (engine.isPlaying())
            engine.stop();
        else
            engine.play();

        transport.refresh();
        return true;
    }

    return false;
}

void MainComponent::timerCallback()
{
    static int lastStep = -1;

    const int step = engine.currentStep();

    if (step != lastStep)
    {
        lastStep = step;

        if (project.playMode == 1)
        {
            playlist.setPlayBar (step >= 0 ? step / 16 : -1);
            rack.setPlayColumn (rackStepForSong (step));

            if (pianoRoll != nullptr && rollChannel >= 0)
                pianoRoll->setPlayColumn (rackStepForSong (step));
        }
        else
        {
            playlist.setPlayBar (-1);
            rack.setPlayColumn (step);

            if (pianoRoll != nullptr && rollChannel >= 0)
                pianoRoll->setPlayColumn (step < project.current().numSteps ? step : -1);
        }

        rack.refreshPlayingHighlight();
    }

    transport.refresh();
}

juce::StringArray MainComponent::getMenuBarNames()
{
    return { "FILE", "EDIT", "ADD", "PATTERNS", "VIEW", "OPTIONS", "TOOLS", "HELP" };
}

juce::PopupMenu MainComponent::getMenuForIndex (int index, const juce::String&)
{
    juce::PopupMenu m;

    switch (index)
    {
        case 0:
            m.addItem (fileNew, "New project");
            m.addItem (fileOpen, "Open project...");
            m.addItem (fileSave, "Save project");
            m.addSeparator();
            m.addItem (fileExit, "Exit");
            break;

        case 1:
            m.addItem (editUndo, "Undo", false, false);
            m.addItem (editRedo, "Redo", false, false);
            break;

        case 2:
            m.addItem ("Channel rack", false, false, {});
            m.addItem ("Plugin picker", false, false, {});
            break;

        case 3:
            m.addItem (patternsNewPattern, "New pattern");
            break;

        case 4:
            m.addItem (viewToggleBrowser, "Browser", true, browserVisible);
            break;

        case 5:
            m.addItem (optionsAudio, "Audio settings...");
            break;

        case 6:
            m.addItem ("MIDI settings", false, false, {});
            break;

        case 7:
            m.addItem (helpAbout, "About");
            break;
    }

    return m;
}

void MainComponent::menuItemSelected (int id, int)
{
    switch (id)
    {
        case fileNew:
            newProject();
            break;

        case fileOpen:
            openProject();
            break;

        case fileSave:
            doSaveProject (false);
            break;

        case fileExit:
            juce::JUCEApplicationBase::quit();
            break;

        case patternsNewPattern:
        {
            Pattern p;
            p.name = "Pattern " + juce::String (project.patterns.size() + 1);
            project.patterns.push_back (std::move (p));
            project.currentPattern = (int) project.patterns.size() - 1;
            engine.sync (project);
            rack.rebuild();
            transport.refresh();
            break;
        }

        case viewToggleBrowser:
            browserVisible = ! browserVisible;
            resized();
            break;

        case optionsAudio:
        {
            juce::DialogWindow::LaunchOptions o;
            o.content.setOwned (new juce::AudioDeviceSelectorComponent (
                engine.getDeviceManager(), 0, 0, 2, 2, false, false, true, true));
            o.content->setSize (640, 420);
            o.dialogTitle = "Audio settings";
            o.dialogBackgroundColour = fltheme::panelBg;
            o.escapeKeyTriggersCloseButton = true;
            o.useNativeTitleBar = false;
            o.resizable = true;
            o.launchAsync();
            break;
        }

        case helpAbout:
            juce::AlertWindow::showAsync (
                juce::MessageBoxOptions()
                    .withTitle ("About")
                    .withMessage (juce::String (JUCE_APPLICATION_NAME_STRING)
                                  + " v" + JUCE_APPLICATION_VERSION_STRING
                                  + "\nAn FL Studio style DAW built with JUCE.")
                    .withButton ("OK"),
                nullptr);
            break;

        default:
            break;
    }
}
