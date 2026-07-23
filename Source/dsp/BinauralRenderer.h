#pragma once

#include <vector>

//==============================================================================
// BinauralRenderer — renders a mono source to a binaural stereo pair by convolving
// it with a left/right HRIR. The LISTEN interaural delay is baked into the IR
// waveforms, so this is simply two FIR convolutions; there is no separate ITD line.
//
// Direct-form FIR with a power-of-two circular history buffer (fast index masking).
// The active IR is double-buffered against a "previous" set so a filter swap can
// crossfade over a few ms instead of clicking. All allocation happens in prepare();
// setImpulseResponse() and process() are allocation- and lock-free.
//==============================================================================
class BinauralRenderer
{
public:
    BinauralRenderer() = default;

    // Allocate for the given IR length. Clears history and coefficients.
    void prepare (double sampleRate, int irLength);

    // Copy a new L/R IR into the active set and start a crossfade from the old one.
    // len must equal the prepared IR length. Pointers are consumed immediately.
    void setImpulseResponse (const float* left, const float* right, int len);

    // Convolve monoIn -> (outLeft, outRight). Buffers may not alias monoIn.
    void process (const float* monoIn, float* outLeft, float* outRight, int numSamples);

    void reset();

    int getIrLength()   const { return irLength; }
    bool isPrepared()   const { return convLength > 0; }

private:
    void convolveOneSample (const std::vector<float>& hL, const std::vector<float>& hR,
                            float& yL, float& yR) const;

    int irLength   = 0;   // logical IR length (== database working length)
    int convLength = 0;   // padded to a power of two
    int mask       = 0;   // convLength - 1

    std::vector<float> history;   // circular, size convLength
    int writePos = 0;

    std::vector<float> activeL, activeR;   // current filter (zero-padded to convLength)
    std::vector<float> prevL,   prevR;     // filter being faded out

    int fadeSamples   = 0;   // total crossfade length
    int fadeRemaining = 0;   // >0 while crossfading prev -> active
};
