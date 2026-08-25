#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine.h"
#include "Model.h"

class ChannelRack : public juce::Component,
                    public juce::DragAndDropTarget,
                    public juce::FileDragAndDropTarget
{
public:
    ChannelRack (Project& project, AudioEngine& engine,
                 std::function<juce::File()> getBrowserFile,
                 std::function<void (const juce::String&)> onStatus,
                 std::function<void (int)> onOpenRoll);

    ~ChannelRack() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void rebuild();
    void setPlayColumn (int step);
    int getPlayColumn() const { return playStep; }

    void refreshPlayingHighlight();

private:
    class Grid;
    class NameButton;

    static constexpr int rowHeight = 38;
    static constexpr int nameWidth = 150;
    static constexpr int ledWidth = 26;
    static constexpr int knobWidth = 46;

    void addChannelFromFile (const juce::File& file);
    void replaceChannel (int index, const juce::File& file);
    void importMidiAsChannels (const juce::File& file);
    void importMidiIntoChannel (int index, const juce::File& file);
    void swapWithBrowser (int index);
    void applyDrop (const juce::StringArray& paths, juce::Point<int> localPos);
    int rowAtPoint (juce::Point<int> p) const;
    void showChannelMenu (int channelIndex, juce::Component* target);
    void layoutRows();
    void setHoverRow (int row);
    void repaintRows();

    bool isInterestedInDragSource (const SourceDetails& dragSourceDetails) override;
    void itemDropped (const SourceDetails& dragSourceDetails) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragMove (const SourceDetails& dragSourceDetails) override;
    void itemDragExit (const SourceDetails&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int x, int y) override;
    void fileDragMove (const juce::StringArray&, int x, int y) override;
    void fileDragExit (const juce::StringArray&) override;

    Project& project;
    AudioEngine& engine;
    std::function<juce::File()> browserFile;
    std::function<void (const juce::String&)> onStatus;
    std::function<void (int)> onOpenRoll;

    class RowsHolder : public juce::Component
    {
    public:
        explicit RowsHolder (ChannelRack& o) : owner (o) {}
        void resized() override { owner.layoutRows(); }
    private:
        ChannelRack& owner;
    };

    juce::Viewport viewport;
    RowsHolder holder { *this };
    std::vector<std::unique_ptr<Grid>> grids;
    std::vector<std::unique_ptr<NameButton>> nameButtons;
    std::vector<std::unique_ptr<juce::ShapeButton>> muteButtons;
    std::vector<std::unique_ptr<juce::Slider>> knobs;
    juce::TextButton addChannelBtn { "add channel" };
    std::unique_ptr<juce::FileChooser> chooser;

    bool dragOver = false;
    int hoverRow = -1;
    int playStep = -1;
};
