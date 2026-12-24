**MOD pedalboard saving · LV2 2.2**

Double Tracker now reports live meter frames as a read-only property. This avoids a save error in Starless 19. The meters still update while the panel is open. The plug-in URI, audio processing, port order and saved controls are unchanged.

[Install on MOD](https://builder.mod.audio/install/x_a82zcg) · Back up your boards, reduce the monitoring level and switch to a board without Double Tracker before updating. The new metadata was tested with the Starless 19 save code and a simulated device. The Dwarf package was tested under ARM emulation. Desktop downloads are unchanged.

Double Tracker 0.2.1 reduces the cost of the stereo output stage. The MOD panel requests meter data while visible and stops drawing when hidden. The original controls, presets and plug-in IDs stay in place.

Read the [audio safety notice](https://github.com/awkinnunen/Double-Tracker/blob/v0.2.1-mod.1/DISCLAIMER.txt) before use.

One extra performance for bass and guitar. [Try the Bright Pick loop and adjust the controls](https://awkinnunen.github.io/audio-plugins/#double-tracker).

Mix now reads **original:double**, from 100:0 to 0:100. Bright Pick starts at 55:45. Existing Mix automation and presets keep their values.

- **MOD Dwarf** — upload the intact 0.2.1 tar.gz package. LV2 2.2 keeps the two optional meter ports after the original controls.
- **Linux x86-64** — LV2 and VST3, built on Ubuntu 24.04.
- **Windows x64** — VST3, unsigned. Requires the Visual C++ x64 runtime.
- **macOS 11+** — [previous tested universal VST3 and AU downloads](https://github.com/awkinnunen/Double-Tracker/releases/tag/v0.2.1-ui.2). This update covers Linux, Windows and MOD.

For the desktop editions extract the full plug-in folder as described in INSTALL.txt. Use a centred mono source on a stereo track. Stereo inputs are summed to mono. [Controls, routing and build instructions](https://github.com/awkinnunen/Double-Tracker/blob/v0.2.1-mod.1/README.md).

The WAV is the default Bright Pick sound. The named source ZIP includes the pinned JUCE dependencies and all build scripts. GNU GPL version 3. SHA256SUMS covers the four plug-in downloads, source ZIP and audio example.
