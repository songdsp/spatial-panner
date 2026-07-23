#pragma once

#include "PluginProcessor.h"
#include "ui/SpatialLookAndFeel.h"
#include "ui/ModKnob.h"
#include "ui/SegSwitch.h"
#include "ui/SpatialScene.h"
#include <array>
#include <memory>

//==============================================================================
class SpatialPannerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SpatialPannerEditor (SpatialPannerProcessor&);
    ~SpatialPannerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    SpatialPannerProcessor& processor;
    SpatialLookAndFeel lnf;

    SpatialScene scene;

    // 4 param columns: azimuth, elevation, distance, output
    std::array<ModKnob, 4>     knobs;
    std::array<juce::Label, 4> knobLabels, knobValues;

    // 3 LFO rows (az/el/dist)
    std::array<juce::Slider, 3>   amount, rate;
    std::array<juce::ComboBox, 3> division;
    std::array<juce::Label, 3>    amountLabel, rateLabel;

    std::unique_ptr<SegSwitch> polarity, sync;
    juce::Label polarityLabel, clockLabel;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::array<std::unique_ptr<SA>, 4> knobAtt;
    std::array<std::unique_ptr<SA>, 3> amtAtt, rateAtt;
    std::array<std::unique_ptr<CA>, 3> divAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpatialPannerEditor)
};
