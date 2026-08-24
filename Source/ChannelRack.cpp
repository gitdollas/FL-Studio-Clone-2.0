#include "ChannelRack.h"
#include "BrowserPanel.h"
#include "Theme.h"

ChannelRack::~ChannelRack() = default;

class ChannelRack::Grid : public juce::Component
{public:
    Grid (ChannelRack& o, int channelIndex) : owner (o), ch (channelIndex) {}

    void paint (juce::Graphics& g) override
    {
        const Pattern& pat = owner.project.current();
        const int steps = pat.numSteps;

        if (steps <= 0 || getWidth() <= 0)
            return;

        const float cw = (float) getWidth() / (float) steps;
        const float h = (float) getHeight();
        const float pad = 2.0f;

        for (int s = 0; s < steps; ++s)
        {
            auto cell = juce::Rectangle<float> ((float) s * cw + pad, pad,
                                                cw - pad * 2.0f, h - pad * 2.0f);
            const bool groupA = ((s / 4) % 2) == 0;
            g.setColour (groupA ? juce::Colour (0xffa02c2c) : juce::Colour (0xff7a2020));
            g.fillRoundedRectangle (cell, 3.0f);

            if (pat.getStep (ch, s))
            {
                g.setColour (juce::Colour (0xffff7a3c));
                g.fillRoundedRectangle (cell.reduced (1.0f), 3.0f);
                g.setColour (juce::Colour (0x80ffc08a));
                g.drawRoundedRectangle (cell.reduced (1.0f), 3.0f, 1.5f);
            }
        }

        if (owner.getPlayColumn() >= 0 && owner.getPlayColumn() < steps)
        {
            auto col = juce::Rectangle<float> ((float) owner.getPlayColumn() * cw, 0.0f, cw, h);
            g.setColour (juce::Colours::white.withAlpha (0.13f));
            g.fillRoundedRectangle (col.reduced (1.0f), 3.0f);
        }

        if (owner.hoverRow == ch)
        {
            g.setColour (fltheme::accent);
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 4.0f, 1.5f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isMiddleButtonDown())
        {
            owner.swapWithBrowser (ch);
            return;
        }

        Pattern& pat = owner.project.current();

        if (pat.numSteps <= 0 || getWidth() <= 0)
            return;

        const int step = juce::jlimit (0, pat.numSteps - 1,
                                       (int) ((float) e.x / ((float) getWidth() / (float) pat.numSteps)));

        if (e.mods.isRightButtonDown())
            pat.setStep (ch, step, false);
        else
            pat.setStep (ch, step, ! pat.getStep (ch, step));

        owner.engine.sync (owner.project);
        repaint();
    }

private:
    ChannelRack& owner;
    int ch;
};

class ChannelRack::NameButton : public juce::Button
{
public:
    NameButton (ChannelRack& o, int channelIndex)
        : juce::Button ("name"), owner (o), ch (channelIndex) {}

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (down ? fltheme::sectionHead.brighter()
                     : over ? fltheme::sectionHead : juce::Colour (0xff3a3a42));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (owner.hoverRow == ch ? fltheme::accent : fltheme::accentDim);
        g.drawRoundedRectangle (r, 3.0f, owner.hoverRow == ch ? 1.5f : 1.0f);

        const auto& channels = owner.project.channels;

        if (ch >= 0 && ch < (int) channels.size())
        {
            g.setColour (channels[(size_t) ch].muted ? fltheme::dimText : fltheme::rowText);
            g.setFont (juce::FontOptions (14.0f));
            g.drawText (channels[(size_t) ch].name, getLocalBounds().reduced (8, 0),
                        juce::Justification::centredLeft, true);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isRightButtonDown())
        {
            owner.showChannelMenu (ch, this);
            return;
        }

        if (e.mods.isMiddleButtonDown())
        {
            owner.swapWithBrowser (ch);
            return;
        }

        juce::Button::mouseDown (e);
    }

    void clicked() override
    {
        if (ch >= 0 && ch < (int) owner.project.channels.size())
            owner.engine.audition (owner.project.channels[(size_t) ch]);
    }

private:
    ChannelRack& owner;
    int ch;
};

ChannelRack::ChannelRack (Project& projectIn, AudioEngine& engineIn,
                          std::function<juce::File()> getBrowserFile,
                          std::function<void (const juce::String&)> statusCb)
    : project (projectIn), engine (engineIn),
      browserFile (std::move (getBrowserFile)), onStatus (std::move (statusCb))
{
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&holder, false);
    viewport.setScrollBarsShown (true, false);

    addChannelBtn.setColour (juce::TextButton::buttonColourId, fltheme::sectionHead);
    addChannelBtn.setColour (juce::TextButton::textColourOffId, fltheme::accent);
    addChannelBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Select audio sample",
                       juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                       "*.wav;*.aif;*.aiff;*.mp3;*.ogg;*.flac");

        chooser->launchAsync (juce::FileBrowserComponent::openMode
                                | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile())
                                      addChannelFromFile (fc.getResult());
                              });
    };

    holder.addAndMakeVisible (addChannelBtn);
}

