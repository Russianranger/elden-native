# Building Elden Native

Experimental Android build for title `0400F5802371E000`, based on [Banana Native v0.3.54](https://git.eden-emu.dev/Wick3dPhant0m/BananaNative) at `41b24b42ee94b833e90d25be37cd73d75e5926d5`. See [LICENSE](LICENSE) for upstream attribution. This is an unofficial project.

This fork's build uses the Android application ID `dev.eldennative.android.thor`; the original project's is `dev.eldennative.android`. The Java namespace stays `dev.nxnative.android` for compatibility with native code. Use `dev.eldennative.android.thor/.Launch` for frontend shortcuts.

## Build on GitHub

The [Build APK](.github/workflows/build-apk.yml) workflow builds both editions on Linux, checks the APK and keeps it for 14 days. It runs for every push to `main`, and by hand under Actions → Build APK → Run workflow. Give it a tag there, or push one such as `v0.30.2`, and the APK also lands in a draft release. Raise `VERSION` and `VERSION_CODE` in [build-standalone.py](build-standalone.py) first: Android and the app's update check compare them. The update check reads releases tagged `vX.Y` or `vX.Y.Z` and wants an asset named `Elden-Native.apk`.

## Signing

Releases of this fork are signed with one permanent key. Android installs an update only when it carries the same key, so a lost key means a new app for everyone. Its certificate's SHA-256 is

```
97:DE:13:F3:77:EE:E8:98:20:3B:A7:7E:29:D0:D1:4F:A3:22:00:8A:2E:E2:24:14:42:C8:23:B0:D4:29:62:F4
```

The key is not in this repository and must never be. To let the workflow sign, add two repository secrets under Settings → Secrets and variables → Actions: `NX_SIGN_P12` (the keystore file, base64 encoded) and `NX_SIGN_PASS` (its password). Without them the workflow's APK has a throwaway debug signature. To sign one by hand with the Android build tools:

```
apksigner sign --ks elden-native-thor.p12 --ks-type PKCS12 --out Elden-Native.apk Elden-Native-Update.apk
apksigner verify --print-certs Elden-Native.apk
```

Android installs this build beside the original `dev.nxnative.android.play` release. Back up saves in the old app, select the same game file in the new one, and import the backup before removing the old app. Later in-place updates require the same application ID and signing certificate. Keep the signing key private.

## Included source

A regular clone of this repository contains the full [runtime source](runtime/), including the Android project, graphics translator tools, renderer, third-party notices, and [upstream license](runtime/LICENSE). The original v0.3.54 snapshot is in commit `61f8a5d` under `runtime/`. Its Git tree ID is `231c05718a5dec15bab785361caa33842cdb26b4`. Later commits apply the Elden Native changes directly to these files.

The standalone build reads [the game profile](runtime/dm/games/0400F5802371E000/) and [tessellation header](runtime/dm/gfx/vk_android/vka_tess.h) in place. The standalone build fetches the pinned [MaliBridge by ASEbrahim](https://github.com/ASEbrahim/MaliBridge) revision with Git on first use. Install Android SDK CMake 3.22.1. The script builds only the Vulkan layer with the local Android adapter and includes its corresponding source and notices in the APK. Run the commands below from the repository root.

## Build the standalone APK

The build uses the Android SDK under `%LOCALAPPDATA%\Android\Sdk`, API 36, NDKs 28.2.13676358 and 30.0.16248370, a Gradle-compatible JDK, Rust with the Android ARM64 target, and the upstream Android build prerequisites. Set up the Python environment used by the build script.

```powershell
rustup target add aarch64-linux-android
python -m venv "$env:TEMP/er-nup-env"
& "$env:TEMP/er-nup-env/Scripts/python.exe" -m pip install fonttools
New-Item -ItemType Directory -Force draft
```

The script downloads what it does not compile and checks every SHA-256: the original project's v0.30 release, which holds Banana Native v0.3.54's libraries and Python home, the Turnip Gen8 V39 driver and the optional DSP library, and [Banner Standard R2](https://github.com/The412Banner/Banners-Turnip/releases/download/v27.0.0-20261217-r2/Turnip-v27.0.0-20261217-r2.zip). Files already in `draft/` are used as they are; `draft/bn-original.apk`, Banana Native's own v0.3.54 release, takes the place of the copies when it is there. Run `python build-standalone.py --dual-update --dsp` to produce `draft/Elden-Native-Update.apk` with both editions and its checksum, or without `--dual-update` for the Switch 2 edition alone. These are debug-signed Play builds.

On Linux set `ANDROID_HOME` and use a Python with fonttools, as the workflow does.

## Development

Edit files under `runtime/` directly. To review changes against the imported release, run `git diff 61f8a5d HEAD -- runtime/`. The previous patch-based workflow is preserved in Git history at `075bb43`.

See [testing notes](TESTING.md) for historical measurements and the optional tools. The older desktop scan workflow uses a separate scanner checkout at `bf88eb129dc87d83700d59c93a8dd2c598ce8b91` and local game data. The standalone build uses the checked-in profile.
