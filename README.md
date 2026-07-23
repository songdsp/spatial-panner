# Spatial Panner

A real-time **binaural (HRTF) panner** VST3 / AU / Standalone plugin built with JUCE.
It positions a mono/stereo source anywhere in 3D space around the listener's head —
by **azimuth, elevation, and distance** — by convolving it with head-related impulse
responses (HRIRs), so the source images in 3D over headphones. Three built-in LFOs can
animate the position, and a live 3D view shows the source moving around a listener.

![output](/Users/caitsy/Code/DSP/JUCE-Projects/Spatial Panner/materials/output.gif)

---

## Features

- **Binaural rendering** via per-ear HRIR convolution (headphone monitoring).
- **3D positioning** — azimuth (−180…+180°), elevation (−45…+90°), distance (1–10 m).
- **Artifact-free interpolation** between measured directions (no zipper, no comb-filtering).
- **3 sine LFOs**, fixed routing (→ azimuth / elevation / distance), global uni/bipolar and
  free-run (0.1–17 Hz) **or tempo-synced** (1/32t … 4d) clock.
- **Distance model** — inverse-distance attenuation (1 m = unity) + air-absorption low-pass.
- **Live 3D view** — a listener "head" and a signal-reactive particle-cloud source
  (its count/spread/dispersion/burst react to level, stereo width, timbre, and transients).
- **Real-time safe** — no allocation or locks in the audio callback.

## How it works

- **Dataset.** HRIRs come from the **MARL-NYU** repository, **LISTEN** subset (subject S001):
  512-tap, 44.1 kHz, measured on a 1 m sphere over 10 elevation rings (−45…+90°). The raw
  database is **not** redistributed here (see [`NOTICE.md`](NOTICE.md)); the plugin ships a
  small, derived, single-subject binary baked from it by [`tools/bake_hrir.py`](tools/bake_hrir.py).
- **The interaural delay is baked into the LISTEN waveforms** (verified by cross-correlation:
  ~0.73 ms at ±90°), so rendering is simply two FIR convolutions — no separate ITD delay line.
- **Interpolation.** Moving the source continuously would comb-filter if you naively blended
  IRs at different directions. Instead the engine does a **delay-decomposed 4-point bilinear**
  blend on the irregular grid: it re-derives each IR's bulk delay, time-aligns them, blends the
  aligned filters, interpolates the per-ear delay separately, and re-applies it — so the
  interaural time difference is interpolated correctly and cleanly.
- **Real-time discipline.** Interpolated IRs are built on a background thread and handed to the
  audio thread through a **lock-free triple buffer**; the audio callback only convolves,
  crossfades on filter swap, and applies gain — no allocation, no locks.

## Build

Requires **CMake ≥ 3.25**, a C++20 compiler, and a local **JUCE 8** checkout.

```sh
git clone <this-repo>
cd "Spatial Panner"

# Point CMake at your JUCE checkout (or edit the JUCE_DIR default in CMakeLists.txt)
cmake -B build -DJUCE_DIR=/path/to/JUCE

# Build the plugin (VST3 + AU + Standalone)
cmake --build build --target SpatialPanner_VST3 SpatialPanner_AU SpatialPanner_Standalone

# Run the unit tests
ctest --test-dir build --output-on-failure
```

Artifacts land in `build/SpatialPanner_artefacts/`. On macOS the AU/VST3 are also copied to
your user plug-in folders. Validated with [pluginval](https://github.com/Tracktion/pluginval)
at strictness 10.

**Regenerating the HRIR asset** (optional — the baked `assets/hrir_S001.bin` is already included):
obtain the MARL-NYU repository, place it under `materials/marl_nyu/HRIRrepository/`, then
`python3 tools/bake_hrir.py <subject.mat> assets/hrir_S001.bin` (needs `scipy`/`numpy`).

## Scope

**Does:** mono/stereo in → binaural stereo out; single moving point source; HRIR interpolation;
distance gain + air absorption; 3 modulation LFOs; tempo sync; a live 3D display.

**Doesn't (deliberately):** speaker/surround decoding, ambisonics, Doppler, occlusion, SOFA-file
loading, or multi-subject HRTF selection (one baked LISTEN subject). Elevation is limited to the
dataset's measured −45…+90° range — no fabricated angles.

## Credits & licence

- HRIR data: **MARL-NYU HRIR repository**, LISTEN subset (IRCAM/AKG). See [`NOTICE.md`](NOTICE.md).
- Built with [JUCE](https://juce.com).

A personal, open-source portfolio project. See `NOTICE.md` for third-party attributions.
