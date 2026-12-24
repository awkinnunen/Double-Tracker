# Double Tracker

Create a second performance from a single bass or guitar take. Double Tracker follows changes in attack and playing level, then varies timing, pitch and touch independently. Slides, vibrato and sustaining notes keep moving between attacks.

[Try Bright Pick in your browser](https://awkinnunen.github.io/audio-plugins/#double-tracker) · [Downloads](#choose-a-build) · [Safety notice](DISCLAIMER.txt) · [Hear the default sound](downloads/DoubleTracker-Kirkas-plektra.wav)

![Double Tracker panel with live dry and double traces, correlation meter and stereo controls](docs/panel.png)

## Disclaimer & Safety Notice

These plug-ins are provided free of charge as personal, experimental open-source projects. Testing is limited, and compatibility, stability and correct operation cannot be guaranteed.

Unexpected behaviour may include application crashes, loss or corruption of data, sudden increases in audio levels, hearing damage, equipment damage or other unintended consequences.

Always back up important projects, start with monitoring levels turned down and test the software in a non-critical environment before use.

This software is provided “AS IS”, without warranty of any kind. Use it at your own risk. To the fullest extent permitted by applicable law, the author accepts no liability for any damage or loss arising from its use.

## Choose a build

**MOD pedalboard saving · LV2 2.2**

Double Tracker now reports live meter frames as a read-only property. This avoids a save error in Starless 19. The meters still update while the panel is open. The plug-in URI, audio processing, port order and saved controls are unchanged.

[Install on MOD](https://builder.mod.audio/install/x_a82zcg) · [Cloud Builder recipe](https://github.com/awkinnunen/audio-plugins/blob/main/docs/mod-builder/double-tracker.mk)

Save your pedalboard and turn down the volume. Connect your Dwarf, Duo or Duo X over USB and select **Install** in MOD Cloud Builder.

[Download Double Tracker 0.2.1 · MOD save fix](https://github.com/awkinnunen/Double-Tracker/releases/tag/v0.2.1-mod.1)

| Target | Format | Installation |
| --- | --- | --- |
| MOD Dwarf | [LV2 for AArch64](downloads/DoubleTracker-0.2.1-dwarf.tar.gz) | Upload the intact tar.gz package through the MOD installation page. |
| Linux x86-64 | LV2 or VST3 | Extract the whole bundle to `~/.lv2/` or `~/.vst3/`. |
| Windows x64 | VST3 | Copy the .vst3 folder to `C:\Program Files\Common Files\VST3`. |
| macOS 11 or later | [Universal VST3 or AU · previous build](https://github.com/awkinnunen/Double-Tracker/releases/tag/v0.2.1-ui.2) | Copy the bundle to `~/Library/Audio/Plug-Ins/VST3/` or `~/Library/Audio/Plug-Ins/Components/`. |

The desktop builds are available under [Releases](https://github.com/awkinnunen/Double-Tracker/releases). macOS builds are ad hoc signed and unnotarized. Windows builds are unsigned and use the Microsoft Visual C++ x64 runtime. Linux builds target Ubuntu 24.04 with X11.

On Dwarf, route one input to the effect and use both outputs. The original Dwarf URI is `urn:plugarikehitys:double-tracker` with LV2 version 2.2. There are two optional LV2 Atom ports at the end of the MOD port list. MOD save fixs pause when the panel is hidden. Existing control values and audio connections are preserved. Desktop LV2 has a separate URI ending in `-desktop`. For desktop use a stereo track with a centred mono signal. Stereo input is averaged to mono before processing. In a mono-only host layout you hear the sum. Dwarf supports 44.1 and 48 kHz. Desktop processing runs at 44.1 to 192 kHz and passes audio through at unsupported rates.

## Start with Bright Pick

Play the loop, then hold **Mono Check** to compare the sum. Watch the two traces as the cursor writes across the panel. The correlation meter measures the output. If the bass loses weight in mono, try raising Bass Mono or reducing Width. Double-click a control to reset it.

| Control | Default | What to listen for |
| --- | --- | --- |
| Timing and Variation | 15 ms, ±3 ms | Separation between attacks. Faster playing narrows the variation. |
| Detune and Touch | ±3 cents, 50% | Small pitch differences and changing pick emphasis. |
| Bass Mono | 200 Hz | The low band comes from the original performance. Move fully left to switch it off. |
| Body Width and Width | 200%, 55% | Shape the body of the instrument first, then set the overall stereo spread. |
| Mix and Output | 55:45, 0 dB | Mix shows original first and double second, from 100:0 to 0:100. The stored control still runs from 0 to 100. Bass Mono keeps the low end from the original. |
| HF Correlation Fix | 5.5 kHz, 9 dB | Opposite high shelves on Mid and Side. Move frequency fully right to switch it off. |

Start with some headroom. The Mid boost can raise peaks. The switch on the panel compares the effect with the mono source. Use the host bypass to retain an existing stereo input.

## Build and test

The [complete source ZIP](https://github.com/awkinnunen/Double-Tracker/releases/download/v0.2.1-mod.1/DoubleTracker-0.2.1-source.zip) includes the pinned JUCE 7.0.11 modules and build tools. For a Git checkout run `python3 tools/vendor.py` first. See the [build workflow](.github/workflows/build.yml) for Linux development packages and compiler settings.

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release --parallel 2
python3 tools/package.py
python3 tests/host.py "build/native/DoubleTracker_artefacts/Release/VST3/Double Tracker.vst3"
```

The VST3 host test uses NumPy and Pedalboard. The packaged tests additionally check LV2 on Linux and validate AU and universal signatures on hosted macOS runners. To build for both Apple architectures configure CMake with `-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64'`.

For Dwarf, set `ARM` to the Bootlin aarch64 glibc stable 2018.02-2 `aarch64-linux-g++` executable and run `bash tools/dwarf.sh` on Linux. For the offline browser preview set `WASI_ROOT` to the usr prefix of an LLVM 22 WASI toolchain with libc++, wasi-libc and the wasm32 builtins. Run `bash web/compile.sh` and open `web/dist/double-tracker.html`. The demo uses a synthesized four-second bass part from [web/pick.py](web/pick.py). The player renders locally.

## License

GNU GPL version 3 only. See [COPYING](COPYING) and [third-party notices](NOTICES.md).
