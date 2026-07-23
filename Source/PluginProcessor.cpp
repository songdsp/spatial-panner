#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"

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
void SpatialPannerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    if (! hrir.isLoaded())
        hrir.loadFromBinary (BinaryData::hrir_S001_bin, (size_t) BinaryData::hrir_S001_binSize);

    hrir.prepare (sampleRate);
    renderer.prepare (sampleRate, hrir.getWorkingIrLength());
    distance.prepare (sampleRate, samplesPerBlock);

    monoScratch.assign ((size_t) samplesPerBlock, 0.0f);

    // Start the off-thread interpolated-IR builder at the current position, then load
    // its initial IR so the first block is correct.
    const float az = apvts.getRawParameterValue (ParamID::azimuth)->load();
    const float el = apvts.getRawParameterValue (ParamID::elevation)->load();
    irBuilder.prepare (hrir, az, el);

    const float* L = nullptr; const float* R = nullptr; int len = 0;
    if (irBuilder.tryGetLatest (L, R, len))
        renderer.setImpulseResponse (L, R, len);
}

void SpatialPannerProcessor::releaseResources()
{
    irBuilder.stop();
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

    const int numIn      = getTotalNumInputChannels();
    const int numOut     = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    // A positioned point source is mono: sum whatever the host gave us to one channel.
    // (monoScratch is sized in prepareToPlay; blocks never exceed that.)
    const int n = juce::jmin (numSamples, (int) monoScratch.size());
    std::fill (monoScratch.begin(), monoScratch.begin() + n, 0.0f);
    for (int ch = 0; ch < numIn; ++ch)
    {
        const float* in = buffer.getReadPointer (ch);
        for (int i = 0; i < n; ++i)
            monoScratch[(size_t) i] += in[i];
    }
    if (numIn > 1)
    {
        const float norm = 1.0f / (float) numIn;
        for (int i = 0; i < n; ++i)
            monoScratch[(size_t) i] *= norm;
    }

    // Distance cues on the mono source (before convolution): 1/r gain + air-absorption LPF.
    distance.process (monoScratch.data(), n, apvts.getRawParameterValue (ParamID::distance)->load());

    // Hand the current position to the off-thread builder, and pick up an interpolated
    // IR if one is ready. Both calls are lock-free and allocation-free.
    irBuilder.setTarget (apvts.getRawParameterValue (ParamID::azimuth)->load(),
                         apvts.getRawParameterValue (ParamID::elevation)->load());
    {
        const float* L = nullptr; const float* R = nullptr; int len = 0;
        if (irBuilder.tryGetLatest (L, R, len))
            renderer.setImpulseResponse (L, R, len);
    }

    // Convolve mono -> binaural stereo. Output is always the first two channels.
    if (numOut >= 2 && renderer.isPrepared())
        renderer.process (monoScratch.data(), buffer.getWritePointer (0),
                          buffer.getWritePointer (1), n);

    for (int ch = 2; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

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
