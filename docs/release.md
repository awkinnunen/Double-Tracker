This UI revision adds the outlined wave logo on a transparent background to the MOD, LV2, VST3 and AU panels. Processing, automation and saved settings are unchanged.

Read the [audio safety notice](https://github.com/awkinnunen/Double-Tracker/blob/v0.2.1-ui.2/DISCLAIMER.txt) before use.

One extra performance for bass and guitar. [Try the Bright Pick loop and adjust the controls](https://awkinnunen.github.io/audio-plugins/#double-tracker).

Mix now reads **original:double**, from 100:0 to 0:100. Bright Pick starts at 55:45. Existing Mix automation and presets keep their values.

- **MOD Dwarf** — upload the intact 0.2.1 tar.gz package. Its loadable DSP sections match the build tested on the pedal.
- **Linux x86-64** — LV2 and VST3, built on Ubuntu 24.04.
- **Windows x64** — VST3, unsigned. Requires the Visual C++ x64 runtime.
- **macOS 11+** — universal VST3 and AU for Apple silicon and Intel. Ad hoc signed without notarization.

For the desktop editions extract the full plug-in folder as described in INSTALL.txt. Use a centred mono source on a stereo track. Stereo inputs are summed to mono. [Controls, routing and build instructions](https://github.com/awkinnunen/Double-Tracker/blob/v0.2.1-ui.2/README.md).

The WAV is the default Bright Pick sound. The named source ZIP includes the pinned JUCE dependencies and all build scripts. GNU GPL version 3. SHA256SUMS covers the six plug-in downloads, source ZIP and audio example.
