Double Tracker 0.3.0 gives each new instance independent timing, tuning and touch. Try three fresh instances before four amp models, or use one to widen a bass part.

- **Bass Mono** starts at 200 Hz. Mix reads **original:double** and starts at 55:45.
- **HF Correlation Fix** fades the high-frequency double toward the original. The default 75% fade targets 89:11 above the 5.5 kHz transition. The panel displays both balances.
- **[Try the demo](https://awkinnunen.github.io/audio-plugins/#double-tracker)** with the new Tight Pick guitar loop or the Bright Pick bass. The browser has its own listening preset with Bass Mono at 280 Hz and HF Fix at 8 kHz / 100%. Switch HF Fix in and out on the same take, or choose New take to change the seed.

**Updating existing sessions**
The HF control keeps its stored 0–12 range. A saved value of 9 now means 75% fade, so the high end of existing sessions may change. The plug-in IDs and port order are unchanged. A host that recalls the full plug-in state can restore the seed. Boards saved without a seed start with a new one. On MOD, back up your boards, turn the volume down and switch to another board before updating.

| Platform | Download |
| --- | --- |
| MOD Dwarf | LV2 2.6, AArch64 tar.gz. The read-only display property for Starless 19 is retained. |
| Linux x86-64 | LV2 and VST3, built on Ubuntu 24.04 |
| Windows x64 | VST3, unsigned. Requires the Visual C++ x64 runtime |
| macOS 11 or later | Universal VST3 and AU for Apple silicon and Intel, ad hoc signed and unnotarized |

The Dwarf package was tested under ARM emulation at 44.1 and 48 kHz. Hardware recall has yet to be verified. The named source ZIP includes the JUCE sources and build scripts. The two stereo WAVs use the default settings. SHA256SUMS covers the six plug-in downloads, source ZIP and both audio examples.

[Installation and routing](https://github.com/awkinnunen/Double-Tracker/blob/v0.3.0/README.md) · [Safety notice](https://github.com/awkinnunen/Double-Tracker/blob/v0.3.0/DISCLAIMER.txt) · [GPLv3](https://github.com/awkinnunen/Double-Tracker/blob/v0.3.0/COPYING)
