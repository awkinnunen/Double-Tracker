# Double Tracker

Create a second performance from a single bass or guitar take. Double Tracker follows changes in attack and playing level, then varies timing, pitch and touch independently. Slides, vibrato and sustaining notes keep moving between attacks.

[Try Double Tracker in your browser](https://awkinnunen.github.io/audio-plugins/#double-tracker) · [Downloads](#choose-a-build) · [Safety notice](DISCLAIMER.txt) · [Hear the default sound](downloads/DoubleTracker-Tight-Pick.wav)

![Double Tracker panel with live dry and double traces, correlation meter and stereo controls](docs/panel.png)

## What changed in 0.3.0

**Each new instance gets its own take.** Use separate instances to feed different amp models. A host that saves the full plug-in state can recall the starting seed. Duplicating a saved instance may copy its seed too. Insert fresh instances for independent timing, pitch and touch.

**HF Correlation Fix** fades the high-frequency double toward the original. The panel shows the main Mix and the target HF balance, original first. At the default 55:45 Mix, a 75% fade gives about 89:11 well above 5.5 kHz. The transition is gradual. Existing sessions can sound different. The stored `hf_fix` range remains 0–12, with 9 now mapped to 75% fade. Set it to zero to switch off the correction.

**Bass Mono** starts at 200 Hz in the plug-ins and the MOD Default preset. The browser demo uses a separate listening preset with Bass Mono at 280 Hz and HF Fix at 8 kHz / 100%. Reset restores the defaults for the version you are using.

## Disclaimer & Safety Notice

These plug-ins are provided free of charge as personal, experimental open-source projects. Testing is limited, and compatibility, stability and correct operation cannot be guaranteed.

Unexpected behaviour may include application crashes, loss or corruption of data, sudden increases in audio levels, hearing damage, equipment damage or other unintended consequences.

Always back up important projects, start with monitoring levels turned down and test the software in a non-critical environment before use.

This software is provided “AS IS”, without warranty of any kind. Use it at your own risk. To the fullest extent permitted by applicable law, the author accepts no liability for any damage or loss arising from its use.

## Choose a build

[Install on MOD from the plug-in page](https://awkinnunen.github.io/audio-plugins/#double-tracker) · [Cloud Builder recipe](https://github.com/awkinnunen/audio-plugins/blob/main/docs/mod-builder/double-tracker.mk)

Back up your boards, reduce the monitoring level and switch to a board without Double Tracker before updating. The MOD build keeps the read-only meter property used for saving boards on Starless 19. Seed recall requires LV2 State and URID mapping. This version was tested with an LV2 host under ARM emulation. Verify pedalboard recall on your hardware before a performance.

[Download Double Tracker 0.3.0](https://github.com/awkinnunen/Double-Tracker/releases/tag/v0.3.0)

| Target | Format | Installation |
| --- | --- | --- |
| MOD Dwarf | [LV2 for AArch64](downloads/DoubleTracker-0.3.0-dwarf.tar.gz) | Upload the intact tar.gz package through the MOD installation page. |
| Linux x86-64 | LV2 or VST3 | Extract the whole bundle to `~/.lv2/` or `~/.vst3/`. |
| Windows x64 | VST3 | Copy the .vst3 folder to `C:\Program Files\Common Files\VST3`. |
| macOS 11 or later | Universal VST3 or AU | Copy the bundle to `~/Library/Audio/Plug-Ins/VST3/` or `~/Library/Audio/Plug-Ins/Components/`. |

The desktop builds are available under [Releases](https://github.com/awkinnunen/Double-Tracker/releases). macOS builds are ad hoc signed and unnotarized. Windows builds are unsigned and use the Microsoft Visual C++ x64 runtime. Linux builds target Ubuntu 24.04 with X11.

On Dwarf, route one input to the effect and use both outputs. The original Dwarf URI is `urn:plugarikehitys:double-tracker` with LV2 version 2.6. Desktop LV2 has a separate URI ending in `-desktop`. For desktop use a stereo track with a centred mono signal. Stereo input is averaged to mono before processing. In a mono-only host layout you hear the sum. Dwarf supports 44.1 and 48 kHz. Desktop processing runs at 44.1 to 192 kHz and passes audio through at unsupported rates.

## Listen to the two examples

Play [**A · Tight Pick**](downloads/DoubleTracker-Tight-Pick.wav) or select [**Bright Pick**](downloads/DoubleTracker-Kirkas-plektra.wav) for bass. Toggle **HF Fix** to compare the same take with and without the fade. **New take** changes the seed. The back arrow recalls the previous take. Hold **Mono Check** to compare the sum. The correlation meter measures the output. If the bass loses weight in mono, try raising Bass Mono or reducing Width. Double-click a control to reset it.

| Control | Plug-in default | What to listen for |
| --- | --- | --- |
| Timing and Variation | 15 ms, ±3 ms | Separation between attacks. Faster playing narrows the variation. |
| Detune and Touch | ±3 cents, 50% | Small pitch differences and changing pick emphasis. |
| Bass Mono | 200 Hz | The low band comes from the original performance. Move fully left to switch it off. |
| Body Width and Width | 200%, 55% | Shape the body of the instrument first, then set the overall stereo spread. |
| Mix and Output | 55:45, 0 dB | Mix shows original first and double second, from 100:0 to 0:100. The stored control still runs from 0 to 100. Bass Mono keeps the low end from the original. |
| HF Correlation Fix | 5.5 kHz, 75% | Fade the double toward the original in the upper band. Move frequency fully right or set the amount to 0% to switch it off. |

Start with some headroom. The switch on the panel compares the effect with the mono source. Use the host bypass to retain an existing stereo input.

## Routing to four amp models

Use three fresh instances. Feed the two outputs of the first instance into the other two, one output per instance. Route the four resulting outputs to four models. For isolated original and double channels, start each instance at 50:50, Width 100%, Body Width 100%, Bass Mono Off and HF Fix Off. Keep some variation enabled. Check the combined sound in mono.

## Build and test

The [complete source ZIP](https://github.com/awkinnunen/Double-Tracker/releases/download/v0.3.0/DoubleTracker-0.3.0-source.zip) includes the pinned JUCE 7.0.11 modules and build tools. For a Git checkout run `python3 tools/vendor.py` first. See the [build workflow](.github/workflows/build.yml) for Linux development packages and compiler settings.

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release --parallel 2
python3 tools/package.py
python3 tests/host.py "build/native/DoubleTracker_artefacts/Release/VST3/Double Tracker.vst3"
```

The VST3 host test uses NumPy and Pedalboard. The packaged tests additionally check LV2 on Linux and validate AU and universal signatures on hosted macOS runners. To build for both Apple architectures configure CMake with `-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64'`.

For Dwarf, set `ARM` to the Bootlin aarch64 glibc stable 2018.02-2 `aarch64-linux-g++` executable and run `bash tools/dwarf.sh` on Linux. For the offline browser preview set `WASI_ROOT` to the usr prefix of an LLVM 22 WASI toolchain with libc++, wasi-libc and the wasm32 builtins. Run `bash web/compile.sh` and open `web/dist/double-tracker.html` or `web/dist/double-tracker-fi.html`. The player renders an eight-second mono guitar take from [web/tight-pick.wav](web/tight-pick.wav) or a four-second bass part from [web/pick.py](web/pick.py) locally.

## License

GNU GPL version 3 only. See [COPYING](COPYING) and [third-party notices](NOTICES.md).
