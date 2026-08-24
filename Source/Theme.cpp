#include "Theme.h"

namespace fltheme
{
LookAndFeel::LookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, panelBg);
    setColour (juce::PopupMenu::textColourId, rowText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, selRowBg);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::PopupMenu::headerTextColourId, dimText);
    setColour (juce::Label::textColourId, rowText);
    setColour (juce::TooltipWindow::backgroundColourId, panelBg);
}

void LookAndFeel::drawMenuBarBackground (juce::Graphics& g, int, int height,
                                          bool, juce::MenuBarComponent&)
{
    g.fillAll (panelBg);
    g.setColour (windowBg.darker (0.2f));
    g.fillRect (0, height - 1, 10000, 1);
}

void LookAndFeel::drawTreeviewPlusMinusBox (juce::Graphics& g, const juce::Rectangle<float>& area,
                                             juce::Colour, bool isOpen, bool)
{
    auto c = area.getCentre();
    float s = juce::jmin (area.getWidth(), area.getHeight()) * 0.32f;
    juce::Path p;

    if (isOpen)
        p.addTriangle (c.x - s, c.y - s * 0.7f, c.x + s, c.y - s * 0.7f, c.x, c.y + s * 0.9f);
    else
        p.addTriangle (c.x - s * 0.7f, c.y - s, c.x - s * 0.7f, c.y + s, c.x + s * 0.9f, c.y);

    g.setColour (accent);
    g.fillPath (p);
}
}
