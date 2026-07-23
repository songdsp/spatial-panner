#pragma once

#include <juce_core/juce_core.h>
#include <vector>

//==============================================================================
// HrirDatabase — loads the offline-baked single-subject HRIR set (see
// tools/bake_hrir.py) and serves directions to the renderer.
//
// Blob format ("SPH1", little-endian):
//     char   magic[4] = "SPH1"
//     uint32 numPoints, irLength, sampleRate
//     numPoints * { float32 azimuth, elevation; float32 L[irLength], R[irLength] }
//
// LISTEN note: the interaural delay is baked into the L/R waveforms (the .mat ITD
// field is 0), so rendering is a plain pair of convolutions — no separate ITD delay.
//==============================================================================
class HrirDatabase
{
public:
    struct Point
    {
        float azimuth = 0.0f;    // deg; 0 = front, +90 = right, -90 = left, +-180 = back
        float elevation = 0.0f;  // deg; +90 = above
        std::vector<float> left;
        std::vector<float> right;
    };

    HrirDatabase() = default;

    // Parse a baked blob (e.g. BinaryData). Returns false on malformed input.
    bool loadFromBinary (const void* data, size_t sizeBytes);

    // Build the working set at the host sample rate (resamples if needed). Call after load.
    void prepare (double hostSampleRate);

    bool   isLoaded()          const { return ! source.empty(); }
    int    getNumPoints()      const { return (int) working.size(); }
    double getSourceSampleRate() const { return sourceSampleRate; }
    int    getSourceIrLength() const { return sourceIrLength; }
    int    getWorkingIrLength() const { return workingIrLength; }

    const Point& getPoint (int index) const { return working[(size_t) index]; }

    // Nearest measured direction by great-circle distance (azimuth wrap handled).
    // Returns -1 if the database is empty.
    int nearestIndex (float azimuthDeg, float elevationDeg) const;

    // Elevation-ring index (feeds Phase 4 bilinear interpolation).
    struct Ring { float elevation; std::vector<int> pointIndices; }; // indices sorted by azimuth
    const std::vector<Ring>& getRings() const { return rings; }

private:
    void buildRings();

    std::vector<Point> source;   // as loaded, at sourceSampleRate
    std::vector<Point> working;  // resampled to the host rate (== source if rates match)
    std::vector<Ring>  rings;     // built over the working set

    double sourceSampleRate = 0.0;
    int    sourceIrLength = 0;
    int    workingIrLength = 0;
};
