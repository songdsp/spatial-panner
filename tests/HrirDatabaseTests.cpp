#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "dsp/HrirDatabase.h"
#include "BinaryData.h"

// Phase 2 verification: the baked LISTEN S001 blob parses correctly, the elevation-ring
// index reflects the known grid, and nearest-neighbour lookup returns sensible directions.

static HrirDatabase loadBaked()
{
    HrirDatabase db;
    REQUIRE (db.loadFromBinary (BinaryData::hrir_S001_bin, (size_t) BinaryData::hrir_S001_binSize));
    return db;
}

TEST_CASE ("baked blob parses with the expected shape", "[hrir]")
{
    auto db = loadBaked();
    db.prepare (44100.0);   // native rate -> exact copy

    CHECK (db.getSourceSampleRate() == Catch::Approx (44100.0));
    CHECK (db.getSourceIrLength()   == 512);
    CHECK (db.getWorkingIrLength()  == 512);
    CHECK (db.getNumPoints()        == 187);   // LISTEN S001: 24*7 + 12 + 6 + 1
}

TEST_CASE ("elevation rings match the documented LISTEN grid", "[hrir]")
{
    auto db = loadBaked();
    db.prepare (44100.0);
    const auto& rings = db.getRings();

    REQUIRE (rings.size() == 10);
    CHECK (rings.front().elevation == Catch::Approx (-45.0f));
    CHECK (rings.back().elevation  == Catch::Approx (90.0f));

    // Azimuth counts per ring, ascending elevation: 24,24,24,24,24,24,24,12,6,1.
    const std::vector<int> expected { 24,24,24,24,24,24,24,12,6,1 };
    std::vector<int> got;
    for (const auto& r : rings) got.push_back ((int) r.pointIndices.size());
    CHECK (got == expected);

    // The +90 ring degenerates to a single point.
    CHECK (rings.back().pointIndices.size() == 1);
}

TEST_CASE ("nearest-neighbour snaps to the closest measured direction", "[hrir]")
{
    auto db = loadBaked();
    db.prepare (44100.0);

    // Query near front centre -> should land on (0,0).
    auto& front = db.getPoint (db.nearestIndex (2.0f, 3.0f));
    CHECK (front.azimuth   == Catch::Approx (0.0f).margin (0.01));
    CHECK (front.elevation == Catch::Approx (0.0f).margin (0.01));

    // Query near hard right -> elevation ring 0, azimuth 90.
    auto& right = db.getPoint (db.nearestIndex (88.0f, 1.0f));
    CHECK (right.elevation == Catch::Approx (0.0f).margin (0.01));
    CHECK (right.azimuth   == Catch::Approx (90.0f).margin (7.6)); // grid step is 15 deg
}

TEST_CASE ("resampling to 48k changes length but keeps the grid", "[hrir]")
{
    auto db = loadBaked();
    db.prepare (48000.0);

    CHECK (db.getWorkingIrLength() > 512);                 // upsampled
    CHECK (db.getWorkingIrLength() == (int) std::ceil (512.0 * 48000.0 / 44100.0));
    CHECK (db.getNumPoints() == 187);
    CHECK (db.getRings().size() == 10);
}
