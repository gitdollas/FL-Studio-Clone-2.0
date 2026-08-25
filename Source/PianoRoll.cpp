#include "PianoRoll.h"
#include "Theme.h"

namespace
{
constexpr int topPitch = 36;
constexpr int bottomPitch = -36;
constexpr int numPitchRows = topPitch - bottomPitch + 1;
constexpr int cellW = 26;
constexpr int rowH = 14;

juce::String noteNameForOffset (int offset)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F",
                                   "F#", "G", "G#", "A", "A#", "B" };
    const int midi = Pattern::rootNote + offset;
    return names[((midi % 12) + 12) % 12] + juce::String (midi / 12 - 1);
}

bool isBlackKeyRow (int offset)
{
    const int pc = ((Pattern::rootNote + offset) % 12 + 12) % 12;
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}
}

//==============================================================================
class PianoRoll::RollGrid : public juce::Component
{
public:
    RollGrid (PianoRoll& p) : owner (p) {}

    int contentWidth() const
    {
        const Pattern& pat = owner.project.current();
        return juce::jmax (16, pat.numSteps) * cellW;
    }

    int contentHeight() const { return numPitchRows * rowH; }

    void paint (juce::Graphics& g) override
    {
        const Pattern& pat = owner.project.current();

        g.fillAll (fltheme::windowBg);

        for (int r = 0; r < numPitchRows; ++r)
        {
            const int pitch = topPitch - r;
            auto rowRect = juce::Rectangle<float> (0.0f, (float) (r * rowH),
                                                   (float) getWidth(), (float) rowH);
            g.setColour (isBlackKeyRow (pitch) ? juce::Colour (0xff26262d)
                                               : juce::Colour (0xff2f2f38));
            g.fillRect (rowRect);

            if (((pitch % 12) + 12) % 12 == 0)
            {
                g.setColour (juce::Colours::white.withAlpha (0.10f));
                g.fillRect (rowRect.withHeight (1.0f));
            }
        }

        const int steps = juce::jmax (16, pat.numSteps);

        for (int s = 0; s <= steps; ++s)
        {
            const bool barLine = s % 16 == 0;
            const bool beatLine = s % 4 == 0;
            g.setColour (barLine ? juce::Colour (0xff222229)
                         : beatLine ? juce::Colour (0xff1e1e25)
                                    : juce::Colour (0xff1b1b21));
            g.fillRect (s * cellW, 0, 1, getHeight());
        }

        if (playStep >= 0 && playStep < steps)
        {
            g.setColour (fltheme::accentBright.withAlpha (0.85f));
            g.fillRect (playStep * cellW + cellW / 2 - 1, 0, 2, getHeight());
        }

        auto it = pat.channelNotes.find (owner.channel);

        if (it != pat.channelNotes.end())
            for (auto& [step, pitches] : it->second)
                for (int p : pitches)
                {
                    const int r = topPitch - p;

                    if (r < 0 || r >= numPitchRows)
                        continue;

                    auto cell = juce::Rectangle<float> ((float) (step * cellW) + 2.0f,
                                                        (float) (r * rowH) + 1.0f,
                                                        (float) cellW - 4.0f,
                                                        (float) rowH - 2.0f);
                    g.setColour (fltheme::accentBright);
                    g.fillRoundedRectangle (cell, 2.5f);
                    g.setColour (juce::Colours::white.withAlpha (0.65f));
                    g.drawRoundedRectangle (cell.reduced (0.5f), 2.5f, 1.0f);
                }
    }

    struct CellHit { int step = -1; int pitch = 0; };

    CellHit cellAt (juce::Point<int> p) const
    {
        CellHit c;
        c.step = p.x / cellW;
        c.pitch = topPitch - (p.y / rowH);
        return c;
    }

