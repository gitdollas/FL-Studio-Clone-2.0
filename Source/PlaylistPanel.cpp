#include "PlaylistPanel.h"
#include "Theme.h"

namespace
{
constexpr std::array<juce::uint32, 6> clipCols
    { 0xff3d6ea5, 0xff8a5fb0, 0xffb06a35, 0xff3f9464, 0xffb04a7d, 0xff4a94a8 };

juce::Colour clipColour (int patternIndex)
{
    return juce::Colour (clipCols[(size_t) juce::jmax (0, patternIndex) % clipCols.size()]);
}
}

//==============================================================================
class PlaylistPanel::Grid : public juce::Component
{
public:
    explicit Grid (PlaylistPanel& p) : owner (p) {}

    PlaylistClip* lastAutoPlaced = nullptr;
    juce::uint32 lastPlaceMs = 0;

    void paint (juce::Graphics& g) override
    {
        const auto& pl = owner.project.playlist;
        const auto& pats = owner.project.patterns;

        g.fillAll (fltheme::windowBg);

        for (int t = 0; t < Playlist::numTracks; ++t)
        {
            const int y = rulerOffset() + t * trackH;
            g.setColour (t % 2 == 0 ? juce::Colour (0xff303038) : juce::Colour (0xff2b2b32));
            g.fillRect (0, y, getWidth(), trackH);
        }

        const int totalBars = getWidth() / barW;

        for (int bar = 0; bar <= totalBars; ++bar)
        {
            const int x = bar * barW;
            const bool major = bar % 4 == 0;
            g.setColour (major ? juce::Colour (0xff222229) : juce::Colour (0xff1d1d23));
            g.fillRect (x, rulerOffset(), 1, getHeight() - rulerOffset());

            if (bar < totalBars)
                for (int b = 1; b < 4; ++b)
                {
                    g.setColour (juce::Colour (0xff26262d));
                    g.fillRect (x + b * (barW / 4), rulerOffset(), 1, getHeight() - rulerOffset());
                }
        }

        g.setColour (fltheme::sectionHead);
        g.fillRect (0, 0, getWidth(), rulerH);
        g.setFont (juce::FontOptions (10.5f));

        for (int bar = 0; bar < totalBars; bar += 4)
        {
            g.setColour (fltheme::dimText);
            g.drawText (juce::String (bar + 1), bar * barW + 4, 0, 40, rulerH,
                        juce::Justification::centredLeft);
        }

        for (const auto& c : pl.clips)
        {
            const int len = Playlist::clipLenBars (pats, c);
            const bool isCurrentPattern = c.patternIndex == owner.project.currentPattern;
            auto r = juce::Rectangle<float> ((float) (c.bar * barW) + 1.0f,
                                             (float) (rulerOffset() + c.track * trackH) + 3.0f,
                                             (float) (len * barW) - 3.0f,
                                             (float) trackH - 6.0f);

            g.setColour (clipColour (c.patternIndex).withAlpha (&c == dragClip ? 0.95f : 0.80f));
            g.fillRoundedRectangle (r, 3.0f);

            if (isCurrentPattern)
            {
                g.setColour (fltheme::accentBright);
                g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 2.0f);
            }
            else
            {
                g.setColour (clipColour (c.patternIndex).brighter (0.35f));
                g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.2f);
            }

