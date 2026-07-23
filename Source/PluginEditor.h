#pragma once

#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
// Phase 1 editor shell. The 2D position pad + elevation slider land in Phase 6
// after the UI visual-direction stage.
//==============================================================================
class SpatialPannerEditor : public juce::AudioProcessorEditor
{
public:
    explicit SpatialPannerEditor (SpatialPannerProcessor&);
    ~SpatialPannerEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    SpatialPannerProcessor& processor;

    juce::Slider azimuth, elevation, distance, outputGain;
    juce::Label  azimuthLabel, elevationLabel, distanceLabel, outputGainLabel;

    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Attachment> azimuthAtt, elevationAtt, distanceAtt, outputGainAtt;

    void addRotary (juce::Slider&, juce::Label&, const juce::String& text);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpatialPannerEditor)
};
