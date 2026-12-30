<p align="center"><img src="images/elden-native.svg" alt="Elden Native gold sword icon" width="128"></p>

# Elden Native Thor

A fork of [Elden Native](https://github.com/0xm3trix/elden-native) 0.30 by 0xm3trix, with changes aimed at handhelds with a 120 Hz screen and an Adreno 740, such as the AYN Thor.

**[Download Elden Native Thor for Android](https://github.com/Russianranger/elden-native/releases/latest/download/Elden-Native.apk)** · [Release notes and checksum](https://github.com/Russianranger/elden-native/releases/latest)

## What this fork changes

[THOR.md](THOR.md) says what has been seen on an AYN Thor so far and what to look for. The changes are for the Switch 2 edition, and its settings are under **Performance**.

- **Picture fixes.** Sparks, dust and some smoke are drawn whole; half of each was missing along its diagonal. Pictures the game composes while it runs have the right colors from the first start, instead of after a restart.
- **The hold at 30 FPS on 120 Hz screens.** With **60 FPS timing** on and the frame rate cap at 60, the app tries a different way of handing over frames for a few seconds and keeps it only while frames come at least 6% faster. The original app does something similar on 60 Hz screens only.
- **Even frame pacing.** At a cap of 30 or 40 every frame stays on the screen for the same time. Console mode asks for the screen's 120 Hz mode, where a late frame is noticed less. New in 0.30.3.
- **Less heat at 30 FPS.** The game waited for its next frame with a processor core running at full speed. Now that core rests. New in 0.30.3.
- **Mods (experimental).** **Performance → Game → Mods** takes a `.zip` with replacement files. While a mod is on, the game uses a copy of your save. Most mods are made for the PC and may not work; [THOR.md](THOR.md#mods) says what to expect. New in 0.30.3.
- **The fastest core for the game's main thread.** Android left that thread on a middle core while the fastest one idled. Not yet measured on a device. New in 0.30.5, on the branch `overhaul`.
- **Rules of our own (in test).** A mod can be one text file that changes values of the game's own rule tables while it runs, such as what a spell does or how fast FP comes back. The base for an overhaul of our own, with undead that fight for you as its first part; [THOR.md](THOR.md#our-own-overhaul) says what works and what to try next. New in 0.30.4 and 0.31.0, on the branch `overhaul`.
- **An even 40 FPS.** A cap of 40 or 45 lifts the game's own wait for 30 FPS and asks for the screen's 120 Hz mode, where every frame at 40 stays for three refreshes. Set the device's own refresh rate to 120 Hz, or it stays at 60.
- **Console mode (experimental).** **Picture → Console mode** runs the game's handheld mode with a 3D picture of 1536 × 864, 1280 × 720 or 960 × 540, smoothed over several frames as the game expects. Menus and text stay at 1080p. Based on work by [s7oth](https://github.com/0xm3trix/elden-native/pull/14), who measured it on an Odin 3. Go back to **Docked** if the picture looks wrong.
- **Less memory on devices with 12 GB or less.**

### Coming from the original app

This fork has its own app ID and signing key, so it installs beside the original instead of updating it. Back up your save there (**Saves → Back up saves**), add and prepare the game here, then import the backup. Later releases of this fork update it in place.

Please report problems with this fork here, not to the original project.

Play **Elden Ring** on Android using either the **Nintendo Switch 2** or **PlayStation 4** edition, all within a single APK.

Elden Native features on-device game preparation, custom mobile touch controls, widescreen support and configurable performance settings.

**The APK does not include any game files. You must provide your own copy of the game.**

## Supported editions

| Edition | Status | Game format |
|---|---|---|
| Nintendo Switch 2 | Supported | `.nup` |
| PlayStation 4 | Experimental | `.pkg` or extracted game folder |

## Before you download

- **Android** — Android 13 or newer.
- **Processor** — 64-bit ARM processor.
- **Storage** — Sufficient space for your game files, preparation and shader cache.

### Nintendo Switch 2

- Elden Ring Tarnished Edition version **1.0.1**.
- Title ID `0400F5802371E000`.
- Approximately 44 GB for the original game file, plus additional storage for preparation.

### PlayStation 4

- Compatible ARM64 processor with RCpc support.
- 4 KB memory pages.
- Your own PS4 game package or extracted game folder.
- Supported versions are **1.00** (base game) and **1.17** (update). Install the base game before applying the update.
- Recognized title IDs are `CUSA18581`, `CUSA18723`, `CUSA28527` and `CUSA28863`.

> **PS4 support is experimental.** Compatibility, performance and stability may vary between devices.

## Install Elden Native

1. [Download Elden-Native.apk](https://github.com/Russianranger/elden-native/releases/latest/download/Elden-Native.apk).
2. Open the APK and allow installation from this source if prompted.
3. Tap **Install**, then **Open**.

## Add your game

### Nintendo Switch 2

1. Select **Switch 2** on the home screen.
2. Tap **Add game** and select your `.nup` file.
3. Tap **Verify and continue** to check for damaged game files, or **Skip**.
4. Tap **Prepare** and wait for shader preparation to finish.
5. Tap **Launch Game**.

Keep your `.nup` file in its original location after importing it.

### PlayStation 4

1. Select **PS4** on the home screen.
2. Select your extracted game folder containing `eboot.bin`, or choose **Install PKG**.
3. Follow the on-screen preparation instructions.
4. Once preparation finishes, tap **Launch Game** on the home screen.

## Graphics and performance

Graphics and performance are still being tested and optimized across both editions. Frame rates, visual quality and stability may vary depending on your device.

## Protect your saves

**Back up before uninstalling, clearing app storage, or switching phones.** Those actions can leave you without access to your local save.

### Nintendo Switch 2

1. In the game, choose **System → Quit Game** and wait for the title screen.
2. On the Elden Native home screen, choose **Saves → Back up saves**. Keep the backup ZIP outside the app’s folder.
3. On a new phone, install Elden Native and add the same game. Open **Saves → Import save** and select the ZIP. Back up any existing progress on that phone first.

### PlayStation 4

Versions **1.00** and **1.17** use separate saves. A PS4 save backup ZIP includes both versions.

## Quick fixes for Switch 2

- **Black screen or stuck loading?** Open **Performance → Storage → Verify game files**. Keep Elden Native open while it checks the contents of your `.nup`. If it reports damage, copy the original file again and repeat the check. Verification leaves your saves untouched.
- **The game file disappeared from the list.** Tap **Add game** and select the original `.nup` again. Check that the filename ends in lowercase `.nup`.
- **Launch Game is unavailable after an update.** Finish shader preparation. Elden Native reuses a complete, compatible shader library.
- **Prepare fails.** Check free storage and confirm that the game version and title ID match the ones above.

## Credits

- [Elden Native](https://github.com/0xm3trix/elden-native) by 0xm3trix — The project this is a fork of.
- [s7oth](https://github.com/0xm3trix/elden-native/pull/14) — Handheld mode and the 120 Hz request for 40 FPS.
- [Banana Native v0.3.54](https://git.eden-emu.dev/Wick3dPhant0m/BananaNative) — Nintendo Switch 2 runtime.
- [Daedalus](https://github.com/erickmendes22/Elden-Ring-Daedalus-Android) — PlayStation 4 runtime.
- [MaliBridge](https://github.com/ASEbrahim/MaliBridge) — Experimental Mali GPU compatibility.

Elden Native is an unofficial project. See the [runtime source](runtime/), [build guide](BUILDING.md), [testing notes](TESTING.md), and [license](LICENSE).

### Experimental Mali support

[MaliBridge by ASEbrahim](https://github.com/ASEbrahim/MaliBridge) provides the optional Vulkan compatibility layer for Arm GPUs. Elden Native adds an Android device-layer adapter. The standalone APK includes the adapted source and notices based on [this revision](https://github.com/ASEbrahim/MaliBridge/tree/98abe0c06eef8c3a3cf42b758af0c60a2da0ffd4) in `assets/MaliBridge-source.zip` (GPL-3.0-or-later). Device compatibility is still being tested.
