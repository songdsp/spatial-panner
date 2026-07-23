#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <vector>

class SpatialPannerProcessor;

//==============================================================================
// Display-only 3D spatial view: receiver (body + two 45° pyramid spikes), a
// signal-reactive particle-cloud source, wireframe box + floor grid. Orbit-drag
// + wheel-zoom. Software-rendered (juce::Graphics) — same projection & particle
// model as design/ui-style-preview.html.
//==============================================================================
class SpatialScene : public juce::Component, private juce::Timer
{
public:
    explicit SpatialScene (SpatialPannerProcessor&);
    ~SpatialScene() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    void timerCallback() override;

    struct V3 { float x, y, z; };
    struct P  { float x, y, z, depth; };
    P project (float x, float y, float z) const;
    static V3 srcVec (float azDeg, float elDeg, float dist);

    void drawReceiver (juce::Graphics&);   // single "head" pyramid pointing front

    SpatialPannerProcessor& processor;

    float camYaw = 0.0f, camPitch = 0.0f, camZoom = 1.0f;   // initial view: front, eye-level
    juce::Point<float> dragStart;
    float yawStart = 0.0f, pitchStart = 0.0f;

    // smoothed display state
    float dAz = 0, dEl = 0, dDist = 1, dLevel = 0, dWidth = 0, dFlat = 0, dTrans = 0;
    double timeSec = 0.0;
    int viewW = 0, viewH = 0;

    struct Particle { float bx, by, bz, seed, rx, ry, rz; };
    std::vector<Particle> pool;        // size MAXP

    static constexpr int MAXP = 140;
};
