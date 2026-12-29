# Licensing

GRAVEDRIFT's plugin is free software. Copyright (C) 2026 Nola Drift.

- **The synth** is the GRAVEDRIFT firmware, 4.4.1, turned into C by `tools/make_engine.sh`. It is **GPL-3.0-only**. It is made from
  [GHOULBOX](https://github.com/jasonpersinger/ghoulbox-fm1-dungeon-synth) by Jason Persinger, which is built on
  [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (@kurogedelic), Hügelton Instruments. Its source is
  [SammiBabe666/gravedrift](https://github.com/SammiBabe666/gravedrift) at tag `v4.4.1`, and everything it contains (DaisySP, Rings,
  msfa, the fonts, the recordings) is listed in that repository's
  [LICENSING.md](https://github.com/SammiBabe666/gravedrift/blob/v4.4.1/LICENSING.md).
- **The plugin's own code** (`source/`, `engine/plugin_engine.c`, `tools/`, `tests/`) is **GPL-3.0-only**.
- **[JUCE](https://github.com/juce-framework/JUCE)** 8 is used under the **AGPL-3.0**, with the VST3 SDK it carries (MIT). A build that holds
  both is under the GPL-3.0 and the AGPL-3.0 together (section 13 of each allows it).
- **WABT's wasm2c runtime** (`engine/wasm-rt/`): Apache-2.0, `engine/wasm-rt/LICENSE-WABT.txt`.
- **`assets/panel.png`**: from a photograph of her own FM-1 by Nola Drift, with her logo. Lettering in VT323 and Pirata One, and
  `assets/Inter-SemiBold-subset.otf`, a subset of Inter (The Inter Project Authors): SIL OFL 1.1.

VST is a trademark of Steinberg Media Technologies GmbH. M-VAVE and FM-1 are trademarks of their owners, OP-XY of teenage engineering.
This is unofficial, and not affiliated with or endorsed by any of them. No warranty.
