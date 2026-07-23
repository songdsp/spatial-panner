# Spatial Panner VST — Plan & CV Entry

> **Read this first.** This project exists for **one reason: CV evidence.** It backs the
> profile claim that you apply *DSP + 3D mathematics + acoustics* to real-time audio.
> It is **not** meant to be a product. Scope it to the minimum that is *credible and
> demoable*, timebox it to a few days, and ship it. **A small, working, documented,
> on-GitHub plugin beats an ambitious unfinished one.** Done > perfect. Ship ASAP.

---

## What it has to prove (and the JD line it backs)

| Must demonstrate | Backs this requirement |
|---|---|
| Vector-based positioning of a source in 3D space | **Strong knowledge of 3D mathematics** (required) |
| Distance attenuation / air absorption / (binaural) | **Knowledge of acoustics and DSP** (required) |
| Runs as a real-time VST3 in a DAW, no glitches | **Audio processing plugins**, C++, real-time (required) |
| Clean C++/JUCE, readable structure | **C++ and OO/data-oriented design** (required) |
| Multichannel / surround output handling | Game/console audio relevance (surround, spatial) |

If the plugin does the first three convincingly, it has done its job. Everything else is bonus.

---

## The one real decision: the panning method

This choice sets both the effort and the story. Pick **one** as the core.

### Option A — Vector amplitude panning / VBAP  *(recommended core: fastest credible "3D math")*
- Position a source by azimuth/elevation (or X/Y/Z), pan it across a surround speaker
  layout by computing per-channel gains from the source direction vector.
- **Why:** it *is* vector math — the "3D mathematics" claim becomes literally true and easy
  to explain. VBAP is textbook, well-documented, and buildable in a couple of days.
- **Interview story:** "I compute a direction vector to the source and derive speaker gains
  from it" — clean, honest, and exactly the math they asked for.

### Option B — Binaural / HRTF  *(best demo, strongest "acoustics" flex)*
- Convolve the source with a head-related impulse response chosen by azimuth/elevation, so
  it images in 3D over **headphones**.
- **Why:** most impressive to *hear* (interviewers have headphones), and it ties acoustics +
  DSP together (convolution → your FFT/filter knowledge). Psychoacoustics is a real flex.
- **Cost:** needs an HRIR/HRTF dataset (e.g. a baked-in set, or SOFA-file loading = extra
  work) and a convolution engine (JUCE `dsp::Convolution` helps). Moderate–high effort.

### Option C — Ambisonics (B-format encode/decode)  *(stretch only)*
- Encode the source to spherical harmonics, decode to speakers or binaural.
- **Why:** most "senior" math (spherical harmonics), very on-topic for modern game spatial
  audio. **But** it's the most effort and the hardest to get right fast — do **not** make
  this the core if you're on a few-day clock.

**Recommendation:** **A as the core.** If you have a spare day and want the wow-factor demo,
add a **binaural monitoring mode (B)** on top — "surround panner with a headphone preview."
That combo tells the best story (3D vector math *and* acoustics) without betting the whole
timeline on the hard part.

---

## Supporting features (cheap, high-credibility)

- **Distance → gain** (inverse-distance attenuation). Trivial, and it's a genuine acoustics point.
- **Distance → low-pass** (air absorption): a one-pole filter whose cutoff falls with distance.
  Almost free, reuses your filter-design knowledge, sounds convincing.
- **Doppler** (distance/velocity → pitch): *optional*, skippable — nice talking point, not worth
  a deadline risk.

## I/O & format
- Simplest credible: **mono/stereo in → surround out** (5.1 or 7.1) via Option A, **or**
  **→ binaural stereo out** via Option B. Handle JUCE multi-channel bus layouts cleanly —
  that alone is a real, game-relevant competence.

## GUI (do the minimum, but do it — it's your screenshot)
- A **2D top-down position pad** (azimuth + distance) plus an **elevation slider**. Drag the
  dot, hear it move. This is visual, demoable, and makes a great README GIF — which is what a
  recruiter actually sees. Keep it plain; don't spend the budget on skinning.

---

## Ruthless MVP (if the clock is tight, this is "done")
1. VST3 in JUCE, mono/stereo → 5.1 (or 7.1).
2. Azimuth + elevation + distance parameters.
3. Vector amplitude panning (Option A) + distance attenuation.
4. A 2D position pad UI.
5. No allocations/locks in `processBlock` — say this in the README; it's a real-time flex.

## Only if time remains
- Binaural monitoring mode (Option B) · air-absorption low-pass · position automation demo.

## Deliberately skip (protect the deadline)
- Ambisonics, Doppler, SOFA-file parsing, occlusion, presets, fancy UI theming, AU/other formats.

---

## CV project entry — draft

Keep the profile line **general**; put the **specific method here.** Fill the method once you
pick A/B, and the channel format once it builds.

> **[Name] — spatial-audio panner plugin** *(open-source · VST3 / JUCE / C++)*
> - Real-time surround panner that positions a source in 3D space from azimuth, elevation, and
>   distance, computing per-channel gains via **[vector amplitude panning / VBAP]** to a
>   **[5.1 / 7.1]** output.
> - Applies acoustics fundamentals — distance attenuation **[and air-absorption filtering]** —
>   with a 2D positioning UI for real-time control.
> - **[If built:]** optional binaural (HRTF) monitoring mode for headphone auditioning.
> - Built to demonstrate applied 3D mathematics and DSP in a real-time audio-plugin context.

That last bullet is the honest "why I built this" line — it signals *deliberate, aimed-at-your-role*
work without pretending it's a commercial product.

---

## Interview talking points this unlocks
- **The math:** how you get from a source direction vector to speaker gains (and why VBAP over
  naive panning).
- **The acoustics:** why distance changes both level *and* timbre (air absorption).
- **Real-time discipline:** why nothing allocates or locks in the audio callback.
- **Channel layouts:** handling surround bus configs in JUCE.
- **The roadmap toward game audio:** "next steps would be HRTF, occlusion/obstruction, and
  driving this from an engine" — shows you see the path from your panner to *their* spatial
  audio, without claiming you've walked it yet.

---

## "Done" checklist (this is what makes it count as evidence)
- [ ] Public GitHub repo
- [ ] README with a **screenshot or GIF** of the position pad in action
- [ ] One paragraph: what it is + **why you built it** (CV framing)
- [ ] Build instructions (so a reviewer *could* run it)
- [ ] Honest scope note (what it does / doesn't do)
- [ ] A short demo clip (audio or screen capture) — optional but powerful
- [ ] The exact panning method named, so it matches your interview answers

> Reminder: the value is *credible evidence*, delivered *soon*. Resist scope creep. The moment
> the MVP works and is on GitHub, put it on the CV and start applying — keep improving it after.
