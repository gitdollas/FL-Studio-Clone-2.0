#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine.h"
#include "Model.h"

class TransportBar : public juce::Component
{
public:
    TransportBar (Project& project, AudioEngine& engine,
                  std::function<void()> onPatternChanged,
                  std::function<void (int)> onModeChanged);

    void resized() override;
    void paint (juce::Graphics&) override;

    void refresh();
    void setPlayModeDisplay (int m);

private:
    class IconButton : public juce::Button
    {
    public:
        enum class Shape { play, stop };
        IconButton (Shape s) : juce::Button ("icon"), shape (s) {}
        void paintButton (juce::Graphics&, bool over, bool down) override;

    private:
        Shape shape;
    };

    class BpmLcd : public juce::Component
    {
    public:
        BpmLcd (Project& p, AudioEngine& e) : project (p), engine (e) {}
        void paint (juce::Graphics&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

        std::function<void (double)> bpmEdited;
        std::function<void()> bpmEditEnded;

    private:
        Project& project;
        AudioEngine& engine;
        double dragStartBpm = 0.0;
    };

    class PosLcd : public juce::Component
    {
    public:
        explicit PosLcd (AudioEngine& e) : engine (e) {}
        void paint (juce::Graphics&) override;

    private:
        AudioEngine& engine;
    };

    class ModeTabs : public juce::Component
    {
    public:
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent& e) override;

        int selected = 0;
        std::function<void (int)> onPick;
    };

    Project& project;
    AudioEngine& engine;
    std::function<void()> patternChanged;

    IconButton playButton { IconButton::Shape::play };
    IconButton stopButton { IconButton::Shape::stop };
    BpmLcd bpmLcd { project, engine };
    PosLcd posLcd { engine };
    ModeTabs modeTabs;
    juce::Slider bpmSlider { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::TextButton prevPat { "<" }, nextPat { ">" }, newPat { "+" };
    juce::TextButton barMinus { "-" }, barPlus { "+" };
    juce::Label patLabel;
};
