#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine.h"
#include "Model.h"

class PianoRoll : public juce::Component
{
public:
    PianoRoll (Project& project, AudioEngine& engine,
               std::function<void()> onClose,
               std::function<void (const juce::String&)> onStatus);

    ~PianoRoll() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void setChannel (int channelIndex);
    int getChannel() const { return channel; }
    void setPlayColumn (int step);

private:
    class RollGrid;
    class KeyStrip;

    class RollViewport : public juce::Viewport
    {
    public:
        std::function<void()> onScroll;

        void visibleAreaChanged (const juce::Rectangle<int>&) override
        {
            if (onScroll)
                onScroll();
        }
    };

    Project& project;
    AudioEngine& engine;
    std::function<void()> closeRequested;
    std::function<void (const juce::String&)> onStatus;

    juce::TextButton closeButton { "back to rack" };
    juce::Label titleLabel;
    RollViewport viewport;
    std::unique_ptr<RollGrid> grid;
    std::unique_ptr<KeyStrip> keys;

    int channel = -1;

    static constexpr int keyW = 46;
    static constexpr int headerH = 30;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRoll)
};
