#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include "PluginProcessor.h"

// Phase 1 smoke tests: the parameter model exists, has the expected IDs/ranges,
// and state round-trips. Binaural-engine tests arrive with Phase 3.

TEST_CASE ("all four parameters are registered", "[params]")
{
    SpatialPannerProcessor proc;
    auto& apvts = proc.apvts;

    REQUIRE (apvts.getParameter (SpatialPannerProcessor::ParamID::azimuth)    != nullptr);
    REQUIRE (apvts.getParameter (SpatialPannerProcessor::ParamID::elevation)  != nullptr);
    REQUIRE (apvts.getParameter (SpatialPannerProcessor::ParamID::distance)   != nullptr);
    REQUIRE (apvts.getParameter (SpatialPannerProcessor::ParamID::outputGain) != nullptr);
}

TEST_CASE ("parameter defaults match the spec", "[params]")
{
    SpatialPannerProcessor proc;
    auto& apvts = proc.apvts;

    // Raw values are reconstructed from the normalised 0..1 range, so allow a small tolerance.
    CHECK (apvts.getRawParameterValue (SpatialPannerProcessor::ParamID::azimuth)->load()   == Catch::Approx (0.0f).margin (0.001));
    CHECK (apvts.getRawParameterValue (SpatialPannerProcessor::ParamID::elevation)->load() == Catch::Approx (0.0f).margin (0.001));
    CHECK (apvts.getRawParameterValue (SpatialPannerProcessor::ParamID::distance)->load()  == Catch::Approx (1.0f).margin (0.001));
}

TEST_CASE ("state round-trips through get/setStateInformation", "[state]")
{
    SpatialPannerProcessor a;
    a.apvts.getParameter (SpatialPannerProcessor::ParamID::azimuth)->setValueNotifyingHost (0.75f);

    juce::MemoryBlock blob;
    a.getStateInformation (blob);

    SpatialPannerProcessor b;
    b.setStateInformation (blob.getData(), (int) blob.getSize());

    CHECK (b.apvts.getParameter (SpatialPannerProcessor::ParamID::azimuth)->getValue()
           == Catch::Approx (0.75f));
}
