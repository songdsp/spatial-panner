# Spatial Panner — Build Progress

Phase tracker for the plan (`PLAN.md`). Statuses:
⬜ pending · 🔨 in progress · 👀 awaiting review · ✅ approved

> **Rule:** a phase moves to ✅ only after user review. Work on phase N+1 does not
> start before phase N is approved. Update the badge and commit at every gate.

---

## Phase 1 — Skeleton 👀 awaiting review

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

**Review notes:** _(awaiting user review)_ — plan + scaffold complete and verified green.
Commit held until Phase 1 is approved.

---

## Phase 2 — HRIR bake + load ⬜ pending

- [ ] Python `.mat` → flat binary tool in `tools/` (one LISTEN subject; az, el, itd, L[512], R[512])
- [ ] `juce_add_binary_data` wires the baked set (replaces `assets/.keep`)
- [ ] `HrirDatabase`: load + resample to host SR in `prepareToPlay`; elevation-ring spatial index
- [ ] Verify a dumped IR matches MATLAB `viewIR` for the same direction

**Review gate:** dumped IR matches the reference.

## Phase 3 — Binaural core (nearest-neighbour) ⬜ pending

- [ ] `BinauralRenderer`: 2× convolution + per-ear fractional ITD delay
- [ ] Nearest-neighbour direction lookup (azimuth wrap-aware)

**Review gate:** drag position → source moves around the head.

## Phase 4 — Interpolation + RT-safe swap ⬜ pending

- [ ] 4-point bilinear interpolation on the grid; ITD interpolated separately
- [ ] Off-thread IR build + atomic double-buffer pointer swap + crossfade
- [ ] No allocations/locks in `processBlock` (audited)

**Review gate:** smooth continuous motion, no zipper, RT-safe.

## Phase 5 — Acoustics layer ⬜ pending

- [ ] Distance → inverse-distance gain
- [ ] Distance → air-absorption one-pole low-pass

**Review gate:** moving away is quieter + duller.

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
