#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "dsp/DistanceModel.h"
#include <vector>
#include <random>

// Phase 5: distance mappings behave, and far sources render quieter + duller than near.

TEST_CASE ("distance gain is unity at 1 m and attenuates beyond, never boosting", "[distance]")
{
    CHECK (DistanceModel::distanceToGain (1.0f)  == Catch::Approx (1.0f));   // 1 m = min = original level
    CHECK (DistanceModel::distanceToGain (2.0f)  == Catch::Approx (0.5f));   // 1/r beyond
    CHECK (DistanceModel::distanceToGain (10.0f) == Catch::Approx (0.1f));
    CHECK (DistanceModel::distanceToGain (4.0f) < DistanceModel::distanceToGain (2.0f));
}

TEST_CASE ("air-absorption cutoff falls with distance, flat inside 1 m", "[distance]")
{
    CHECK (DistanceModel::distanceToCutoffHz (0.5f) == Catch::Approx (20000.0f)); // clamped
    CHECK (DistanceModel::distanceToCutoffHz (1.0f) == Catch::Approx (20000.0f));
    CHECK (DistanceModel::distanceToCutoffHz (2.0f) <  DistanceModel::distanceToCutoffHz (1.0f));
    CHECK (DistanceModel::distanceToCutoffHz (8.0f) <  DistanceModel::distanceToCutoffHz (2.0f));
    CHECK (DistanceModel::distanceToCutoffHz (100.0f) >= 1500.0f);                 // clamp floor
}

static double rms (const std::vector<float>& x, int from)
{
    double e = 0; int c = 0;
    for (int i = from; i < (int) x.size(); ++i) { e += (double) x[(size_t) i] * x[(size_t) i]; ++c; }
    return std::sqrt (e / std::max (1, c));
}

// Crude high-frequency energy proxy: first difference removes low frequencies.
static double hfEnergy (const std::vector<float>& x, int from)
{
    double e = 0;
    for (int i = std::max (1, from); i < (int) x.size(); ++i)
    {
        const double d = (double) x[(size_t) i] - x[(size_t) i - 1];
        e += d * d;
    }
    return e;
}

TEST_CASE ("far renders quieter and duller than near", "[distance]")
{
    const double sr = 44100.0;
    const int N = 8192;

    std::mt19937 rng (1);
    std::normal_distribution<float> gauss (0.0f, 1.0f);
    std::vector<float> noise (N);
    for (auto& s : noise) s = gauss (rng);

    auto run = [&] (float d)
    {
        DistanceModel m;
        m.prepare (sr, N);
        auto buf = noise;
        m.process (buf.data(), N, d);
        return buf;
    };

    const auto near = run (1.0f);
    const auto far  = run (8.0f);

    // Measure the settled second half (smoothers have converged).
    CHECK (rms (far, N / 2) < rms (near, N / 2));           // quieter
    // Compare timbre independent of level: HF fraction of total energy.
    const double nearHF = hfEnergy (near, N / 2) / (rms (near, N / 2) * rms (near, N / 2));
    const double farHF  = hfEnergy (far,  N / 2) / (rms (far,  N / 2) * rms (far,  N / 2));
    CHECK (farHF < nearHF);                                 // duller (relatively less HF)
}
