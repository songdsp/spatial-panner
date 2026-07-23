#pragma once

#include <juce_dsp/juce_dsp.h>

//==============================================================================
// DistanceModel — cheap distance cues layered on top of the (1 m) HRIR set:
//   * inverse-distance gain (1/r, reference 1 m)
//   * air absorption: a one-pole low-pass whose cutoff falls with distance
//
// Applied to the mono source before convolution (propagation happens before the
// ear), so it costs one filter instead of two. Gain and cutoff are smoothed to
// avoid zipper when the distance parameter moves.
//==============================================================================
class DistanceModel
{
public:
    DistanceModel() = default;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    // Apply gain + air-absorption for the given distance to a mono block in place.
    void process (float* mono, int numSamples, float distanceMeters);

    // --- mappings (static, for testing) ---
    static float distanceToGain (float d);       // linear gain
    static float distanceToCutoffHz (float d);   // low-pass cutoff

private:
    juce::dsp::FirstOrderTPTFilter<float> lpf;
    juce::SmoothedValue<float> gain, cutoff;
    double sampleRate = 44100.0;
};
