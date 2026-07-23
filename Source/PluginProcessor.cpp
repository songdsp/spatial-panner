#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"
#include <array>
#include <cmath>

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

    // Distance in metres. The HRIRs are measured at 1 m, so 1 m is the minimum (unity level);
    // greater distances are synthesised (attenuation + air-absorption LPF).
    layout.add (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::distance, 1 }, "Distance",
        NormalisableRange<float>(1.0f, 10.0f, 0.01f, 0.5f), 1.0f,
        AudioParameterFloatAttributes().withLabel ("m")));

    layout.add (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::outputGain, 1 }, "Output Gain",
        NormalisableRange<float>(-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    // --- Modulation: 3 LFOs (azimuth / elevation / distance) ---
    StringArray divisions;
    for (int d = 0; d < ModulationEngine::numDivisions(); ++d)
        divisions.add (ModulationEngine::divisionName (d));

    const char* lfoNames[3]  = { "LFO Azimuth", "LFO Elevation", "LFO Distance" };
    const float amtMax[3]    = { 180.0f, 90.0f, 6.0f };   // swing magnitude per param's units
    const char* amtUnit[3]   = { "deg", "deg", "m" };
    const float amtStep[3]   = { 0.1f, 0.1f, 0.01f };

    for (int i = 0; i < 3; ++i)
    {
        layout.add (std::make_unique<AudioParameterFloat>(
            ParameterID { ParamID::lfoAmount[i], 1 }, String (lfoNames[i]) + " Amount",
            NormalisableRange<float>(0.0f, amtMax[i], amtStep[i]), 0.0f,
            AudioParameterFloatAttributes().withLabel (amtUnit[i])));

        layout.add (std::make_unique<AudioParameterFloat>(
            ParameterID { ParamID::lfoRateHz[i], 1 }, String (lfoNames[i]) + " Rate",
            NormalisableRange<float>(0.1f, 17.0f, 0.01f, 0.5f), 1.0f,
            AudioParameterFloatAttributes().withLabel ("Hz")));

        layout.add (std::make_unique<AudioParameterChoice>(
            ParameterID { ParamID::lfoDiv[i], 1 }, String (lfoNames[i]) + " Division",
            divisions, ModulationEngine::defaultDivisionIndex()));
    }

    layout.add (std::make_unique<AudioParameterBool>(
        ParameterID { ParamID::lfoBipolar, 1 }, "LFO Polarity (Bipolar)", true));
    layout.add (std::make_unique<AudioParameterBool>(
        ParameterID { ParamID::lfoSync, 1 }, "LFO Tempo Sync", false));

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
    modEngine.prepare (sampleRate);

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

    // --- Input analysis for the spatial view (display-only) ---
    {
        double ms = 0.0;
        for (int i = 0; i < n; ++i) ms += (double) monoScratch[(size_t) i] * monoScratch[(size_t) i];
        const float rms   = (float) std::sqrt (ms / juce::jmax (1, n));
        const float level = juce::jlimit (0.0f, 1.0f, rms * 4.0f);

        float width = 0.0f;   // side/(mid+side) energy — 0 = mono, →1 = wide
        if (numIn >= 2)
        {
            const float* L = buffer.getReadPointer (0);
            const float* R = buffer.getReadPointer (1);
            double mid = 0.0, side = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]);
                mid += (double) m * m; side += (double) s * s;
            }
            width = (float) (side / (mid + side + 1.0e-9));
        }

        // Noisiness proxy (no FFT): high-freq (first-difference) energy vs total.
        double hf = 0.0, tot = 0.0;
        for (int i = 1; i < n; ++i) { const float d = monoScratch[(size_t) i] - monoScratch[(size_t) i-1]; hf += (double) d * d; }
        for (int i = 0; i < n; ++i) tot += (double) monoScratch[(size_t) i] * monoScratch[(size_t) i];
        const float flat = juce::jlimit (0.0f, 1.0f, (float) (hf / (tot + 1.0e-9)) * 0.5f);

        const float flux = juce::jmax (0.0f, level - prevLevel);
        prevLevel = level;
        transientEnv = juce::jmax (transientEnv * 0.85f, flux * 3.0f);

        viz.level.store (level, std::memory_order_relaxed);
        viz.width.store (width, std::memory_order_relaxed);
        viz.flat.store  (flat,  std::memory_order_relaxed);
        viz.transient.store (juce::jlimit (0.0f, 1.0f, transientEnv), std::memory_order_relaxed);
    }

    // --- Modulation: evaluate the 3 LFOs and offset the base positions ---
    ModulationEngine::Transport tr;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())         tr.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) tr.ppq = *ppq;
            tr.playing = pos->getIsPlaying();
        }

    auto raw = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const std::array<float,3> amount { raw (ParamID::lfoAmount[0]), raw (ParamID::lfoAmount[1]), raw (ParamID::lfoAmount[2]) };
    const std::array<float,3> rateHz { raw (ParamID::lfoRateHz[0]), raw (ParamID::lfoRateHz[1]), raw (ParamID::lfoRateHz[2]) };
    const std::array<int,3>   div    { (int) raw (ParamID::lfoDiv[0]), (int) raw (ParamID::lfoDiv[1]), (int) raw (ParamID::lfoDiv[2]) };
    const bool bipolar = raw (ParamID::lfoBipolar) > 0.5f;
    const bool sync    = raw (ParamID::lfoSync)    > 0.5f;

    const auto off = modEngine.processBlock (n, amount, rateHz, div, sync, bipolar, tr);

    // Azimuth is passed through unwrapped: the interpolator maps any angle onto the
    // ring, so +180 and -180 render the same position but remain two distinct values
    // (no fold/jump at the endpoints). Elevation/distance clamp to their ranges.
    const float effAz   = raw (ParamID::azimuth) + off.az;
    const float effEl   = juce::jlimit (-45.0f, 90.0f, raw (ParamID::elevation) + off.el);
    const float effDist = juce::jlimit (1.0f, 10.0f,   raw (ParamID::distance)  + off.dist);

    viz.az.store   (effAz,   std::memory_order_relaxed);
    viz.el.store   (effEl,   std::memory_order_relaxed);
    viz.dist.store (effDist, std::memory_order_relaxed);

    // Distance cues on the mono source (before convolution): 1/r gain + air-absorption LPF.
    distance.process (monoScratch.data(), n, effDist);

    // Hand the modulated position to the off-thread builder; pick up a ready IR (lock-free).
    irBuilder.setTarget (effAz, effEl);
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
