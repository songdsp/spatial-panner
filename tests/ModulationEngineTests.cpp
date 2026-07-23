#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "dsp/ModulationEngine.h"
#include <array>
#include <cmath>

// Phase 6: the LFOs oscillate with the right depth/polarity, and tempo-sync maps
// note divisions to the correct frequency.

static ModulationEngine::Offsets step (ModulationEngine& m, int n,
                                       std::array<float,3> amt, std::array<float,3> hz,
                                       bool sync, bool bip)
{
    ModulationEngine::Transport t;   // not playing -> free-running phase
    return m.processBlock (n, amt, hz, {{9,9,9}}, sync, bip, t);
}

TEST_CASE ("bipolar LFO swings between -amount and +amount", "[mod]")
{
    ModulationEngine m; m.prepare (48000.0);
    const std::array<float,3> amt {{ 90.0f, 0.0f, 0.0f }};
    const std::array<float,3> hz  {{ 2.0f, 1.0f, 1.0f }};

    float lo = 1e9f, hi = -1e9f;
    for (int b = 0; b < 2000; ++b)   // ~1 s at 24-sample blocks, several cycles
    {
        const auto o = step (m, 24, amt, hz, false, true);
        lo = std::min (lo, o.az); hi = std::max (hi, o.az);
    }
    CHECK (hi == Catch::Approx (90.0f).margin (2.0f));
    CHECK (lo == Catch::Approx (-90.0f).margin (2.0f));
}

TEST_CASE ("unipolar LFO stays between 0 and +amount (upward only)", "[mod]")
{
    ModulationEngine m; m.prepare (48000.0);
    const std::array<float,3> amt {{ 0.0f, 0.0f, 6.0f }};
    const std::array<float,3> hz  {{ 1.0f, 1.0f, 3.0f }};

    float lo = 1e9f, hi = -1e9f;
    for (int b = 0; b < 2000; ++b)
    {
        const auto o = step (m, 24, amt, hz, false, false);
        lo = std::min (lo, o.dist); hi = std::max (hi, o.dist);
    }
    CHECK (lo >= -0.01f);
    CHECK (hi == Catch::Approx (6.0f).margin (0.2f));
}

TEST_CASE ("zero amount produces no modulation", "[mod]")
{
    ModulationEngine m; m.prepare (44100.0);
    for (int b = 0; b < 100; ++b)
    {
        const auto o = step (m, 64, {{0,0,0}}, {{5,5,5}}, false, true);
        CHECK (o.az == 0.0f); CHECK (o.el == 0.0f); CHECK (o.dist == 0.0f);
    }
}

TEST_CASE ("tempo-sync maps note divisions to frequency", "[mod]")
{
    // 120 BPM = 2 beats/s. 1/4 note = 1 beat -> 2 Hz; 1/8 = 0.5 beat -> 4 Hz; 1 bar = 4 beats -> 0.5 Hz.
    const int q  = ModulationEngine::defaultDivisionIndex();       // "1/4"
    REQUIRE (std::string (ModulationEngine::divisionName (q)) == "1/4");
    CHECK (ModulationEngine::syncFrequency (120.0, q) == Catch::Approx (2.0));

    // find "1/8" and "1"
    int e8 = -1, bar = -1;
    for (int i = 0; i < ModulationEngine::numDivisions(); ++i)
    {
        const std::string nm = ModulationEngine::divisionName (i);
        if (nm == "1/8") e8 = i;
        if (nm == "1")   bar = i;
    }
    REQUIRE ((e8 >= 0 && bar >= 0));
    CHECK (ModulationEngine::syncFrequency (120.0, e8)  == Catch::Approx (4.0));
    CHECK (ModulationEngine::syncFrequency (120.0, bar) == Catch::Approx (0.5));
}

TEST_CASE ("synced LFO phase-locks to transport position", "[mod]")
{
    ModulationEngine m; m.prepare (48000.0);
    ModulationEngine::Transport t; t.bpm = 120.0; t.playing = true;

    // At ppq = 0 (bar start), a 1-beat LFO is at phase 0 -> sin = 0.
    t.ppq = 0.0;
    auto o0 = m.processBlock (64, {{90,0,0}}, {{1,1,1}}, {{9,9,9}}, true, true, t);
    CHECK (o0.az == Catch::Approx (0.0f).margin (0.01f));

    // A quarter of the way through a 1-beat cycle -> phase pi/2 -> sin = 1 -> +amount.
    t.ppq = 0.25;
    auto o1 = m.processBlock (64, {{90,0,0}}, {{1,1,1}}, {{9,9,9}}, true, true, t);
    CHECK (o1.az == Catch::Approx (90.0f).margin (0.5f));
}
