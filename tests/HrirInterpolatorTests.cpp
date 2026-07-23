#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "dsp/HrirDatabase.h"
#include "dsp/HrirInterpolator.h"
#include "dsp/AsyncIrBuilder.h"
#include "BinaryData.h"
#include <juce_core/juce_core.h>
#include <vector>
#include <cmath>

static HrirDatabase makeDb()
{
    HrirDatabase db;
    REQUIRE (db.loadFromBinary (BinaryData::hrir_S001_bin, (size_t) BinaryData::hrir_S001_binSize));
    db.prepare (44100.0);
    return db;
}

static double correlation (const std::vector<float>& a, const float* b, int n)
{
    double sa = 0, sb = 0;
    for (int i = 0; i < n; ++i) { sa += a[(size_t) i]; sb += b[i]; }
    const double ma = sa / n, mb = sb / n;
    double num = 0, da = 0, db_ = 0;
    for (int i = 0; i < n; ++i)
    {
        const double x = a[(size_t) i] - ma, y = b[i] - mb;
        num += x * y; da += x * x; db_ += y * y;
    }
    return num / std::sqrt (da * db_ + 1e-20);
}

TEST_CASE ("build at an exact grid point reproduces that IR", "[interp]")
{
    auto db = makeDb();
    HrirInterpolator interp;
    interp.prepare (db);
    const int L = db.getWorkingIrLength();

    const auto& src = db.getPoint (db.nearestIndex (90.0f, 0.0f));   // az 90, el 0 is measured
    std::vector<float> oL (L), oR (L);
    interp.build (90.0f, 0.0f, oL.data(), oR.data());

    CHECK (correlation (oL, src.left.data(),  L) == Catch::Approx (1.0).margin (0.02));
    CHECK (correlation (oR, src.right.data(), L) == Catch::Approx (1.0).margin (0.02));
}

// Robust ITD: cross-correlation lag between L and R (positive => L lags R => source on right).
static int itdLag (const std::vector<float>& l, const std::vector<float>& r, int n)
{
    int bestLag = 0; double best = -1e30;
    for (int lag = -64; lag <= 64; ++lag)
    {
        double acc = 0;
        for (int i = 0; i < n; ++i)
        {
            const int j = i - lag;
            if (j >= 0 && j < n) acc += (double) l[(size_t) i] * r[(size_t) j];
        }
        if (acc > best) { best = acc; bestLag = lag; }
    }
    return bestLag;
}

TEST_CASE ("ITD grows monotonically as the source moves to the right", "[interp]")
{
    auto db = makeDb();
    HrirInterpolator interp;
    interp.prepare (db);
    const int L = db.getWorkingIrLength();
    std::vector<float> oL (L), oR (L);

    int prevItd = -1000;   // lag(L,R): rises 0 -> +32 as az -> +90 (left ear increasingly delayed)
    for (float az = 0.0f; az <= 90.0f; az += 7.5f)   // includes off-grid angles
    {
        interp.build (az, 0.0f, oL.data(), oR.data());
        const int itd = itdLag (oL, oR, L);
        CHECK (itd >= prevItd - 2);   // non-decreasing (2-sample slack)
        prevItd = itd;
    }
    CHECK (prevItd > 0);   // at hard right, the left ear clearly lags
}

TEST_CASE ("off-grid azimuth interpolates between neighbours", "[interp]")
{
    auto db = makeDb();
    HrirInterpolator interp;
    interp.prepare (db);
    const int L = db.getWorkingIrLength();
    std::vector<float> oL (L), oR (L);

    // 82.5 deg sits between measured 75 and 90; its right-ear onset should lie between theirs.
    auto onsetAt = [&] (float az)
    {
        interp.build (az, 0.0f, oL.data(), oR.data());
        return HrirInterpolator::onsetDelay (oR.data(), L);
    };
    const float o75 = onsetAt (75.0f), o90 = onsetAt (90.0f), oMid = onsetAt (82.5f);
    const float lo = std::min (o75, o90), hi = std::max (o75, o90);
    CHECK (oMid >= lo - 1.0f);
    CHECK (oMid <= hi + 1.0f);
}

TEST_CASE ("azimuth wrap across +-180 produces a valid IR", "[interp]")
{
    auto db = makeDb();
    HrirInterpolator interp;
    interp.prepare (db);
    const int L = db.getWorkingIrLength();
    std::vector<float> oL (L), oR (L);

    interp.build (175.0f, 0.0f, oL.data(), oR.data());   // between measured 165 and -180
    double e = 0;
    for (int i = 0; i < L; ++i) { e += oL[(size_t) i] * oL[(size_t) i] + oR[(size_t) i] * oR[(size_t) i];
                                   REQUIRE (std::isfinite (oL[(size_t) i])); }
    CHECK (e > 0.0);
}

TEST_CASE ("async builder publishes an IR that matches a direct build", "[interp][async]")
{
    auto db = makeDb();
    HrirInterpolator ref;
    ref.prepare (db);
    const int L = db.getWorkingIrLength();
    std::vector<float> rL (L), rR (L);
    ref.build (30.0f, 15.0f, rL.data(), rR.data());

    AsyncIrBuilder builder;
    builder.prepare (db, 30.0f, 15.0f);   // builds initial synchronously + publishes

    const float* L0 = nullptr; const float* R0 = nullptr; int len = 0;
    REQUIRE (builder.tryGetLatest (L0, R0, len));   // initial IR available immediately
    REQUIRE (len == L);
    for (int i = 0; i < L; ++i)
    {
        CHECK (L0[i] == Catch::Approx (rL[(size_t) i]).margin (1e-6));
        CHECK (R0[i] == Catch::Approx (rR[(size_t) i]).margin (1e-6));
    }

    // Now exercise the worker: move the target and wait for a fresh build.
    builder.setTarget (-45.0f, 0.0f);
    const float* L1 = nullptr; const float* R1 = nullptr;
    bool got = false;
    for (int tries = 0; tries < 200 && ! got; ++tries)   // up to ~2 s
    {
        got = builder.tryGetLatest (L1, R1, len);
        if (! got) juce::Thread::sleep (10);
    }
    CHECK (got);
    builder.stop();
}
