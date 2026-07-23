#include "SpatialScene.h"
#include "SpatialLookAndFeel.h"
#include "../PluginProcessor.h"
#include <algorithm>
#include <cmath>

//==============================================================================
SpatialScene::SpatialScene (SpatialPannerProcessor& p) : processor (p)
{
    juce::Random rng (0x5eed);
    pool.resize (MAXP);
    for (auto& q : pool)
    {
        const float a = rng.nextFloat() * juce::MathConstants<float>::twoPi;
        const float r = std::sqrt (rng.nextFloat()) * 0.16f;
        q = { std::cos (a) * r, (rng.nextFloat() * 2 - 1) * 0.14f, std::sin (a) * r,
              rng.nextFloat(), rng.nextFloat() * 2 - 1, rng.nextFloat() * 2 - 1, rng.nextFloat() * 2 - 1 };
    }
    startTimerHz (50);
}

SpatialScene::~SpatialScene() { stopTimer(); }

//==============================================================================
void SpatialScene::timerCallback()
{
    timeSec += 1.0 / 50.0;
    auto& v = processor.viz;
    const float sm = 0.25f;   // display smoothing
    dAz    += (v.az.load()    - dAz)    * sm;
    dEl    += (v.el.load()    - dEl)    * sm;
    dDist  += (v.dist.load()  - dDist)  * sm;
    dLevel += (v.level.load() - dLevel) * 0.35f;
    dWidth += (v.width.load() - dWidth) * 0.15f;
    dFlat  += (v.flat.load()  - dFlat)  * 0.15f;
    dTrans  = juce::jmax (dTrans * 0.82f, v.transient.load());
    repaint();
}

//==============================================================================
SpatialScene::P SpatialScene::project (float x, float y, float z) const
{
    const float cy = std::cos (camYaw),   sy = std::sin (camYaw);
    float X = x * cy - z * sy, Z = x * sy + z * cy, Y = y;
    const float cp = std::cos (camPitch), sp = std::sin (camPitch);
    const float Y2 = Y * cp - Z * sp, Z2 = Y * sp + Z * cp;
    const float persp = 1.0f / (1.0f + Z2 * 0.16f);
    const float s = (float) juce::jmin (viewW, viewH) * 0.34f * camZoom * persp;
    return { viewW * 0.5f + X * s, viewH * 0.52f - Y2 * s, Z2, persp };
}

SpatialScene::V3 SpatialScene::srcVec (float azDeg, float elDeg, float dist)
{
    const float A = juce::degreesToRadians (azDeg), E = juce::degreesToRadians (elDeg);
    const float dn = 0.18f + (dist - 1.0f) / (10.0f - 1.0f) * 1.15f;
    return { dn * std::cos (E) * std::sin (A), dn * std::sin (E), dn * std::cos (E) * std::cos (A) };
}

void SpatialScene::drawReceiver (juce::Graphics& g)
{
    // A single "head": a symmetric square-based pyramid whose apex points to the front
    // (+Z, azimuth 0). Base square is perpendicular to the front axis. It never rotates
    // with the source — it marks the listener and which way is front.
    const float hs = 0.16f, back = -0.15f, front = 0.30f, cy = -0.12f;
    const V3 verts[5] = {
        { -hs, cy - hs, back  },   // 0 base
        {  hs, cy - hs, back  },   // 1 base
        {  hs, cy + hs, back  },   // 2 base
        { -hs, cy + hs, back  },   // 3 base
        {  0.0f, cy,    front }    // 4 apex (front)
    };
    P pv[5];
    for (int i = 0; i < 5; ++i) pv[i] = project (verts[i].x, verts[i].y, verts[i].z);

    struct Face { std::vector<int> idx; juce::Colour c; };
    const Face faces[5] = {
        { { 0, 1, 2, 3 }, juce::Colour (0xff3d4c60) },   // base (back)
        { { 0, 1, 4 },    juce::Colour (0xff56718f) },   // bottom
        { { 1, 2, 4 },    juce::Colour (0xff6d8cb4) },   // right
        { { 2, 3, 4 },    juce::Colour (0xffadc7e8) },   // top
        { { 3, 0, 4 },    juce::Colour (0xff8fb0d8) },   // left
    };

    // depth-sort faces (far first) using the mean Z of their vertices
    std::array<int, 5> order { 0, 1, 2, 3, 4 };
    auto faceZ = [&] (int f) { float z = 0; for (int v : faces[(size_t) f].idx) z += pv[v].z;
                               return z / (float) faces[(size_t) f].idx.size(); };
    std::sort (order.begin(), order.end(), [&] (int a, int b) { return faceZ (a) > faceZ (b); });

    for (int f : order)
    {
        const auto& face = faces[(size_t) f];
        juce::Path path;
        path.startNewSubPath (pv[face.idx[0]].x, pv[face.idx[0]].y);
        for (size_t k = 1; k < face.idx.size(); ++k) path.lineTo (pv[face.idx[k]].x, pv[face.idx[k]].y);
        path.closeSubPath();
        g.setColour (face.c);
        g.fillPath (path);
        g.setColour (juce::Colour (0xffcddef6).withAlpha (0.25f));
        g.strokePath (path, juce::PathStrokeType (0.8f));
    }
}

