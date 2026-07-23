#include "ModulationEngine.h"
#include <algorithm>
#include <cmath>

//==============================================================================
namespace
{
    constexpr double kTwoPi = 6.283185307179586;

    struct Div { const char* name; double beats; };

    // Ascending by cycle length; 1/4 note = 1 beat. t = triplet (x2/3), d = dotted (x1.5).
    const Div kDivs[] = {
        {"1/32t", 1.0/12}, {"1/32", 1.0/8}, {"1/16t", 1.0/6}, {"1/16", 1.0/4},
        {"1/8t",  1.0/3 }, {"1/16d",3.0/8}, {"1/8",   1.0/2}, {"1/4t", 2.0/3},
        {"1/8d",  3.0/4 }, {"1/4",  1.0  }, {"1/2t",  4.0/3}, {"1/4d", 3.0/2},
        {"1/2",   2.0   }, {"1/2d", 3.0  }, {"1",     4.0  }, {"1d",   6.0  },
        {"2",     8.0   }, {"2d",   12.0 }, {"4",     16.0 }, {"4d",   24.0 }
    };
    const int kNumDivs = (int) (sizeof (kDivs) / sizeof (kDivs[0]));
}

int         ModulationEngine::numDivisions()          { return kNumDivs; }
const char* ModulationEngine::divisionName (int idx)  { return kDivs[std::clamp (idx, 0, kNumDivs-1)].name; }
double      ModulationEngine::divisionBeats (int idx) { return kDivs[std::clamp (idx, 0, kNumDivs-1)].beats; }
int         ModulationEngine::defaultDivisionIndex()  { return 9; } // "1/4"

double ModulationEngine::syncFrequency (double bpm, int idx)
{
    const double beats = divisionBeats (idx);
    return beats > 0.0 ? bpm / (60.0 * beats) : 0.0;
}

//==============================================================================
void ModulationEngine::prepare (double sampleRate)
{
    sr = sampleRate;
    reset();
}

void ModulationEngine::reset()
{
    phase = { { 0.0, 0.0, 0.0 } };
}

//==============================================================================
ModulationEngine::Offsets
ModulationEngine::processBlock (int numSamples,
                                const std::array<float, 3>& amount,
                                const std::array<float, 3>& rateHz,
                                const std::array<int,   3>& syncDiv,
                                bool sync, bool bipolar,
                                const Transport& t)
{
    Offsets out;
    for (size_t i = 0; i < 3; ++i)
    {
        double ph;
        if (sync && t.playing)
        {
            // Phase-lock to the transport so synced LFOs align to the bar.
            const double beats = divisionBeats (syncDiv[i]);
            ph = kTwoPi * std::fmod (beats > 0.0 ? t.ppq / beats : 0.0, 1.0);
            phase[i] = ph;
        }
        else
        {
            const double freq = sync ? syncFrequency (t.bpm, syncDiv[i]) : (double) rateHz[i];
            ph = phase[i];
            phase[i] += kTwoPi * freq * (double) numSamples / sr;
            if (phase[i] >= kTwoPi)
                phase[i] = std::fmod (phase[i], kTwoPi);
        }

        const float s = (float) std::sin (ph);
        const float v = bipolar ? s : (0.5f + 0.5f * s);   // uni = upward-only from base
        const float off = amount[i] * v;

        if      (i == 0) out.az   = off;
        else if (i == 1) out.el   = off;
        else             out.dist = off;
    }
    return out;
}
