#pragma once

#include <array>

//==============================================================================
// ModulationEngine — three built-in sine LFOs with fixed routing:
//   LFO0 -> azimuth, LFO1 -> elevation, LFO2 -> distance.
// Shapes are not user-changeable (always sine). Polarity (uni/bipolar) and clock
// (free/sync) are global. Each LFO returns an offset that is added to the base
// knob value by the processor.
//
// Kept JUCE-free so it can be unit-tested in isolation. Evaluated once per block
// (LFOs are slow; the async IR builder + crossfade smooth the position motion).
//==============================================================================
class ModulationEngine
{
public:
    struct Transport { double bpm = 120.0, ppq = 0.0; bool playing = false; };
    struct Offsets   { float az = 0.0f, el = 0.0f, dist = 0.0f; };

    void prepare (double sampleRate);
    void reset();

    // amount[i] is the swing magnitude in each param's own units (deg, deg, metres).
    // rateHz[i] is used in Free mode; syncDiv[i] indexes the note divisions in Sync mode.
    Offsets processBlock (int numSamples,
                          const std::array<float, 3>& amount,
                          const std::array<float, 3>& rateHz,
                          const std::array<int,   3>& syncDiv,
                          bool sync, bool bipolar,
                          const Transport& transport);

    // Note-division table (shared with the parameter layout / UI).
    static int         numDivisions();
    static const char* divisionName (int idx);
    static double      divisionBeats (int idx);            // beats per LFO cycle
    static double      syncFrequency (double bpm, int idx); // Hz at the given tempo
    static int         defaultDivisionIndex();              // "1/4"

private:
    double sr = 44100.0;
    std::array<double, 3> phase { { 0.0, 0.0, 0.0 } };
};