//==============================================================================
void SpatialScene::paint (juce::Graphics& g)
{
    viewW = getWidth(); viewH = getHeight();

    juce::ColourGradient bg (juce::Colour (0xff10161f), (float) viewW * 0.5f, (float) viewH * 0.42f,
                             juce::Colour (0xff0a0d12), 0, (float) viewH, true);
    g.setGradientFill (bg);
    g.fillRect (getLocalBounds());

    const float C = 1.0f;
    auto line = [&] (P a, P b, juce::Colour col, float w) { g.setColour (col); g.drawLine (a.x, a.y, b.x, b.y, w); };

    // floor grid
    for (int i = -3; i <= 3; ++i)
    {
        const float t = (float) i / 3.0f * C;
        line (project (t, -C, -C), project (t, -C, C), juce::Colour (0x1a7896b9), 1.0f);
        line (project (-C, -C, t), project (C, -C, t), juce::Colour (0x1a7896b9), 1.0f);
    }
    // cube edges
    const V3 cube[8] = { {-C,-C,-C},{C,-C,-C},{C,-C,C},{-C,-C,C},{-C,C,-C},{C,C,-C},{C,C,C},{-C,C,C} };
    P vp[8]; for (int i = 0; i < 8; ++i) vp[i] = project (cube[i].x, cube[i].y, cube[i].z);
    const int edges[12][2] = { {0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7} };
    for (auto& e : edges) line (vp[e[0]], vp[e[1]], juce::Colour (0x3896afcd), 1.0f);

    drawReceiver (g);

    // source cloud: count←level, spread←width, dispersion←flatness, burst←transient
    const V3 src = srcVec (dAz, dEl, dDist);
    const float k = 0.45f + dWidth * 2.4f, xs = 1.0f + dWidth * 0.9f;
    const float scat = dFlat * 0.30f, burstK = 1.0f + dTrans * 0.9f;
    const float exact = dLevel * MAXP;
    const int count = (int) exact;
    const float frac = exact - (float) count;
    for (int i = 0; i <= count && i < MAXP; ++i)
    {
        const auto& o = pool[(size_t) i];
        const float sh = 1.0f + 0.5f * dFlat * std::sin ((float) timeSec * 6.0f + o.seed * 6.28f);
        const float ox = (o.bx * k * xs + o.rx * scat * sh) * burstK;
        const float oy = (o.by * k      + o.ry * scat * sh) * burstK;
        const float oz = (o.bz * k      + o.rz * scat * sh) * burstK;
        const P p = project (src.x + ox, src.y + oy, src.z + oz);
        const float r = juce::jmax (0.7f, 1.0f * p.depth);
        g.setColour (Palette::particle.withAlpha (i == count ? 0.92f * frac : 0.92f));
        g.fillEllipse (p.x - r, p.y - r, 2 * r, 2 * r);
    }
}

//==============================================================================
void SpatialScene::mouseDown (const juce::MouseEvent& e)
{
    dragStart = e.position; yawStart = camYaw; pitchStart = camPitch;
}
void SpatialScene::mouseDrag (const juce::MouseEvent& e)
{
    camYaw = yawStart + (e.position.x - dragStart.x) * 0.008f;
    // Full vertical orbit: drag down -> above the cube, drag up -> below it.
    camPitch = juce::jlimit (-1.3f, 1.3f, pitchStart - (e.position.y - dragStart.y) * 0.006f);
}
