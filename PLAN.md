# Spatial Panner — Implementation Plan

A real-time **binaural (HRIR) panner** VST3/AU plugin. A mono/stereo source is
positioned in 3D space by azimuth, elevation and distance; the source is convolved
with a head-related impulse response so it images around the listener over
headphones. Built as **CV evidence** for applied 3D math + acoustics + DSP in a
real-time audio-plugin context (see `materials/Spatial Panner VST — Plan & CV Entry.md`).

Approach chosen: **Option B (binaural / HRTF convolution)** using the **MARL-NYU
LISTEN** database (subjects **S001–S051**).

---

## What the data is (the constraints that shape the design)

From `materials/marl_nyu/documentation.pdf` + the bundled MATLAB functions:

- **LISTEN subset: 44.1 kHz, 512-tap _minimum-phase_ HRIRs.** Each subject `.mat`
  holds a `data` struct-array (one entry per measured direction) + a `specs` struct.
- Per direction: `azimuth`, `elevation`, `distance` (all 1 m), `IR` = **N×2**
  (col 1 = left ear, col 2 = right ear), and a scalar `ITD` **in samples**.
- **Irregular spherical grid:** 10 elevation rings, −45° → +90° in 15° steps;
  azimuth count per ring varies (24 at el 0° in 15° steps → 1 at el +90°).
- **Coordinate convention:** azimuth 0° = front, +90° = right, −90° = left,
  ±180° = back; elevation +90° = above.
- **Key DSP fact (verified in the LISTEN data, corrects the doc's general claim):**
  for this subset the `ITD` scalar field is **0** and `specs.comments` says
  *"minimum phase with the ITD incorporated"* — the interaural delay is **baked into
  the IR waveforms**, not stored separately. Cross-correlating L vs R confirms it:
  0 samples at az 0°, **+32 samp (+0.73 ms) at az +90°**, −34 samp at az −90°.
  Consequences:
  - **Rendering is just two convolutions** (input × L-IR → left, × R-IR → right).
    **No separate ITD delay line** — applying one would double-count the delay.
  - **Interpolation must handle the embedded delay:** naive linear IR blending
    comb-filters. Fix = **re-derive the interaural delay by cross-correlation**,
    time-align the IRs, interpolate aligned filters + delays separately, recombine.
    (We compute the ITD ourselves — a stronger DSP story than reading a scalar.)

---

## Architecture

```
mono/stereo in ─▶ [convolve L/R with interpolated HRIR] ─▶ [distance: gain + air-absorption LPF]
                     (delay already baked into the IRs)                    │
                                                                           ▼
                                                                    stereo (binaural) out
```

- **Offline bake, not runtime parsing.** A Python/`scipy.io.loadmat` tool converts one
  subject's `.mat` → a flat binary (az, el, itd, L[512], R[512] per point), baked in
  via `juce_add_binary_data`. The raw 245 MB database is **not** committed (NOTICE.md).
- **`HrirDatabase`** — loads the baked blob in `prepareToPlay`, resamples once if the
  host isn't 44.1 kHz (scale ITD too), exposes an elevation-ring spatial index.
- **`HrirInterpolator`** — `(az, el)` → blended `{L[512], R[512], itd}`. Nearest-neighbour
  first; then **4-point bilinear** on the grid (bracket elevation rings × azimuths,
  azimuth wraps). Min-phase IRs interpolate well in the time domain; ITD interpolated
  separately as a scalar.
- **`BinauralRenderer`** — the RT core: 2× convolution (delay is in the IRs) + crossfade
  on filter change.
- **Real-time discipline:** IR lookup/interpolation runs **off the audio thread**;
  the new filter is published to the audio thread by an **atomic pointer swap**
  (double buffer) and crossfaded. **No allocation or locks in `processBlock`.**

Convolution options, fastest-to-ship first:
- **A —** JUCE `dsp::Convolution` ×2 (least code; internal bg loader + crossfade;
  fine for "drag & hear", possibly zippery under fast automation).
- **B —** own double-buffered direct-form FIR + crossfade (512 taps is cheap; this is
  the real-time-discipline story). Upgrade to partitioned FFT only if desired.

Distance is **synthesised** (DB is all 1 m): inverse-distance gain + a one-pole
low-pass whose cutoff falls with distance (air absorption).

---

## Build phases (each gated by user review — see `progress.md`)

1. **Skeleton** — CMake plugin (VST3/AU/Standalone), APVTS params, bus layout
   (mono/stereo in → stereo out), editor shell, state I/O, Catch2, pluginval s5.
2. **HRIR bake + load** — Python `.mat`→binary tool (one subject); `HrirDatabase`
   loads + resamples; verify a dumped IR against MATLAB `viewIR`.
3. **Binaural core (nearest-neighbour)** — `BinauralRenderer`: 2× convolve (delay in IRs),
   NN lookup. *Gate: drag position, hear it move around the head.*
4. **Interpolation + RT-safe swap** — delay-decomposed 4-point bilinear (re-derive ITD by
   cross-correlation, align, blend, recombine), off-thread build, atomic double-buffer,
   crossfade. *Gate: smooth motion, no zipper, no RT allocations.*
5. **Acoustics layer** — distance → gain + air-absorption LPF.
6. **Modulation** — 3 built-in **sine LFOs**, fixed routing (LFO1→azimuth, LFO2→elevation,
   LFO3→distance). Per-LFO amount + rate + uni/bipolar; global Free/Sync (0.1–17 Hz free,
   1/32t…4d tempo-synced). LFOs add a smoothed offset to each base knob value driving the
   engine — base APVTS params stay authoritative. Needs the host-transport snapshot.
7. **UI** — (Stage B design first, `design/ui-style-preview.html`) OpenGL spatial view
   (head + particle-cloud source + wireframe box + grid; display-only, orbit + wheel-zoom)
   and a knob/LFO rack. *Gate: README GIF.*
8. **Polish + ship** — README + screenshot/GIF, build instructions, scope note,
   pluginval s10, CV entry.

**Deliberately skipped** (protect the timeline): ambisonics, Doppler, SOFA loading,
occlusion, multi-subject "pick your head" (Phase-8 stretch at most).