void ChannelRack::paint (juce::Graphics& g)
{
    g.fillAll (fltheme::windowBg);

    if (project.channels.empty())
    {
        g.setColour (fltheme::dimText.withAlpha (0.45f));
        g.setFont (juce::FontOptions (16.0f));
        g.drawText ("drag samples here from the browser", getLocalBounds(),
                    juce::Justification::centred);
    }

    if (dragOver)
    {
        g.setColour (fltheme::accent);
        g.drawRect (getLocalBounds().reduced (1), 2);
    }
}

void ChannelRack::resized()
{
    viewport.setBounds (getLocalBounds());
}

void ChannelRack::layoutRows()
{
    const int n = (int) grids.size();
    const int width = juce::jmax (viewport.getWidth() - viewport.getScrollBarThickness(),
                                  nameWidth + ledWidth + knobWidth + 320);
    const int height = n * rowHeight + rowHeight;

    holder.setSize (width, height);

    for (int i = 0; i < n; ++i)
    {
        auto row = juce::Rectangle<int> (4, i * rowHeight + 3,
                                         width - 8, rowHeight - 6);
        nameButtons[(size_t) i]->setBounds (row.removeFromLeft (nameWidth).reduced (2, 2));
        muteButtons[(size_t) i]->setBounds (row.removeFromLeft (ledWidth).withSizeKeepingCentre (16, 16));
        knobs[(size_t) i]->setBounds (row.removeFromLeft (knobWidth).reduced (3, 3));
        grids[(size_t) i]->setBounds (row.reduced (4, 0));
    }

    addChannelBtn.setBounds (8, n * rowHeight + 6, 130, 26);
}

void ChannelRack::addChannelFromFile (const juce::File& file)
{
    SampleData data = engine.loadSample (file);

    if (! data.loaded())
    {
        if (onStatus)
            onStatus ("could not load: " + file.getFileName());

        return;
    }

    Channel ch;
    ch.name = file.getFileNameWithoutExtension();
    ch.file = file;
    ch.data = std::move (data);
    project.channels.push_back (std::move (ch));
    engine.sync (project);
    rebuild();

    if (onStatus)
        onStatus ("added channel: " + file.getFileName());
}

void ChannelRack::showChannelMenu (int index, juce::Component* target)
{
    juce::PopupMenu m;
    m.addItem (1, "Audition");
    m.addItem (2, "Rename...");
    m.addSeparator();
    m.addItem (3, "Delete");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target),
                     [this, index] (int result)
                     {
                         if (index < 0 || index >= (int) project.channels.size())
                             return;

                         auto& ch = project.channels[(size_t) index];

                         if (result == 1)
                         {
                             engine.audition (ch);
                         }
                         else if (result == 2)
                         {
                             auto* aw = new juce::AlertWindow ("Rename channel", "New name:",
                                                               juce::AlertWindow::NoIcon);
                             aw->addTextEditor ("name", ch.name);
                             aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
                             aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                             aw->enterModalState (true,
                                 juce::ModalCallbackFunction::create (
                                     [sp = juce::Component::SafePointer<juce::AlertWindow> (aw),
                                     &project = this->project, &engine = this->engine,
                                     rackSafe = juce::Component::SafePointer<ChannelRack> (this),
                                     index] (int res)
                                     {
                                         if (res == 1 && sp != nullptr && rackSafe != nullptr
                                             && index < (int) project.channels.size())
                                         {
                                             auto newName = sp->getTextEditorContents ("name").trim();

                                             if (newName.isNotEmpty())
                                             {
                                                 project.channels[(size_t) index].name = newName;
                                                 rackSafe->rebuild();
                                             }
                                         }
                                     }),
                                 true);
                         }
                         else if (result == 3)
                         {
                             project.removeChannel (index);
                             engine.sync (project);
                             rebuild();
                         }
                     });
}

void ChannelRack::rebuild()
{
    grids.clear();
    nameButtons.clear();
    muteButtons.clear();
    knobs.clear();

    for (size_t i = 0; i < project.channels.size(); ++i)
    {
        auto idx = (int) i;

        auto grid = std::make_unique<Grid> (*this, idx);
        holder.addAndMakeVisible (*grid);
        grids.push_back (std::move (grid));

        auto nb = std::make_unique<NameButton> (*this, idx);
        holder.addAndMakeVisible (*nb);
        nameButtons.push_back (std::move (nb));

        auto mute = std::make_unique<juce::ShapeButton> ("mute",
                        juce::Colour (0xff35353d), juce::Colour (0xff44444e),
                        juce::Colour (0xff50505c));
        juce::Path circle;
        circle.addEllipse (0.0f, 0.0f, 12.0f, 12.0f);
        mute->setShape (circle, false, true, false);
        mute->setClickingTogglesState (true);
        mute->setOnColours (juce::Colour (0xff37d67a), juce::Colour (0xff49e88c),
                            juce::Colour (0xff5cf29d));
        mute->setToggleState (! project.channels[i].muted, juce::dontSendNotification);

        auto* mutePtr = mute.get();
        mute->onClick = [this, idx, mutePtr]
        {
            project.channels[(size_t) idx].muted = ! mutePtr->getToggleState();
            engine.sync (project);
        };

        holder.addAndMakeVisible (*mute);
        muteButtons.push_back (std::move (mute));

        auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag,
                                                    juce::Slider::NoTextBox);
        knob->setRange (0.0, 1.5);
        knob->setValue (project.channels[i].volume, juce::dontSendNotification);
        knob->setColour (juce::Slider::rotarySliderFillColourId, fltheme::accent);
        knob->setColour (juce::Slider::rotarySliderOutlineColourId, fltheme::sectionHead.brighter());
        knob->setPopupDisplayEnabled (true, false, this);

        auto* knobPtr = knob.get();
        knob->onValueChange = [this, idx, knobPtr]
        {
            project.channels[(size_t) idx].volume = (float) knobPtr->getValue();
            engine.sync (project);
        };

        holder.addAndMakeVisible (*knob);
        knobs.push_back (std::move (knob));
    }

    layoutRows();
    repaint();
}

