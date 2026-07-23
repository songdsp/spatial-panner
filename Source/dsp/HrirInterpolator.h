#pragma once

#include "HrirDatabase.h"
#include <vector>

//==============================================================================
// HrirInterpolator — turns a continuous (azimuth, elevation) into a smoothly
// interpolated HRIR pair over the irregular LISTEN grid.
//
// The interaural delay is baked into the LISTEN waveforms, so a naive linear blend
// of two IRs at different directions would comb-filter (summing impulses at
// different time offsets). Instead this does a DELAY-DECOMPOSED blend:
//   1. bracket the target by elevation ring, then by azimuth within each ring (wrap-aware)
//   2. per ear, estimate each neighbour IR's onset delay and time-align it to zero
//   3. blend the aligned (delay-free) filters with the 4 bilinear weights
//   4. interpolate the per-ear onset delay separately and re-apply it as a fractional delay
// Doing L and R independently interpolates the ITD correctly.
//
// build() is single-threaded (the async worker calls it); it uses preallocated
// scratch and does not allocate after prepare().
//==============================================================================
class HrirInterpolator
{
public:
    HrirInterpolator() = default;

    void prepare (const HrirDatabase& database);

    int  getIrLength() const { return irLength; }
    bool isReady()     const { return db != nullptr && irLength > 0; }

    // Fill outL/outR (each length getIrLength()) with the interpolated pair.
    void build (float azimuthDeg, float elevationDeg, float* outL, float* outR);

    // --- exposed for testing ---
    static float onsetDelay (const float* ir, int len);   // first strong sample index

private:
    struct AzBracket { int a = 0, b = 0; float w = 0.0f; };  // point indices + weight toward b
    AzBracket azimuthBracket (const HrirDatabase::Ring& ring, float azDeg) const;

    void buildEar (float* out, bool useLeft,
                   const int (&idx)[4], const float (&w)[4], int count);

    const HrirDatabase* db = nullptr;
    int irLength = 0;

    std::vector<float> blendAligned;   // scratch, size irLength
};
