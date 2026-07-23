cmake_minimum_required(VERSION 3.25)

project(SpatialPanner VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(JUCE_DIR "/Users/caitsy/Code/DSP/JUCE" CACHE PATH "Path to a local JUCE checkout")
add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)

juce_add_plugin(SpatialPanner
    PRODUCT_NAME "Spatial Panner"
    COMPANY_NAME "Chaotic Instruments"
    BUNDLE_ID "com.chaoticinstruments.spatialpanner"
    PLUGIN_MANUFACTURER_CODE Chai
    PLUGIN_CODE Sptp
    FORMATS VST3 AU Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    VST3_CATEGORIES Fx Spatial
    AU_MAIN_TYPE kAudioUnitType_Effect
)

# Baked binaural filter set (single LISTEN subject, S001), produced offline by
# tools/bake_hrir.py. Format documented in that script and in Source/dsp/HrirDatabase.h.
juce_add_binary_data(SpatialPannerAssets
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES
        assets/hrir_S001.bin
)

target_sources(SpatialPanner PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ui/SpatialScene.cpp
    Source/dsp/HrirDatabase.cpp
    Source/dsp/HrirInterpolator.cpp
    Source/dsp/AsyncIrBuilder.cpp
    Source/dsp/BinauralRenderer.cpp
    Source/dsp/DistanceModel.cpp
    Source/dsp/ModulationEngine.cpp
)

target_include_directories(SpatialPanner PUBLIC Source)

target_compile_definitions(SpatialPanner PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(SpatialPanner
    PUBLIC
        SpatialPannerAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

option(SPATIALPANNER_BUILD_TESTS "Build the Catch2 unit tests" ON)

if(SPATIALPANNER_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.7.1
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(Catch2)

    file(GLOB_RECURSE SpatialPannerTestSources CONFIGURE_DEPENDS tests/*.cpp)
    add_executable(SpatialPannerTests ${SpatialPannerTestSources})
    target_link_libraries(SpatialPannerTests PRIVATE Catch2::Catch2WithMain SpatialPanner)

    enable_testing()
    include(Catch)
    catch_discover_tests(SpatialPannerTests)
endif()
