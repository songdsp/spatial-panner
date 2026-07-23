#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "dsp/BinauralRenderer.h"
#include "dsp/HrirDatabase.h"
#include "BinaryData.h"
#include <vector>

// Phase 3 verification: the FIR core reproduces an IR from an impulse, and a real
// lateral LISTEN direction images louder + earlier in the ipsilateral ear.

TEST_CASE ("impulse in reproduces the loaded IR", "[render]")
{
    const int L = 8;
    std::vector<float> left  { 1.0f, 0.5f, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    std::vector<float> right { 0.0f, 0.0f, 1.0f,  2.0f, 0.0f, 0.0f, 0.0f, 0.0f };

    BinauralRenderer r;
    r.prepare (48000.0, L);
    r.setImpulseResponse (left.data(), right.data(), L);

    // Run silence first so the swap crossfade (~5 ms) completes; history stays zero.
    std::vector<float> pad (600, 0.0f), pL (600, 0.0f), pR (600, 0.0f);
    r.process (pad.data(), pL.data(), pR.data(), 600);

    // Now a unit impulse: output must reproduce the IR exactly (fade done).
    std::vector<float> in (L, 0.0f); in[0] = 1.0f;
    std::vector<float> oL (L, 0.0f), oR (L, 0.0f);
    r.process (in.data(), oL.data(), oR.data(), L);

    for (int i = 0; i < L; ++i)
    {
        CHECK (oL[i] == Catch::Approx (left[i]).margin (1.0e-5));
        CHECK (oR[i] == Catch::Approx (right[i]).margin (1.0e-5));
    }
}

TEST_CASE ("a right-side direction is louder and earlier in the right ear", "[render]")
{
    HrirDatabase db;
    REQUIRE (db.loadFromBinary (BinaryData::hrir_S001_bin, (size_t) BinaryData::hrir_S001_binSize));
    db.prepare (44100.0);

    const int idx = db.nearestIndex (90.0f, 0.0f);   // hard right
    const auto& p = db.getPoint (idx);
    const int L = db.getWorkingIrLength();

    BinauralRenderer r;
    r.prepare (44100.0, L);
    r.setImpulseResponse (p.left.data(), p.right.data(), L);

    std::vector<float> in (2 * L, 0.0f); in[0] = 1.0f;
    std::vector<float> oL (2 * L, 0.0f), oR (2 * L, 0.0f);
    r.process (in.data(), oL.data(), oR.data(), 2 * L);

    auto energy = [] (const std::vector<float>& x)
    { double e = 0; for (float v : x) e += (double) v * v; return e; };
    auto onset = [] (const std::vector<float>& x)
    {
        double peak = 0; for (float v : x) peak = std::max (peak, (double) std::abs (v));
        for (int i = 0; i < (int) x.size(); ++i)
            if (std::abs (x[i]) > 0.1 * peak) return i;
        return (int) x.size();
    };

    CHECK (energy (oR) > energy (oL));   // ipsilateral (right) ear is louder
    CHECK (onset (oR) <= onset (oL));    // and the wavefront arrives there first
}
