#include "HrirInterpolator.h"
#include <algorithm>
#include <cmath>

//==============================================================================
namespace
{
    // x mapped into [0, 360).
    inline float wrap360 (float x)
    {
        float r = std::fmod (x, 360.0f);
        if (r < 0.0f) r += 360.0f;
        return r;
    }
}

//==============================================================================
void HrirInterpolator::prepare (const HrirDatabase& database)
{
    db = &database;
    irLength = database.getWorkingIrLength();
    blendAligned.assign ((size_t) std::max (1, irLength), 0.0f);
}

//==============================================================================
float HrirInterpolator::onsetDelay (const float* ir, int len)
{
    float peak = 0.0f;
    for (int n = 0; n < len; ++n)
        peak = std::max (peak, std::abs (ir[n]));
    if (peak <= 0.0f)
        return 0.0f;

    const float thresh = 0.15f * peak;
    for (int n = 0; n < len; ++n)
        if (std::abs (ir[n]) >= thresh)
            return (float) n;
    return 0.0f;
}

namespace
{
    // Robust bulk-delay estimate for alignment: the envelope-peak index, minus a fixed
    // pre-roll so the leading edge survives. A threshold onset is unreliable on
    // contralateral (shadowed, diffuse, low-level) IRs; the peak is stable for both ears.
    constexpr int kPreRoll = 16;

    int bulkDelay (const float* ir, int len)
    {
        int peakIdx = 0;
        float peak = 0.0f;
        for (int n = 0; n < len; ++n)
        {
            const float a = std::abs (ir[n]);
            if (a > peak) { peak = a; peakIdx = n; }
        }
        return std::max (0, peakIdx - kPreRoll);
    }
}

//==============================================================================
HrirInterpolator::AzBracket
HrirInterpolator::azimuthBracket (const HrirDatabase::Ring& ring, float azDeg) const
{
    const auto& pts = ring.pointIndices;
    const int m = (int) pts.size();
    if (m <= 1)
        return { pts[0], pts[0], 0.0f };

    auto azOf = [&] (int k) { return db->getPoint (pts[(size_t) k]).azimuth; };

    for (int k = 0; k < m; ++k)
    {
        const float lo = azOf (k);
        const float hi = azOf ((k + 1) % m);
        const float span = wrap360 (hi - lo);
        if (span <= 0.0f)
            continue;
        const float d = wrap360 (azDeg - lo);
        if (d <= span + 1.0e-3f)
            return { pts[(size_t) k], pts[(size_t) ((k + 1) % m)], d / span };
    }
    return { pts[0], pts[0], 0.0f };
}

//==============================================================================
void HrirInterpolator::buildEar (float* out, bool useLeft,
                                 const int (&idx)[4], const float (&w)[4], int count)
{
    std::fill (blendAligned.begin(), blendAligned.end(), 0.0f);
    float dInterp = 0.0f;

    for (int k = 0; k < count; ++k)
    {
        if (w[k] <= 0.0f)
            continue;

        const auto& p = db->getPoint (idx[k]);
        const float* ir = (useLeft ? p.left : p.right).data();

        const int shift = bulkDelay (ir, irLength);   // robust integer bulk-delay removal
        for (int n = 0; n < irLength; ++n)
        {
            const int src = n + shift;
            blendAligned[(size_t) n] += w[k] * (src < irLength ? ir[src] : 0.0f);
        }
        dInterp += w[k] * (float) shift;
    }

    // Re-apply the interpolated onset delay as a fractional (linear) shift.
    const int i = (int) std::floor (dInterp);
    const float f = dInterp - (float) i;
    for (int n = 0; n < irLength; ++n)
    {
        const int n0 = n - i;
        const int n1 = n - i - 1;
        const float a = (n0 >= 0 && n0 < irLength) ? blendAligned[(size_t) n0] : 0.0f;
        const float b = (n1 >= 0 && n1 < irLength) ? blendAligned[(size_t) n1] : 0.0f;
        out[n] = (1.0f - f) * a + f * b;
    }
}

//==============================================================================
void HrirInterpolator::build (float azDeg, float elDeg, float* outL, float* outR)
{
    jassert (isReady());
    const auto& rings = db->getRings();
    const int nr = (int) rings.size();

    // 1. Elevation bracket (rings are ascending in elevation).
    int loR = 0, hiR = 0;
    float we = 0.0f;   // weight toward the higher ring
    if (elDeg <= rings.front().elevation)      { loR = hiR = 0; }
    else if (elDeg >= rings.back().elevation)  { loR = hiR = nr - 1; }
    else
    {
        for (int r = 0; r < nr - 1; ++r)
            if (elDeg >= rings[(size_t) r].elevation && elDeg < rings[(size_t) (r + 1)].elevation)
            {
                loR = r; hiR = r + 1;
                const float e0 = rings[(size_t) r].elevation;
                const float e1 = rings[(size_t) (r + 1)].elevation;
                we = (elDeg - e0) / (e1 - e0);
                break;
            }
    }

    // 2. Azimuth bracket within each ring.
    const auto bLo = azimuthBracket (rings[(size_t) loR], azDeg);
    const auto bHi = azimuthBracket (rings[(size_t) hiR], azDeg);

    // 3. Four bilinear weights (elevation x azimuth).
    const int   idx[4] = { bLo.a, bLo.b, bHi.a, bHi.b };
    const float w[4]   = { (1.0f - we) * (1.0f - bLo.w),
                           (1.0f - we) * bLo.w,
                           we * (1.0f - bHi.w),
                           we * bHi.w };

    buildEar (outL, true,  idx, w, 4);
    buildEar (outR, false, idx, w, 4);
}
