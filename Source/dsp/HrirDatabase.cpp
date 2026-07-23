#include "HrirDatabase.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>
#include <cstring>

//==============================================================================
namespace
{
    // Direction (az,el) in degrees -> unit vector. front=+y, right=+x, up=+z.
    std::array<float, 3> toVector (float azDeg, float elDeg)
    {
        const float az = juce::degreesToRadians (azDeg);
        const float el = juce::degreesToRadians (elDeg);
        const float ce = std::cos (el);
        return { ce * std::sin (az), ce * std::cos (az), std::sin (el) };
    }
}

//==============================================================================
bool HrirDatabase::loadFromBinary (const void* data, size_t sizeBytes)
{
    source.clear();
    working.clear();
    rings.clear();

    if (data == nullptr || sizeBytes < 16)
        return false;

    const auto* bytes = static_cast<const uint8_t*> (data);
    size_t pos = 0;

    auto readU32 = [&] (uint32_t& out) -> bool
    {
        if (pos + 4 > sizeBytes) return false;
        std::memcpy (&out, bytes + pos, 4);           // blob is little-endian; hosts are LE
        pos += 4;
        return true;
    };
    auto readF32 = [&] (float& out) -> bool
    {
        if (pos + 4 > sizeBytes) return false;
        std::memcpy (&out, bytes + pos, 4);
        pos += 4;
        return true;
    };

    if (std::memcmp (bytes, "SPH1", 4) != 0)
        return false;
    pos += 4;

    uint32_t numPoints = 0, irLength = 0, sampleRate = 0;
    if (! readU32 (numPoints) || ! readU32 (irLength) || ! readU32 (sampleRate))
        return false;
    if (numPoints == 0 || irLength == 0 || sampleRate == 0)
        return false;

    sourceSampleRate = (double) sampleRate;
    sourceIrLength   = (int) irLength;

    source.reserve (numPoints);
    for (uint32_t i = 0; i < numPoints; ++i)
    {
        Point p;
        if (! readF32 (p.azimuth) || ! readF32 (p.elevation))
            return false;

        p.left.resize (irLength);
        p.right.resize (irLength);
        const size_t irBytes = (size_t) irLength * 4;
        if (pos + 2 * irBytes > sizeBytes)
            return false;
        std::memcpy (p.left.data(),  bytes + pos, irBytes); pos += irBytes;
        std::memcpy (p.right.data(), bytes + pos, irBytes); pos += irBytes;
        source.push_back (std::move (p));
    }

    return true;
}

//==============================================================================
void HrirDatabase::prepare (double hostSampleRate)
{
    working.clear();
    if (source.empty())
        return;

    const bool sameRate = std::abs (hostSampleRate - sourceSampleRate) < 1.0e-6;

    if (sameRate || hostSampleRate <= 0.0)
    {
        working = source;
        workingIrLength = sourceIrLength;
    }
    else
    {
        // One-shot offline resample of each ear (both ears equally, so the baked
        // interaural delay is preserved). speedRatio = inputRate / outputRate.
        const double ratio = sourceSampleRate / hostSampleRate;
        workingIrLength = (int) std::ceil (sourceIrLength / ratio);

        std::vector<float> padded ((size_t) sourceIrLength + 8, 0.0f);
        juce::LagrangeInterpolator interp;

        auto resample = [&] (const std::vector<float>& in, std::vector<float>& out)
        {
            std::copy (in.begin(), in.end(), padded.begin());
            std::fill (padded.begin() + sourceIrLength, padded.end(), 0.0f);
            out.assign ((size_t) workingIrLength, 0.0f);
            interp.reset();
            interp.process (ratio, padded.data(), out.data(), workingIrLength);
        };

        working.reserve (source.size());
        for (const auto& s : source)
        {
            Point p;
            p.azimuth = s.azimuth;
            p.elevation = s.elevation;
            resample (s.left,  p.left);
            resample (s.right, p.right);
            working.push_back (std::move (p));
        }
    }

    buildRings();
}

//==============================================================================
void HrirDatabase::buildRings()
{
    rings.clear();
    if (working.empty())
        return;

    // Unique elevations, ascending.
    std::vector<float> els;
    for (const auto& p : working)
        if (std::find_if (els.begin(), els.end(),
                          [&] (float e) { return std::abs (e - p.elevation) < 1.0e-3f; }) == els.end())
            els.push_back (p.elevation);
    std::sort (els.begin(), els.end());

    for (float e : els)
    {
        Ring ring { e, {} };
        for (int i = 0; i < (int) working.size(); ++i)
            if (std::abs (working[(size_t) i].elevation - e) < 1.0e-3f)
                ring.pointIndices.push_back (i);

        std::sort (ring.pointIndices.begin(), ring.pointIndices.end(),
                   [&] (int a, int b) { return working[(size_t) a].azimuth < working[(size_t) b].azimuth; });
        rings.push_back (std::move (ring));
    }
}

//==============================================================================
int HrirDatabase::nearestIndex (float azimuthDeg, float elevationDeg) const
{
    if (working.empty())
        return -1;

    const auto q = toVector (azimuthDeg, elevationDeg);
    int best = 0;
    float bestDot = -2.0f;
    for (int i = 0; i < (int) working.size(); ++i)
    {
        const auto v = toVector (working[(size_t) i].azimuth, working[(size_t) i].elevation);
        const float dot = q[0]*v[0] + q[1]*v[1] + q[2]*v[2];
        if (dot > bestDot)
        {
            bestDot = dot;
            best = i;
        }
    }
    return best;
}
