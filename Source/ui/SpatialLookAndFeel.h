#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
// Palette + LookAndFeel from design/ui-style-preview.html.
//==============================================================================
namespace Palette
{
    const juce::Colour bg0      { 0xff0b0e13 };
    const juce::Colour bg1      { 0xff10151c };
    const juce::Colour bg2      { 0xff161d26 };
    const juce::Colour bg3      { 0xff1e2732 };
    const juce::Colour line     { 0xff2b3644 };
    const juce::Colour text0    { 0xffd6deea };
    const juce::Colour text1    { 0xff8794a6 };
    const juce::Colour text2    { 0xff5a6675 };
    const juce::Colour accent   { 0xff3b74e8 };
    const juce::Colour accentHi { 0xff5a8cf2 };
    const juce::Colour accentDim{ 0xff20365c };
    const juce::Colour track    { 0xff2a3644 };
    const juce::Colour particle { 0xffeef4ff };
}

class SpatialLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SpatialLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, Palette::bg1);
        setColour (juce::Label::textColourId, Palette::text1);

        setColour (juce::Slider::backgroundColourId, Palette::bg2);
        setColour (juce::Slider::trackColourId, Palette::accent);
        setColour (juce::Slider::textBoxTextColourId, Palette::text0);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

        setColour (juce::ComboBox::backgroundColourId, Palette::bg2);
        setColour (juce::ComboBox::outlineColourId, Palette::line);
        setColour (juce::ComboBox::textColourId, Palette::text0);
        setColour (juce::ComboBox::arrowColourId, Palette::text2);
        setColour (juce::PopupMenu::backgroundColourId, Palette::bg2);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::accentDim);
        setColour (juce::PopupMenu::textColourId, Palette::text0);
    }

    // Scrub-style linear bar for the LFO Amount/Rate controls.
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h,
                           float pos, float, float, juce::Slider::SliderStyle,
                           juce::Slider& s) override
    {
        auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (0.5f);
        g.setColour (Palette::bg2);
        g.fillRoundedRectangle (b, 6.0f);

        auto fill = b.reduced (2.0f);
        fill.setWidth (juce::jmax (0.0f, (pos - (float) x) - 2.0f));
        g.setColour (Palette::accentDim);
        g.fillRoundedRectangle (fill, 4.0f);

        g.setColour (Palette::line);
        g.drawRoundedRectangle (b, 6.0f, 1.0f);

        g.setColour (s.isMouseOverOrDragging() ? Palette::accentHi : Palette::text0);
        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain));
        g.drawText (s.getTextFromValue (s.getValue()), b.reduced (8.0f, 0.0f),
                    juce::Justification::centredLeft);
    }
};
