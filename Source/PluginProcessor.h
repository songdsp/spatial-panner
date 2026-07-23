#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

#include "dsp/HrirDatabase.h"
#include "dsp/HrirInterpolator.h"
#include "dsp/AsyncIrBuilder.h"
#include "dsp/BinauralRenderer.h"
#include "dsp/DistanceModel.h"
#include "dsp/ModulationEngine.h"

//==============================================================================
// Spatial Panner — real-time binaural (HRIR) panner.
//
// Phase 1 skeleton: full parameter model + bus layout + host plumbing, audio is
// a straight pass-through for now. Binaural rendering lands in Phase 3.
//==============================================================================
class SpatialPannerProcessor : public juce::AudioProcessor
{
public:
    SpatialPannerProcessor();
    ~SpatialPannerProcessor() override = default;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==============================================================================
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==============================================================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Parameter IDs — string constants so the editor and tests share one source of truth.
    struct ParamID
    {
        static constexpr const char* azimuth    = "azimuth";
        static constexpr const char* elevation  = "elevation";
        static constexpr const char* distance   = "distance";
        static constexpr const char* outputGain = "outputGain";

        // Modulation: three LFOs (0=azimuth, 1=elevation, 2=distance).
        static constexpr const char* lfoAmount[3] = { "lfo1Amount", "lfo2Amount", "lfo3Amount" };
        static constexpr const char* lfoRateHz[3] = { "lfo1RateHz", "lfo2RateHz", "lfo3RateHz" };
        static constexpr const char* lfoDiv[3]    = { "lfo1Div",    "lfo2Div",    "lfo3Div"    };
        static constexpr const char* lfoBipolar   = "lfoBipolar";  // global polarity
        static constexpr const char* lfoSync      = "lfoSync";     // global free/sync
    };

    juce::AudioProcessorValueTreeState apvts;

    // Display-only snapshot for the editor's spatial view (written once per block).
    struct Viz
    {
        std::atomic<float> az { 0.0f }, el { 0.0f }, dist { 1.0f };   // effective (base + LFO)
        std::atomic<float> level { 0.0f }, width { 0.0f }, flat { 0.0f }, transient { 0.0f };
    };
    Viz viz;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    HrirDatabase     hrir;
    AsyncIrBuilder   irBuilder;   // off-thread interpolated-IR builder
    BinauralRenderer renderer;
    DistanceModel    distance;
    ModulationEngine modEngine;

    std::vector<float> monoScratch;   // input summed to mono (sized in prepareToPlay)
    float prevLevel = 0.0f, transientEnv = 0.0f;   // input-analysis state

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpatialPannerProcessor)
};
