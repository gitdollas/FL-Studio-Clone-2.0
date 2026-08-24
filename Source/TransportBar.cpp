#include "TransportBar.h"
#include "Theme.h"

namespace
{
void styleSmallButton (juce::TextButton& b)
{
    b.setColour (juce::TextButton::buttonColourId, fltheme::sectionHead);
    b.setColour (juce::TextButton::buttonOnColourId, fltheme::selRowBg);
    b.setColour (juce::TextButton::textColourOffId, fltheme::rowText);
    b.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
}
}

TransportBar::TransportBar (Project& projectIn, AudioEngine& engineIn,
                            std::function<void()> onPatternChanged)
    : project (projectIn), engine (engineIn), patternChanged (std::move (onPatternChanged))
{
    addAndMakeVisible (playButton);

    playButton.onClick = [this]
    {
        if (engine.isPlaying())
            engine.stop();
        else
            engine.play();

        refresh();
    };

    addAndMakeVisible (stopButton);

    stopButton.onClick = [this]
    {
        engine.stop();
        refresh();
    };

    addAndMakeVisible (bpmLcd);
    addAndMakeVisible (posLcd);
    addAndMakeVisible (modeTabs);

    styleSmallButton (prevPat);
    styleSmallButton (nextPat);
    styleSmallButton (newPat);

    prevPat.onClick = [this]
    {
        if (project.patterns.empty())
            return;

        project.currentPattern = (project.currentPattern - 1 + (int) project.patterns.size())
                                 % (int) project.patterns.size();
        engine.sync (project);

        if (patternChanged)
            patternChanged();

        refresh();
    };

    nextPat.onClick = [this]
    {
        if (project.patterns.empty())
            return;

        project.currentPattern = (project.currentPattern + 1) % (int) project.patterns.size();
        engine.sync (project);

        if (patternChanged)
            patternChanged();

        refresh();
    };

    newPat.onClick = [this]
    {
        Pattern p;
        p.name = "Pattern " + juce::String (project.patterns.size() + 1);
        project.patterns.push_back (std::move (p));
        project.currentPattern = (int) project.patterns.size() - 1;
        engine.sync (project);

        if (patternChanged)
            patternChanged();

        refresh();
    };

    patLabel.setJustificationType (juce::Justification::centred);
    patLabel.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    patLabel.setColour (juce::Label::textColourId, fltheme::accent);
    patLabel.setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);

    addAndMakeVisible (prevPat);
    addAndMakeVisible (patLabel);
    addAndMakeVisible (nextPat);
    addAndMakeVisible (newPat);

    refresh();
}

void TransportBar::paint (juce::Graphics& g)
{
    g.fillAll (fltheme::panelBg);
    g.setColour (fltheme::windowBg.darker (0.2f));
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
}

void TransportBar::resized()
{
    auto b = getLocalBounds().reduced (8, 6);
    auto left = b.removeFromLeft (110);
    playButton.setBounds (left.removeFromLeft (44).withSizeKeepingCentre (36, 36));
    stopButton.setBounds (left.removeFromLeft (44).withSizeKeepingCentre (32, 32));

    auto mid = b.removeFromLeft (330);
    modeTabs.setBounds (mid.removeFromLeft (86).withSizeKeepingCentre (80, 30));

    auto right = b.removeFromRight (250);
    newPat.setBounds (right.removeFromRight (34).withSizeKeepingCentre (28, 28));
    nextPat.setBounds (right.removeFromRight (34).withSizeKeepingCentre (28, 28));
    patLabel.setBounds (right.removeFromRight (52).withSizeKeepingCentre (46, 30));
    prevPat.setBounds (right.removeFromRight (34).withSizeKeepingCentre (28, 28));
    posLcd.setBounds (right.removeFromRight (74).withSizeKeepingCentre (68, 32));
    bpmLcd.setBounds (right.withSizeKeepingCentre (120, 32));
}