            g.setColour (juce::Colours::white.withAlpha (0.92f));
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText ("P" + juce::String (c.patternIndex + 1),
                        r.toNearestInt().reduced (6, 0),
                        juce::Justification::centredLeft, true);
        }

        if (owner.playBar >= 0)
        {
            const int x = owner.playBar * barW;

            g.setColour (fltheme::accent.withAlpha (0.10f));
            g.fillRect (x, rulerH, barW, getHeight() - rulerH);

            g.setColour (fltheme::accentBright);
            g.fillRect (x + barW / 2 - 1, rulerH, 2, getHeight() - rulerH);

            juce::Path tri;
            tri.addTriangle ((float) x + barW / 2 - 6.0f, 1.0f,
                             (float) x + barW / 2 + 6.0f, 1.0f,
                             (float) x + barW / 2, 11.0f);
            g.setColour (fltheme::accentBright);
            g.fillPath (tri);
        }

        if (pl.clips.empty())
        {
            g.setColour (fltheme::dimText);
            g.setFont (juce::FontOptions (14.0f));
            g.drawText ("Click to place Pattern "
                            + juce::String (owner.project.currentPattern + 1)
                            + "  -  double-click empty space = new pattern  -  drag clips to move"
                            + "  -  alt-drag copies  -  right-click for options",
                        getLocalBounds().withTrimmedTop (rulerH),
                        juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto cell = cellAt (e.x, e.y);

        if (cell.track < 0 || cell.bar < 0)
            return;

        auto* hit = lookupClip (cell.track, cell.bar);

        if (e.mods.isRightButtonDown())
        {
            if (hit != nullptr)
                showClipMenu (*hit);

            return;
        }

        if (! e.mods.isLeftButtonDown())
            return;

        const bool secondOfDouble = hit != nullptr && hit == lastAutoPlaced
                                    && e.getNumberOfClicks() >= 2
                                    && juce::Time::getMillisecondCounter() - lastPlaceMs < 450;
        lastAutoPlaced = nullptr;

        if (secondOfDouble)
        {
            owner.createNewClipAt (cell.track, cell.bar);
            return;
        }

        if (e.mods.isAltDown() && hit != nullptr)
        {
            PlaylistClip copy = *hit;
            copy.bar = cell.bar;
            owner.project.playlist.clips.push_back (copy);
            dragClip = &owner.project.playlist.clips.back();
            dragOffsetBars = 0;
            moved = false;
            repaint();
            return;
        }

        if (hit != nullptr)
        {
            dragClip = hit;
            dragOffsetBars = cell.bar - hit->bar;
            moved = false;
        }
        else
        {
            owner.placeClip (cell.track, cell.bar);
            lastAutoPlaced = lookupClip (cell.track, cell.bar);
            lastPlaceMs = juce::Time::getMillisecondCounter();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragClip == nullptr)
            return;

        auto cell = cellAt (e.x, e.y);

        if (cell.track < 0)
            return;

        const int newBar = juce::jmax (0, cell.bar - dragOffsetBars);
        const int newTrack = juce::jlimit (0, Playlist::numTracks - 1, cell.track);

        if (newBar != dragClip->bar || newTrack != dragClip->track)
        {
            moved = true;
            dragClip->bar = newBar;
            dragClip->track = newTrack;
            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragClip != nullptr && ! moved)
            owner.selectPattern (dragClip->patternIndex);
        else if (dragClip != nullptr && moved)
            owner.afterEdit();

        dragClip = nullptr;
        repaint();
    }

    void showClipMenu (const PlaylistClip& clip)
    {
        juce::PopupMenu m;
        m.addItem (1, "Select pattern P" + juce::String (clip.patternIndex + 1));
        m.addItem (2, "Duplicate");
        m.addItem (3, "Clone to new pattern");
        m.addSeparator();
        m.addItem (4, "Delete");

        m.showMenuAsync (juce::PopupMenu::Options(),
                         [this, clip] (int result)
                         {
                             switch (result)
                             {
                                 case 1:
                                     owner.selectPattern (clip.patternIndex);
                                     break;

                                 case 2:
                                     owner.duplicateClipHere (clip);
                                     break;

                                 case 3:
                                     owner.cloneToNewPattern (
                                         owner.project.playlist.clipAt (
                                             owner.project.patterns, clip.track, clip.bar));
                                     break;

                                 case 4:
                                 {
                                     auto* c = owner.project.playlist.clipAt (
                                         owner.project.patterns, clip.track, clip.bar);
                                     owner.project.playlist.removeClip (c);

                                     if (owner.onStatus)
                                         owner.onStatus ("removed clip");

                                     owner.afterEdit();
                                     break;
                                 }

                                 default:
                                     break;
                             }
                         });
    }

private:
    struct Cell { int track = -1; int bar = -1; };

    static constexpr int trackH = PlaylistPanel::trackH;
    static constexpr int barW = PlaylistPanel::barW;
    static constexpr int rulerH = PlaylistPanel::rulerH;

    int rulerOffset() const { return rulerH; }

    Cell cellAt (int x, int y) const
    {
        Cell c;
        c.bar = x / barW;
        c.track = y < rulerH ? -1 : (y - rulerH) / trackH;
        return c;
    }

    PlaylistClip* lookupClip (int track, int bar)
    {
        return const_cast<PlaylistClip*> (
            owner.project.playlist.clipAt (owner.project.patterns, track, bar));
    }

    PlaylistPanel& owner;
    PlaylistClip* dragClip = nullptr;
    int dragOffsetBars = 0;
    bool moved = false;
};

