# Third-party notices

## MARL-NYU HRIR repository (LISTEN subset, S001–S051)

Head-related impulse responses used for binaural rendering originate from the
**MARL-NYU HRIR repository** (Music and Audio Research Laboratory, New York
University), which reformats several public HRTF databases into a common MATLAB
format. The subset used here (subjects S001–S051) is the **LISTEN** database,
captured by IRCAM/AKG as part of the Listen research project.

- Andreopoulou, A. & Roginska, A. (2011). *Towards the creation of a standardized
  HRTF repository.* 131st AES Convention, New York.
- Warusfel, O. (2003). *LISTEN HRTF database.*
  http://recherche.ircam.fr/equipes/salles/listen/

**The raw `.mat` database is NOT redistributed in this repository** (see
`.gitignore`). It is treated as reference research data. The plugin ships only a
small, derived, single-subject binaural filter set baked into `assets/`, generated
offline by `tools/` from the original data. Anyone rebuilding from source must
obtain the MARL-NYU repository separately and place it under
`materials/marl_nyu/HRIRrepository/`.

## JUCE

Built against the JUCE framework (juce.com). JUCE is dual-licensed (personal/GPL
and commercial). This is a personal, open-source portfolio project used under the
terms applicable to that use.
