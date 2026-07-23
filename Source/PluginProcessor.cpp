#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
SpatialPannerProcessor::SpatialPannerProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
SpatialPannerProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    // Azimuth: MARL-NYU convention — 0 = front, +90 = right, -90 = left, ±180 = back.
    layout.add (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::azimuth, 1 }, "Azimuth",
        NormalisableRange<float>(-180.0f, 180.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("deg")));

    // Elevation: clamped to the LISTEN measured range (-45 .. +90).
    layout.add (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::elevation, 1 }, "Elevation",
        NormalisableRange<float>(-45.0f, 90.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("deg")));

    // Distance in metres. DB is measured at 1 m; distance is synthesised (gain + air LPF).
    layout.add (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::distance, 1 }, "Distance",
        NormalisableRange<float>(0.25f, 10.0f, 0.001f, 0.4f), 1.0f,
        AudioParameterFloatAttributes().withLabel ("m")));

    layout.add (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::outputGain, 1 }, "Output Gain",
        NormalisableRange<float>(-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    return layout;
}

//==============================================================================
void SpatialPannerProcessor::prepareToPlay (double, int)
{
    // Binaural engine preparation (HRIR load/resample, convolvers, delays) lands in Phase 2/3.
}

bool SpatialPannerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Output must be stereo (binaural). Input may be mono or stereo.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::mono()
        || in == juce::AudioChannelSet::stereo();
}

void SpatialPannerProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    // If mono in / stereo out, mirror the mono channel to the right before processing.
    if (numIn == 1 && numOut == 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());

    // Clear any output channels the host handed us beyond the input count.
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    // --- Phase 1: pass-through with output gain. Binaural render replaces this in Phase 3. ---
    const float gain = juce::Decibels::decibelsToGain (
        apvts.getRawParameterValue (ParamID::outputGain)->load());
    buffer.applyGain (gain);
}

//==============================================================================
juce::AudioProcessorEditor* SpatialPannerProcessor::createEditor()
{
    return new SpatialPannerEditor (*this);
}

//==============================================================================
void SpatialPannerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SpatialPannerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpatialPannerProcessor();
}