    bool noteExistsAt (const CellHit& c) const
    {
        const Pattern& pat = owner.project.current();

        if (auto* ps = pat.pitchesAt (owner.channel, c.step))
            return std::find (ps->begin(), ps->end(), c.pitch) != ps->end();

        return false;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        Pattern& pat = owner.project.current();
        auto c = cellAt (e.getPosition());

        if (c.step < 0 || c.step >= pat.numSteps || c.pitch < bottomPitch || c.pitch > topPitch)
            return;

        if (e.mods.isRightButtonDown())
        {
            if (! pat.removeNote (owner.channel, c.step, c.pitch))
                pat.clearStep (owner.channel, c.step);

            owner.engine.sync (owner.project);
            repaint();
            return;
        }

        if (e.mods.isLeftButtonDown())
        {
            if (noteExistsAt (c))
            {
                dragFromStep = c.step;
                dragPitch = c.pitch;
                dragging = true;
            }
            else
            {
                pat.addNote (owner.channel, c.step, c.pitch);
                owner.engine.sync (owner.project);
                repaint();
            }
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging)
            return;

        Pattern& pat = owner.project.current();
        auto c = cellAt (e.getPosition());

        if (c.step >= 0 && c.step < pat.numSteps && c.step != dragFromStep)
        {
            pat.moveNote (owner.channel, dragFromStep, dragPitch, c.step);
            dragFromStep = c.step;
            owner.engine.sync (owner.project);
            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        dragging = false;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        Pattern& pat = owner.project.current();
        auto c = cellAt (e.getPosition());

        if (c.step >= 0 && c.step < pat.numSteps && noteExistsAt (c))
        {
            pat.removeNote (owner.channel, c.step, c.pitch);
            owner.engine.sync (owner.project);
            repaint();
        }
    }

    int playStep = -1;

private:
    PianoRoll& owner;
    bool dragging = false;
    int dragFromStep = -1;
    int dragPitch = 0;
};

//==============================================================================
class PianoRoll::KeyStrip : public juce::Component
{
public:
    explicit KeyStrip (PianoRoll& p) : owner (p) {}

    void paint (juce::Graphics& g) override
    {
        const int viewY = owner.viewport.getViewPositionY();
        g.fillAll (fltheme::sectionHead);

        for (int r = 0; r < numPitchRows; ++r)
        {
            const int y = r * rowH - viewY;

            if (y + rowH < 0 || y > getHeight())
                continue;

            const int pitch = topPitch - r;
            g.setColour (isBlackKeyRow (pitch) ? juce::Colour (0xff22222a)
                                               : juce::Colours::white.withAlpha (0.88f));
            g.fillRect (0, y, getWidth() - 1, rowH - 1);
            g.setColour (isBlackKeyRow (pitch) ? fltheme::dimText : juce::Colour (0xff33333c));

            if (((pitch % 12) + 12) % 12 == 0)
            {
                g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
                g.drawText (noteNameForOffset (pitch), 2, y, getWidth() - 6, rowH,
                            juce::Justification::centredRight);
            }
        }
    }

private:
    PianoRoll& owner;
};

//==============================================================================
PianoRoll::PianoRoll (Project& projectIn, AudioEngine& engineIn,
                      std::function<void()> onCloseCb,
                      std::function<void (const juce::String&)> statusCb)
    : project (projectIn), engine (engineIn),
      closeRequested (std::move (onCloseCb)), onStatus (std::move (statusCb)),
      grid (std::make_unique<RollGrid> (*this)), keys (std::make_unique<KeyStrip> (*this))
{
    addAndMakeVisible (closeButton);
    closeButton.setColour (juce::TextButton::buttonColourId, fltheme::sectionHead);
    closeButton.setColour (juce::TextButton::textColourOffId, fltheme::accent);
    closeButton.onClick = [this]
    {
        if (closeRequested)
            closeRequested();
    };

    titleLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, fltheme::rowText);
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);

    viewport.setViewedComponent (grid.get(), false);
    viewport.setScrollBarsShown (true, true);
    addAndMakeVisible (viewport);

    viewport.onScroll = [this] { keys->repaint(); };
}

PianoRoll::~PianoRoll()
{
    viewport.setViewedComponent (nullptr, false);
}

void PianoRoll::paint (juce::Graphics& g)
{
    g.fillAll (fltheme::panelBg);
}

void PianoRoll::resized()
{
    auto b = getLocalBounds();
    b.removeFromTop (4);
    auto header = b.removeFromTop (headerH - 6).reduced (4, 0);
    closeButton.setBounds (header.removeFromLeft (110).withSizeKeepingCentre (104, 22));
    titleLabel.setBounds (header);

    b.removeFromTop (2);
    keys->setBounds (b.removeFromLeft (keyW).withTrimmedBottom (viewport.getScrollBarThickness()));
    viewport.setBounds (b);
    grid->setSize (grid->contentWidth(), grid->contentHeight());
}

void PianoRoll::setChannel (int channelIndex)
{
    channel = channelIndex;

    if (channelIndex >= 0 && channelIndex < (int) project.channels.size())
        titleLabel.setText ("PIANO ROLL  -  " + project.channels[(size_t) channelIndex].name
                                + "  -  " + project.current().name,
                            juce::dontSendNotification);
    else
        titleLabel.setText ("PIANO ROLL", juce::dontSendNotification);

    grid->setSize (grid->contentWidth(), grid->contentHeight());
    grid->repaint();
    keys->repaint();
}

void PianoRoll::setPlayColumn (int step)
{
    grid->playStep = step;
    grid->repaint();
}
