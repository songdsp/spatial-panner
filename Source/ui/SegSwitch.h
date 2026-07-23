#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SpatialLookAndFeel.h"

//==============================================================================
// Two-segment pill bound to a bool parameter (e.g. UNI/BI, FREE/SYNC).
// Left segment = "off" value (false), right = "on" (true).
//==============================================================================
class SegSwitch : public juce::Component
{
public:
    SegSwitch (juce::RangedAudioParameter& p, juce::String leftLabel, juce::String rightLabel)
        : left (std::move (leftLabel)), right (std::move (rightLabel)),
          attachment (p, [this] (float v) { on = v > 0.5f; repaint(); })
    {
        attachment.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (Palette::bg2);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (Palette::line);
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);

        auto half = b.reduced (2.0f);
        auto lh = half.removeFromLeft (half.getWidth() * 0.5f);
        auto rh = half;
        drawSeg (g, lh, left,  ! on);
        drawSeg (g, rh, right, on);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const bool wantOn = e.position.x > getWidth() * 0.5f;
        attachment.setValueAsCompleteGesture (wantOn ? 1.0f : 0.0f);
    }

private:
    void drawSeg (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, bool sel)
    {
        if (sel)
        {
            g.setColour (Palette::accentDim);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (Palette::accentHi.withAlpha (0.5f));
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        }
        g.setColour (sel ? Palette::accentHi : Palette::text1);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (t, r, juce::Justification::centred);
    }

    juce::String left, right;
    bool on = false;
    juce::ParameterAttachment attachment;
};