//==============================================================================
class PlaylistPanel::ChipStrip : public juce::Component
{
public:
    explicit ChipStrip (PlaylistPanel& p) : owner (p) {}

    void paint (juce::Graphics& g) override
    {
        g.fillAll (fltheme::panelBg);
        g.setColour (fltheme::windowBg.darker (0.2f));
        g.fillRect (0, getHeight() - 1, getWidth(), 1);

        const int n = (int) owner.project.patterns.size();
        chipW = juce::jmin (40, juce::jmax (22, (getWidth() - plusW - 8) / juce::jmax (1, n)));

        for (int i = 0; i < n; ++i)
        {
            auto r = chipRect (i).toFloat();

            if (i == owner.project.currentPattern)
            {
                g.setColour (fltheme::accent);
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (juce::Colours::black);
            }
            else
            {
                g.setColour (clipColour (i).withAlpha (0.35f));
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (clipColour (i).brighter (0.25f));
                g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
                g.setColour (fltheme::rowText);
            }

            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawText ("P" + juce::String (i + 1), chipRect (i), juce::Justification::centred);
        }

        auto pr = plusRect().toFloat();
        g.setColour (fltheme::sectionHead);
        g.fillRoundedRectangle (pr, 3.0f);
        g.setColour (fltheme::accent);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText ("+", plusRect(), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int n = (int) owner.project.patterns.size();
        chipW = juce::jmin (40, juce::jmax (22, (getWidth() - plusW - 8) / juce::jmax (1, n)));

        for (int i = 0; i < n; ++i)
        {
            if (chipRect (i).contains (e.getPosition()))
            {
                if (e.mods.isRightButtonDown())
                    showChipMenu (i);
                else
                    owner.selectPattern (i);

                return;
            }
        }

        if (plusRect().contains (e.getPosition()))
            owner.addPattern();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int n = (int) owner.project.patterns.size();
        chipW = juce::jmin (40, juce::jmax (22, (getWidth() - plusW - 8) / juce::jmax (1, n)));

        for (int i = 0; i < n; ++i)
            if (chipRect (i).contains (e.getPosition()))
            {
                owner.renamePattern (i);
                return;
            }
    }

private:
    static constexpr int plusW = 24;

    juce::Rectangle<int> chipRect (int i) const
    {
        return { 4 + i * chipW, 4, chipW - 2, getHeight() - 8 };
    }

    juce::Rectangle<int> plusRect() const
    {
        const int n = (int) owner.project.patterns.size();
        return { 4 + n * chipW + 2, 4, plusW - 6, getHeight() - 8 };
    }

    void showChipMenu (int index)
    {
        juce::PopupMenu m;
        m.addItem (1, "Rename...");
        m.addItem (2, "Clone");
        m.addItem (3, "Delete");
        m.addSeparator();
        m.addSectionHeader ("Length");

        for (int b = 1; b <= Pattern::maxBars; ++b)
            m.addItem (10 + b,
                       b == 1 ? "1 bar" : juce::String (b) + " bars",
                       true,
                       owner.project.patterns[(size_t) index].numBars() == b);

        m.showMenuAsync (juce::PopupMenu::Options(),
                         [this, index] (int result)
                         {
                             switch (result)
                             {
                                 case 1:
                                     owner.renamePattern (index);
                                     break;

                                 case 2:
                                     owner.clonePatternAsNewCurrent (index);
                                     break;

                                 case 3:
                                     owner.deletePattern (index);
                                     break;

                                 default:
                                     if (result >= 11 && result <= 10 + Pattern::maxBars)
                                         owner.setPatternBars (index, result - 10);

                                     break;
                             }
                         });
    }

    PlaylistPanel& owner;
    int chipW = 40;
};

//==============================================================================
PlaylistPanel::PlaylistPanel (Project& projectIn, AudioEngine& engineIn,
                              std::function<void()> onPatternChanged,
                              std::function<void (const juce::String&)> onStatusCb)
    : project (projectIn), engine (engineIn),
      patternChanged (std::move (onPatternChanged)),
      onStatus (std::move (onStatusCb)),
      grid (std::make_unique<Grid> (*this)),
      chipStrip (std::make_unique<ChipStrip> (*this))
{
    addAndMakeVisible (*chipStrip);

    viewport.setViewedComponent (grid.get(), false);
    viewport.setScrollBarsShown (true, true);
    addAndMakeVisible (viewport);
    grid->setSize (totalBars() * barW, rulerH + Playlist::numTracks * trackH);
}

PlaylistPanel::~PlaylistPanel()
{
    viewport.setViewedComponent (nullptr, false);
}

void PlaylistPanel::paint (juce::Graphics& g)
{
    g.fillAll (fltheme::panelBg);
}

void PlaylistPanel::resized()
{
    auto b = getLocalBounds();

    if (chipStrip != nullptr)
        chipStrip->setBounds (b.removeFromTop (stripH));

    viewport.setBounds (b);
}

void PlaylistPanel::setPlayBar (int bar)
{
    if (playBar == bar)
        return;

    playBar = bar;
    grid->repaint();

    if (! engine.isPlaying())
        return;

    const int visibleEnd = viewport.getViewPositionX() + viewport.getWidth() - barW;

    if (bar >= 0 && (bar * barW > visibleEnd || bar * barW < viewport.getViewPositionX()))
        viewport.setViewPosition (juce::jmax (0, bar * barW - viewport.getWidth() / 3),
                                  viewport.getViewPositionY());
}

void PlaylistPanel::resetForProject()
{
    playBar = -1;
    viewport.setViewPosition (0, 0);
    grid->setSize (totalBars() * barW, rulerH + Playlist::numTracks * trackH);
    grid->repaint();
    chipStrip->repaint();
}

void PlaylistPanel::placeClip (int track, int bar)
{
    if (project.patterns.empty())
    {
        if (onStatus)
            onStatus ("create a pattern first");

        return;
    }

    PlaylistClip c;
    c.patternIndex = project.currentPattern;
    c.track = track;
    c.bar = bar;
    project.playlist.clips.push_back (c);

    if (onStatus)
        onStatus ("placed P" + juce::String (c.patternIndex + 1) + " at bar " + juce::String (bar + 1));

    afterEdit();
}

void PlaylistPanel::createNewClipAt (int track, int bar)
{
    Pattern p;
    p.name = "Pattern " + juce::String (project.patterns.size() + 1);
    p.numSteps = project.current().numSteps;
    project.patterns.push_back (std::move (p));

    const int newIndex = (int) project.patterns.size() - 1;

    PlaylistClip c;
    c.patternIndex = newIndex;
    c.track = juce::jlimit (0, Playlist::numTracks - 1, track);
    c.bar = juce::jmax (0, bar);

    const int len = Playlist::clipLenBars (project.patterns, c);
    project.playlist.removeCovering (c.track, c.bar, c.bar + len - 1);
    project.playlist.clips.push_back (c);

    selectPattern (newIndex);
    afterEdit();

    if (onStatus)
        onStatus ("created P" + juce::String (newIndex + 1) + " at bar "
                      + juce::String (c.bar + 1) + " - editing it now");
}

void PlaylistPanel::duplicateClipHere (const PlaylistClip& source)
{
    const int len = Playlist::clipLenBars (project.patterns, source);
    int bar = source.bar + len;

    while (project.playlist.clipAt (project.patterns, source.track, bar) != nullptr
           || project.playlist.clipAt (project.patterns, source.track, bar + len - 1) != nullptr)
        bar += len;

    PlaylistClip c = source;
    c.bar = bar;
    project.playlist.clips.push_back (c);

    if (onStatus)
        onStatus ("duplicated clip at bar " + juce::String (bar + 1));

    afterEdit();
}

void PlaylistPanel::cloneToNewPattern (const PlaylistClip* source)
{
    if (source == nullptr || project.patterns.empty())
        return;

    clonePatternAsNewCurrent (source->patternIndex);

    const int newIndex = (int) project.patterns.size() - 1;
    const int len = Playlist::clipLenBars (project.patterns, *source);

    PlaylistClip c;
    c.patternIndex = newIndex;
    c.track = source->track;
    c.bar = source->bar + len;
    project.playlist.clips.push_back (c);
    afterEdit();

    if (onStatus)
        onStatus ("cloned to P" + juce::String (newIndex + 1) + " - editing it now");
}

void PlaylistPanel::selectPattern (int index)
{
    if (index < 0 || index >= (int) project.patterns.size()
        || index == project.currentPattern)
    {
        grid->repaint();
        return;
    }

    project.currentPattern = index;
    engine.sync (project);

    if (patternChanged)
        patternChanged();

    grid->repaint();
    chipStrip->repaint();

    if (onStatus)
        onStatus ("editing P" + juce::String (index + 1) + " in the rack below");
}
void PlaylistPanel::addPattern()
{
    Pattern p;
    p.name = "Pattern " + juce::String (project.patterns.size() + 1);
    p.numSteps = project.current().numSteps;
    project.patterns.push_back (std::move (p));
    selectPattern ((int) project.patterns.size() - 1);
    afterEdit();
}

void PlaylistPanel::clonePatternAsNewCurrent (int sourceIndex)
{
    if (sourceIndex < 0 || sourceIndex >= (int) project.patterns.size())
        return;

    Pattern copy = project.patterns[(size_t) sourceIndex];
    copy.name += " copy";
    project.patterns.insert (project.patterns.begin() + sourceIndex + 1, std::move (copy));

    for (auto& c : project.playlist.clips)
        if (c.patternIndex > sourceIndex)
            ++c.patternIndex;

    selectPattern (sourceIndex + 1);
    afterEdit();

    if (onStatus)
        onStatus ("cloned P" + juce::String (sourceIndex + 1));
}

void PlaylistPanel::deletePattern (int index)
{
    if (index < 0 || index >= (int) project.patterns.size() || project.patterns.size() == 1)
    {
        if (onStatus)
            onStatus ("cannot delete the last pattern");

        return;
    }

    project.patterns.erase (project.patterns.begin() + index);

    for (auto it = project.playlist.clips.begin(); it != project.playlist.clips.end();)
    {
        if (it->patternIndex == index)
            it = project.playlist.clips.erase (it);
        else
        {
            if (it->patternIndex > index)
                --it->patternIndex;

            ++it;
        }
    }

    project.currentPattern = juce::jlimit (0, (int) project.patterns.size() - 1,
                                           project.currentPattern >= index
                                               ? project.currentPattern - 1
                                               : project.currentPattern);
    engine.sync (project);

    if (patternChanged)
        patternChanged();

    afterEdit();
    chipStrip->repaint();

    if (onStatus)
        onStatus ("pattern deleted");
}

void PlaylistPanel::renamePattern (int index)
{
    if (index < 0 || index >= (int) project.patterns.size())
        return;

    auto* aw = new juce::AlertWindow ("Rename pattern", "New name:",
                                      juce::AlertWindow::NoIcon);
    aw->addTextEditor ("name", project.patterns[(size_t) index].name);
    aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    aw->enterModalState (true,
        juce::ModalCallbackFunction::create (
            [sp = juce::Component::SafePointer<juce::AlertWindow> (aw),
             &project = this->project, safeThis = juce::Component::SafePointer<PlaylistPanel> (this),
             index] (int res)
            {
                if (res == 1 && sp != nullptr && safeThis != nullptr
                    && index < (int) project.patterns.size())
                {
                    auto newName = sp->getTextEditorContents ("name").trim();

                    if (newName.isNotEmpty())
                    {
                        project.patterns[(size_t) index].name = newName;
                        safeThis->afterEdit();
                    }
                }
            }),
        true);
}

void PlaylistPanel::setPatternBars (int index, int bars)
{
    if (index < 0 || index >= (int) project.patterns.size())
        return;

    project.patterns[(size_t) index].setNumBars (bars);

    if (onStatus)
        onStatus ("P" + juce::String (index + 1) + ": " + juce::String (bars) + " bar(s)");

    if (index == project.currentPattern && patternChanged)
        patternChanged();

    afterEdit();
}

void PlaylistPanel::afterEdit()
{
    grid->setSize (totalBars() * barW, rulerH + Playlist::numTracks * trackH);
    grid->repaint();
    chipStrip->repaint();
    engine.sync (project);
}

int PlaylistPanel::totalBars() const
{
    return juce::jmax (64, project.playlist.songLengthBars (project.patterns) + 8);
}
