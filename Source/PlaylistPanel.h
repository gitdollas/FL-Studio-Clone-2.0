#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine.h"
#include "Model.h"

class PlaylistPanel : public juce::Component
{
public:
    PlaylistPanel (Project& project, AudioEngine& engine,
                   std::function<void()> onPatternChanged,
                   std::function<void (const juce::String&)> onStatus);

    ~PlaylistPanel() override;

    void resized() override;
    void paint (juce::Graphics&) override;

    void setPlayBar (int bar);
    void resetForProject();

private:
    class Grid;
    class ChipStrip;
    friend class Grid;
    friend class ChipStrip;

    void placeClip (int track, int bar);
    void createNewClipAt (int track, int bar);
    void duplicateClipHere (const PlaylistClip& source);
    void cloneToNewPattern (const PlaylistClip* source);
    void selectPattern (int index);
    void addPattern();
    void clonePatternAsNewCurrent (int sourceIndex);
    void deletePattern (int index);
    void renamePattern (int index);
    void setPatternBars (int index, int bars);
    void afterEdit();
    int totalBars() const;

    Project& project;
    AudioEngine& engine;
    std::function<void()> patternChanged;
    std::function<void (const juce::String&)> onStatus;

    std::unique_ptr<ChipStrip> chipStrip;
    juce::Viewport viewport;
    std::unique_ptr<Grid> grid;

    int playBar = -1;

    static constexpr int stripH = 28;
    static constexpr int trackH = 36;
    static constexpr int barW = 56;
    static constexpr int rulerH = 18;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlaylistPanel)
};