void TransportBar::refresh()
{
    playButton.setToggleState (engine.isPlaying(), juce::dontSendNotification);
    bpmLcd.repaint();
    posLcd.repaint();
    patLabel.setText (juce::String (project.currentPattern + 1).paddedLeft ('0', 2),
                      juce::dontSendNotification);
}

void TransportBar::IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);

    juce::Colour bg = juce::Colours::transparentBlack;

    if (down)
        bg = fltheme::sectionHead.brighter (0.15f);
    else if (over || getToggleState())
        bg = fltheme::sectionHead;

    g.setColour (bg);
    g.fillRoundedRectangle (r, 4.0f);

    juce::Path p;
    auto c = r.getCentre();
    const float s = r.getHeight() * 0.22f;

    if (shape == Shape::play)
    {
        p.addTriangle (c.x - s * 0.8f, c.y - s, c.x - s * 0.8f, c.y + s, c.x + s * 1.2f, c.y);
    }
    else
    {
        p.addRectangle (c.x - s * 0.8f, c.y - s * 0.8f, s * 1.6f, s * 1.6f);
    }

    g.setColour (getToggleState() ? fltheme::accentBright : fltheme::rowText);
    g.fillPath (p);
}

void TransportBar::BpmLcd::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff171310));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (fltheme::windowBg.darker (0.3f));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

    g.setColour (fltheme::accentBright);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(),
                                  getHeight() * 0.55f, juce::Font::bold));
    g.drawText (juce::String (project.bpm, 2), getLocalBounds(),
                juce::Justification::centred);
}

void TransportBar::BpmLcd::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStartBpm == 0.0)
        dragStartBpm = project.bpm;

    const double delta = -(double) e.getDistanceFromDragStartY() * 0.25;
    project.bpm = juce::jlimit (20.0, 990.0, dragStartBpm + delta);
    engine.setBpm (project.bpm);
    repaint();
}

void TransportBar::BpmLcd::mouseUp (const juce::MouseEvent&)
{
    dragStartBpm = 0.0;
}

void TransportBar::BpmLcd::mouseDoubleClick (const juce::MouseEvent&)
{
    dragStartBpm = 0.0;

    auto* aw = new juce::AlertWindow ("Tempo", "Enter BPM:", juce::AlertWindow::NoIcon);
    aw->addTextEditor ("bpm", juce::String (project.bpm, 2));
    aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    aw->enterModalState (true,
        juce::ModalCallbackFunction::create (
            [sp = juce::Component::SafePointer<juce::AlertWindow> (aw), &project = this->project,
             &engine = this->engine] (int res)
            {
                if (res == 1 && sp != nullptr)
                {
                    const double v = sp->getTextEditorContents ("bpm").getDoubleValue();

                    if (v >= 20.0 && v <= 990.0)
                    {
                        project.bpm = v;
                        engine.setBpm (v);
                        sp->repaint();
                    }
                }
            }),
        true);
}

void TransportBar::PosLcd::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff171310));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (fltheme::windowBg.darker (0.3f));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

    int step = engine.currentStep();
    int bar = 1, beat = 1;

    if (step >= 0)
    {
        bar = step / 16 + 1;
        beat = (step % 16) / 4 + 1;
    }

    g.setColour (fltheme::accentBright);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(),
                                  getHeight() * 0.5f, juce::Font::bold));
    g.drawText (juce::String (bar) + ":" + juce::String (beat), getLocalBounds(),
                juce::Justification::centred);
}

void TransportBar::ModeTabs::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    auto half = r.removeFromLeft (r.getWidth() / 2);

    g.setColour (fltheme::windowBg);
    g.fillRoundedRectangle (r.toFloat(), 3.0f);
    g.fillRoundedRectangle (half.toFloat(), 3.0f);
    g.setColour (fltheme::accent);
    g.fillRoundedRectangle (half.toFloat().reduced (1.0f), 3.0f);

    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.setColour (juce::Colours::black);
    g.drawText ("PAT", half, juce::Justification::centred);
    g.setColour (fltheme::dimText);
    g.drawText ("SONG", r, juce::Justification::centred);
}