void ChannelRack::setPlayColumn (int step)
{
    playStep = step;
}

void ChannelRack::refreshPlayingHighlight()
{
    for (auto& g : grids)
        g->repaint();
}

void ChannelRack::setHoverRow (int row)
{
    if (hoverRow != row)
    {
        hoverRow = row;
        repaintRows();
    }
}

void ChannelRack::repaintRows()
{
    for (auto& g : grids)
        g->repaint();

    for (auto& n : nameButtons)
        n->repaint();
}

int ChannelRack::rowAtPoint (juce::Point<int> p) const
{
    auto hp = holder.getLocalPoint (this, p);
    const int idx = (int) std::floor ((float) hp.y / (float) rowHeight);

    if (idx < 0 || idx >= (int) grids.size())
        return -1;

    return idx;
}

void ChannelRack::applyDrop (const juce::StringArray& paths, juce::Point<int> localPos)
{
    juce::StringArray valid;

    for (const auto& p : paths)
    {
        juce::File f (p);

        if (f.existsAsFile() && BrowserFileFilter::extensionOf (f))
            valid.add (p);
    }

    if (valid.isEmpty())
    {
        if (onStatus && ! paths.isEmpty())
            onStatus ("drop contained no usable audio files");

        setHoverRow (-1);
        return;
    }

    const int target = rowAtPoint (localPos);

    if (target >= 0 && valid.size() == 1)
        replaceChannel (target, juce::File (valid[0]));
    else
        for (const auto& v : valid)
            addChannelFromFile (juce::File (v));

    setHoverRow (-1);
}

void ChannelRack::swapWithBrowser (int index)
{
    if (index < 0 || index >= (int) project.channels.size())
        return;

    auto f = browserFile ? browserFile() : juce::File();

    if (! f.existsAsFile() || ! BrowserFileFilter::extensionOf (f))
    {
        if (onStatus)
            onStatus ("no browser file selected");

        return;
    }

    replaceChannel (index, f);
}

void ChannelRack::replaceChannel (int index, const juce::File& file)
{
    if (index < 0 || index >= (int) project.channels.size())
        return;

    SampleData data = engine.loadSample (file);

    if (! data.loaded())
    {
        if (onStatus)
            onStatus ("could not load: " + file.getFileName());

        return;
    }

    auto& ch = project.channels[(size_t) index];
    ch.file = file;
    ch.name = file.getFileNameWithoutExtension();
    ch.data = std::move (data);
    engine.sync (project);
    rebuild();

    if (onStatus)
        onStatus ("replaced channel: " + file.getFileName());
}

bool ChannelRack::isInterestedInDragSource (const SourceDetails& dragSourceDetails)
{
    return dragSourceDetails.description == "flclone-browser-file";
}

void ChannelRack::itemDropped (const SourceDetails& dragSourceDetails)
{
    dragOver = false;

    auto f = browserFile ? browserFile() : juce::File();
    applyDrop (juce::StringArray (f.getFullPathName()), dragSourceDetails.localPosition);
}

void ChannelRack::itemDragEnter (const SourceDetails&)
{
    dragOver = true;
}

void ChannelRack::itemDragMove (const SourceDetails& dragSourceDetails)
{
    setHoverRow (rowAtPoint (dragSourceDetails.localPosition));
}

void ChannelRack::itemDragExit (const SourceDetails&)
{
    dragOver = false;
    setHoverRow (-1);
}

bool ChannelRack::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (BrowserFileFilter::extensionOf (juce::File (f)))
            return true;

    return false;
}

void ChannelRack::filesDropped (const juce::StringArray& files, int x, int y)
{
    applyDrop (files, { x, y });
}

void ChannelRack::fileDragEnter (const juce::StringArray&, int x, int y)
{
    dragOver = true;
    setHoverRow (rowAtPoint ({ x, y }));
}

void ChannelRack::fileDragMove (const juce::StringArray&, int x, int y)
{
    setHoverRow (rowAtPoint ({ x, y }));
}

void ChannelRack::fileDragExit (const juce::StringArray&)
{
    dragOver = false;
    setHoverRow (-1);
}
