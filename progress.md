# Spatial Panner — Build Progress

Phase tracker for the plan (`PLAN.md`). Statuses:
⬜ pending · 🔨 in progress · 👀 awaiting review · ✅ approved

> **Rule:** a phase moves to ✅ only after user review. Work on phase N+1 does not
> start before phase N is approved. Update the badge and commit at every gate.

---

## Phase 1 — Skeleton ✅ approved (2026-07-23)

CMake plugin project, full parameter model, editor shell, host plumbing.

- [x] Replace Projucer GUI-app scaffold with CMake project (VST3 + AU + Standalone), local JUCE 8.0.14
- [x] `git init`, `.gitignore`, `NOTICE.md` (raw MARL-NYU DB gitignored — not redistributed)
- [x] APVTS parameter layout: `azimuth` (−180..180), `elevation` (−45..90), `distance` (0.25..10 m), `outputGain` (−24..12 dB)
- [x] Bus layout: mono **or** stereo in → stereo out (`isBusesLayoutSupported`); mono mirrored to R
- [x] Editor shell (4 rotaries + attachments); 2D pad deferred to Phase 6
- [x] `get/setStateInformation` (APVTS XML)
- [x] Catch2 test target: params registered, defaults, state round-trip (3 cases)
- [x] Configure + build green — VST3 + AU + Standalone all build & install; JUCE 8.0.14, C++20
- [x] Catch2 tests: 3/3 pass (params registered, defaults, state round-trip)
- [x] pluginval strictness 5 — **SUCCESS** (VST3); bus report: Mono/Stereo in → Stereo out
- [ ] auval on AU — must be run from a **user terminal** (sandboxed shell sees no third-party AUs):
      `auval -v aufx Sptp Chai`

**Review notes:** approved 2026-07-23, committed by user. VST3 passed pluginval s5;
AU builds/signs/installs but `auval` didn't register from the user terminal (registry
nudge inconclusive) — accepted as a cosmetic caveat, not a blocker. Same caveat as Porc-Chop.

---

## Phase 2 — HRIR bake + load ✅ approved (2026-07-23)

- [x] Python `.mat` → flat binary tool `tools/bake_hrir.py` (S001; SPH1 format: az, el, L[512], R[512])
      — ITD **not** stored: the delay is baked into the LISTEN waveforms (verified by
      cross-correlation: 0 samp at 0°, +32 at +90°, −34 at −90°); `.mat` ITD field is 0
- [x] `juce_add_binary_data` wires `assets/hrir_S001.bin` (749.5 KiB, 187 points)
- [x] `HrirDatabase`: parse blob, elevation-ring spatial index, resample to host SR, great-circle NN lookup
- [x] Verification (no MATLAB available): Python round-trip (exact byte-match to source arrays)
      **+** C++ tests — 4 new cases: parse shape (187/512/44100), rings match documented grid
      (24×7,12,6,1), NN snaps correctly, resample-to-48k. All 7 tests green.
- [x] Plugin (VST3/AU/Standalone) + tests build green with the new source

**Review gate:** data path verified against the documented LISTEN grid + byte-exact round-trip.
**Note:** design correction — no separate ITD delay line (delay is in the IRs); see PLAN.md.
Bake tool uses Anaconda py3.13 (scipy 1.15.3); `tools/requirements.txt` for reproducibility.

## Phase 3 — Binaural core (nearest-neighbour) 👀 awaiting review

- [x] `BinauralRenderer`: 2× direct-form FIR convolution, power-of-two circular buffer
      (delay is baked in the IRs — no ITD line). All allocation in `prepare()`; `process()` RT-safe
- [x] Nearest-neighbour direction lookup (great-circle, azimuth wrap-aware) from `HrirDatabase`
- [x] ~5 ms linear crossfade on filter swap (double-buffered active/previous coeffs) to avoid clicks
- [x] Wired into `PluginProcessor`: load/prepare DB in `prepareToPlay`, sum input to mono,
      NN lookup per block, convolve → stereo, output gain
