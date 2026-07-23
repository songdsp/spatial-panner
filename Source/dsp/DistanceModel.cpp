#include "DistanceModel.h"
#include <algorithm>

//==============================================================================
namespace
{
    constexpr float kRefDistance = 1.0f;    // HRIRs are measured at 1 m
    constexpr float kMaxCutoff   = 20000.0f;
    constexpr float kMinCutoff   = 1500.0f;
}

float DistanceModel::distanceToGain (float d)
{
    // 1 m (the HRIR measurement distance) is the minimum and plays at unity; beyond it,
    // inverse-distance attenuation. Capped at unity so nothing ever boosts. d in [1,10] -> [0.1,1].
    return std::min (1.0f, kRefDistance / std::max (kRefDistance, d));
}

float DistanceModel::distanceToCutoffHz (float d)
{
    // No extra dulling closer than the reference; roll off with distance beyond it.
    const float c = kMaxCutoff / std::max (1.0f, d);
    return std::clamp (c, kMinCutoff, kMaxCutoff);
}

//==============================================================================
void DistanceModel::prepare (double sr, int maxBlockSize)
{
    sampleRate = sr;

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, maxBlockSize), 1 };
    lpf.prepare (spec);
    lpf.setType (juce::dsp::FirstOrderTPTFilterType::lowpass);

    gain.reset (sr, 0.02);
    cutoff.reset (sr, 0.05);
    reset();
}

void DistanceModel::reset()
{
    lpf.reset();
    gain.setCurrentAndTargetValue (distanceToGain (kRefDistance));
    cutoff.setCurrentAndTargetValue (distanceToCutoffHz (kRefDistance));
    lpf.setCutoffFrequency (cutoff.getCurrentValue());
}

//==============================================================================
void DistanceModel::process (float* mono, int numSamples, float distanceMeters)
{
    gain.setTargetValue (distanceToGain (distanceMeters));
    cutoff.setTargetValue (distanceToCutoffHz (distanceMeters));

    // Cutoff ramps at block granularity (a per-sample tan() would be wasteful).
    lpf.setCutoffFrequency (cutoff.skip (numSamples));

    for (int i = 0; i < numSamples; ++i)
        mono[i] = lpf.processSample (0, mono[i] * gain.getNextValue());
}
