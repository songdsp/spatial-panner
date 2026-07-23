#include "BinauralRenderer.h"
#include <algorithm>
#include <cmath>

//==============================================================================
static int nextPow2 (int n)
{
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

//==============================================================================
void BinauralRenderer::prepare (double sampleRate, int newIrLength)
{
    irLength   = std::max (1, newIrLength);
    convLength = nextPow2 (irLength);
    mask       = convLength - 1;

    history.assign ((size_t) convLength, 0.0f);
    writePos = 0;

    activeL.assign ((size_t) convLength, 0.0f);
    activeR.assign ((size_t) convLength, 0.0f);
    prevL.assign   ((size_t) convLength, 0.0f);
    prevR.assign   ((size_t) convLength, 0.0f);

    // ~5 ms crossfade, at least a handful of samples.
    fadeSamples   = std::max (16, (int) std::round (0.005 * sampleRate));
    fadeRemaining = 0;
}

void BinauralRenderer::reset()
{
    std::fill (history.begin(), history.end(), 0.0f);
    writePos = 0;
    fadeRemaining = 0;
}

//==============================================================================
void BinauralRenderer::setImpulseResponse (const float* left, const float* right, int len)
{
    if (len != irLength || convLength == 0)
        return;

    // Retire the current filter to "previous", install the new one, start the fade.
    std::swap (activeL, prevL);
    std::swap (activeR, prevR);

    std::copy (left,  left  + len, activeL.begin());
    std::copy (right, right + len, activeR.begin());
    std::fill (activeL.begin() + len, activeL.end(), 0.0f);
    std::fill (activeR.begin() + len, activeR.end(), 0.0f);

    fadeRemaining = fadeSamples;
}

//==============================================================================
void BinauralRenderer::convolveOneSample (const std::vector<float>& hL,
                                          const std::vector<float>& hR,
                                          float& yL, float& yR) const
{
    float accL = 0.0f, accR = 0.0f;
    const float* hist = history.data();
    const float* cL = hL.data();
    const float* cR = hR.data();
    for (int k = 0; k < convLength; ++k)
    {
        const float x = hist[(writePos - k) & mask];
        accL += cL[k] * x;
        accR += cR[k] * x;
    }
    yL = accL;
    yR = accR;
}

//==============================================================================
void BinauralRenderer::process (const float* monoIn, float* outLeft, float* outRight,
                                int numSamples)
{
    if (convLength == 0)
        return;

    for (int n = 0; n < numSamples; ++n)
    {
        history[(size_t) writePos] = monoIn[n];

        float yL, yR;
        convolveOneSample (activeL, activeR, yL, yR);

        if (fadeRemaining > 0)
        {
            float pL, pR;
            convolveOneSample (prevL, prevR, pL, pR);
            // a: 0 -> 1 across the fade (active fades in, previous fades out).
            const float a = (float) (fadeSamples - fadeRemaining) / (float) fadeSamples;
            yL = a * yL + (1.0f - a) * pL;
            yR = a * yR + (1.0f - a) * pR;
            --fadeRemaining;
        }

        outLeft[n]  = yL;
        outRight[n] = yR;

        writePos = (writePos + 1) & mask;
    }
}