- [x] Tests: impulse-in reproduces the IR exactly; a +90° direction images louder + earlier in
      the right ear (energy + onset). 9/9 green
- [x] All formats build; **pluginval s5 SUCCESS** (exercises processBlock across bus layouts/blocks)
- [x] Zero-input-channel edge guarded

**Review gate (auditory — yours):** load the Standalone or VST3, feed mono audio, drag Azimuth
from −90 → +90 and Elevation up/down; the source should sweep around/over your head with no clicks.
RT note: `processBlock` is already allocation/lock-free (NN lookup + coeff copy only); the formal
audit + off-thread build is Phase 4.

## Phase 4 — Interpolation + RT-safe swap 👀 awaiting review

- [x] `HrirInterpolator`: 4-point bilinear on the irregular grid (elevation-ring bracket ×
      azimuth bracket with wrap), **delay-decomposed** — align each IR by a robust bulk delay,
      blend aligned filters, interpolate the per-ear delay separately, re-apply as a fractional
      delay. Interpolates ITD correctly, no comb-filtering
- [x] Bulk-delay estimate = **envelope-peak − pre-roll**, not a threshold onset. Fixed a real bug:
      threshold onset mis-estimated contralateral (shadowed) IRs, collapsing ITD at some off-grid
      angles (67.5°, 82.5°). Post-fix the azimuth sweep is smooth: ITD lag 0→2→5→8→11→15→19→21→22→25→27→29→32
- [x] `AsyncIrBuilder`: worker thread builds interpolated IRs off the audio thread; handed to
      `processBlock` via a **lock-free triple buffer** (poll-based, so the audio thread never
      touches a lock/condvar). Initial IR built synchronously in `prepare` for a correct first block
- [x] `processBlock` only stores the target (atomics) + consumes ready IRs; the renderer copies into
      preallocated buffers and crossfades — **no build, no locks, no allocations** on the audio thread
- [x] Tests: exact-grid round-trip (corr ≈ 1), monotonic ITD sweep (cross-correlation), off-grid
      onset between neighbours, ±180 wrap, async publish matches a direct build + worker rebuild. 14/14 green
- [x] All formats build; **pluginval strictness 10 SUCCESS** (automation, prepare/release, odd blocks, threads)

**Review gate (auditory — yours):** drag Azimuth/Elevation slowly and quickly; motion should be
smooth and continuous (no stepping between grid points, no zipper/clicks) vs Phase 3's audible steps.

## Phase 5 — Acoustics layer 👀 awaiting review

- [x] `DistanceModel`: inverse-distance gain (1/r, ref = 1 m; d∈[0.25,10]→gain∈[0.1,4]) +
      air-absorption one-pole LP (`FirstOrderTPTFilter`, cutoff = 20 kHz/max(1,d), floor 1.5 kHz),
      applied to the mono source pre-convolution; gain smoothed per-sample, cutoff per-block
- [x] Wired into `processBlock` between the mono sum and the binaural render (one filter, not two)
- [x] Tests: gain mapping = 1/r, cutoff falls with distance + flat inside 1 m, and a rendered
      far source is measurably **quieter** (RMS) **and duller** (HF fraction) than near. 17/17 green
- [x] All formats build; **pluginval strictness 10 SUCCESS**

**Review gate (auditory — yours):** raise Distance — the source should get quieter and duller;
below 1 m it gets louder with full brightness.

## Phase 6 — UI ⬜ pending

- [ ] Stage B visual direction (interactive HTML mockup + style guide) — approved first
- [ ] 2D top-down position pad (azimuth + distance) + elevation slider

**Review gate:** README-GIF-worthy.

## Phase 7 — Polish + ship ⬜ pending

- [ ] README + screenshot/GIF, build instructions, honest scope note
- [ ] pluginval strictness 10
- [ ] CV entry finalised with the exact method named

---

## UI visual direction (feeds Phase 6) ⬜ pending

Stage B of the plan/design skill — run before Phase 6.
