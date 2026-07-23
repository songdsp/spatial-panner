#include "PluginEditor.h"

//==============================================================================
SpatialPannerEditor::SpatialPannerEditor (SpatialPannerProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    addRotary (azimuth,    azimuthLabel,    "Azimuth");
    addRotary (elevation,  elevationLabel,  "Elevation");
    addRotary (distance,   distanceLabel,   "Distance");
    addRotary (outputGain, outputGainLabel, "Output");

    azimuthAtt    = std::make_unique<Attachment>(processor.apvts, SpatialPannerProcessor::ParamID::azimuth,    azimuth);
    elevationAtt  = std::make_unique<Attachment>(processor.apvts, SpatialPannerProcessor::ParamID::elevation,  elevation);
    distanceAtt   = std::make_unique<Attachment>(processor.apvts, SpatialPannerProcessor::ParamID::distance,   distance);
    outputGainAtt = std::make_unique<Attachment>(processor.apvts, SpatialPannerProcessor::ParamID::outputGain, outputGain);

    setSize (520, 260);
}

void SpatialPannerEditor::addRotary (juce::Slider& s, juce::Label& l, const juce::String& text)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    addAndMakeVisible (s);

    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (l);
}

//==============================================================================
void SpatialPannerEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1b1e24));
    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("Spatial Panner", getLocalBounds().removeFromTop (34),
                juce::Justification::centred);
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.drawText ("Phase 1 skeleton — binaural render + position pad to come",
                getLocalBounds().removeFromBottom (22), juce::Justification::centred);
}

void SpatialPannerEditor::resized()
{
    auto area = getLocalBounds().reduced (20).withTrimmedTop (34).withTrimmedBottom (22);
    const int n = 4;
    const int w = area.getWidth() / n;

    auto place = [&] (juce::Slider& s, juce::Label& l)
    {
        auto col = area.removeFromLeft (w);
        l.setBounds (col.removeFromTop (18));
        s.setBounds (col.reduced (6));
    };

    place (azimuth,    azimuthLabel);
    place (elevation,  elevationLabel);
    place (distance,   distanceLabel);
    place (outputGain, outputGainLabel);
}
