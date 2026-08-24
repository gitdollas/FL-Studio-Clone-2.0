#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace fltheme
{
inline const juce::Colour windowBg     { 0xff26262c };
inline const juce::Colour panelBg      { 0xff303038 };
inline const juce::Colour browserBg    { 0xff33333b };
inline const juce::Colour sectionHead  { 0xff3c3c46 };
inline const juce::Colour rowText      { 0xffd8d8dc };
inline const juce::Colour dimText      { 0xff8e8e98 };
inline const juce::Colour accent       { 0xffff8c1a };
inline const juce::Colour accentBright { 0xffffa94d };
inline const juce::Colour accentDim    { 0xffb35f10 };
inline const juce::Colour selRowBg     { 0xff5a3a14 };

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawTreeviewPlusMinusBox (juce::Graphics&, const juce::Rectangle<float>& area,
                                   juce::Colour backgroundColour, bool isOpen,
                                   bool isMouseOver) override;
    void drawMenuBarBackground (juce::Graphics&, int width, int height, bool,
                                juce::MenuBarComponent&) override;
};
}
