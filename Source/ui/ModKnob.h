#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "SpatialLookAndFeel.h"
#include <cmath>

//==============================================================================
// Flat ring knob (Ableton-style). The pointer sits at the base value the user
// set; the coloured fill length tracks a separately-supplied modulated value, so
// under LFO modulation the fill moves while the pointer stays put.
//==============================================================================
class ModKnob : public juce::Slider
{
public:
    ModKnob()
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    }

    // Modulated value as a 0..1 proportion of the range. Ignored unless showsMod.
    void setModProportion (float p)
    {
        p = juce::jlimit (0.0f, 1.0f, p);
        if (std::abs (p - modProp) > 1.0e-4f) { modProp = p; repaint(); }
    }
    void setShowsMod (bool b) { showsMod = b; }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (4.0f);
        const auto c = b.getCentre();
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 2.0f;
        const float a0 = juce::degreesToRadians (-150.0f);
        const float a1 = juce::degreesToRadians (150.0f);

        const float baseN = (float) valueToProportionOfLength (getValue());
        const float fillN = showsMod ? modProp : baseN;

        auto arc = [&] (float from, float to)
        {
            juce::Path p;
            p.addCentredArc (c.x, c.y, r, r, 0.0f, from, to, true);
            return p;
        };
        const juce::PathStrokeType stroke (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        g.setColour (Palette::track);
        g.strokePath (arc (a0, a1), stroke);

        g.setColour (Palette::accent);
        g.strokePath (arc (a0, a0 + fillN * (a1 - a0)), stroke);

        // pointer at the base value
        const float ba = a0 + baseN * (a1 - a0);
        auto pt = [&] (float rad) { return juce::Point<float> (c.x + rad * std::sin (ba), c.y - rad * std::cos (ba)); };
        g.setColour (Palette::text0);
        g.drawLine ({ pt (r * 0.33f), pt (r * 0.95f) }, 2.0f);
    }

private:
    float modProp = 0.0f;
    bool  showsMod = false;
};
