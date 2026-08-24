#include "MainComponent.h"

MainComponent::MainComponent()
    : browser (engine, [this] (const juce::String& s) { statusBar.setText (s, juce::dontSendNotification); }),
      rack (project, engine,
            [this] { return browser.getSelectedFile(); },
            [this] (const juce::String& s) { statusBar.setText (s, juce::dontSendNotification); }),
      transport (project, engine, [this] { rack.rebuild(); })
{
    setLookAndFeel (&theme);

    addAndMakeVisible (menuBar);
    menuBar.setModel (this);

    addAndMakeVisible (transport);
    addAndMakeVisible (browser);
    addAndMakeVisible (rack);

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
        rack.setBounds (b);
    }
    else
    {
        browser.setVisible (false);
        rack.setBounds (b);
    }
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        engine.stopPreview();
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
        rack.setPlayColumn (step);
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
            m.addItem ("New project", false, false, {});
            m.addItem ("Open project...", false, false, {});
            m.addItem ("Save project", false, false, {});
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
