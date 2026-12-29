"""Rebuild the standalone play APK on Windows or Linux (GitHub Actions uses Linux)."""
import argparse
import runpy
import hashlib
import io
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time
import urllib.request
import zipfile

# This fork's own app. Its signing key differs from the original project's, and Android refuses to
# update an app signed with another key, so it installs beside the original instead of over it.
FORK_ID = "dev.eldennative.android.thor"
FORK_LABEL = "Elden Native Thor"
VERSION = "0.30.4"
VERSION_CODE = 3004  # major * 100000 + minor * 100 + patch

root = Path(__file__).resolve().parent
out = root / "draft"
stage = out / "native-stage"
apk = out / "bn-original.apk"
app = root / "runtime/android/app"
os.chdir(root)
parser = argparse.ArgumentParser()
parser.add_argument("--dual", action="store_true", help="Build the isolated Switch 2 and PS4 test app")
parser.add_argument("--dual-tests", action="store_true", help="Also build the emulator-only test runner")
parser.add_argument("--dual-update", action="store_true", help="Build both editions for the existing Elden Native installation")
parser.add_argument("--dsp", action="store_true", help="Include the optional Snapdragon NPU library when draft/ has none")
args = parser.parse_args()
if args.dual_update and (args.dual or args.dual_tests):
    parser.error("--dual-update requires the main app identity")
dual = args.dual or args.dual_tests or args.dual_update
extra = ["-PnxPs4Main=true"] if args.dual_update else []
if dual:
    stage_ps4 = runpy.run_path(str(root / "runtime/android/prepare_ps4.py"))["stage"]()
    extra.append(f"-PnxPs4Stage={stage_ps4}")
(out / "native-stage/lib").mkdir(parents=True, exist_ok=True)


def fetch(path, url, digest):
    """Download a pinned build input once."""
    if path.exists():
        return
    print("Downloading", path.name, flush=True)
    request = urllib.request.Request(url, headers={"User-Agent": "elden-native-build"})
    for wait in (5, 20, None):
        try:
            with urllib.request.urlopen(request, timeout=120) as response:
                data = response.read()
            break
        except OSError:
            if wait is None:
                raise
            time.sleep(wait)
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"Unexpected download: {path.name}")
    path.write_bytes(data)


# The original project's v0.30 release holds every prebuilt part this build does not compile: the
# libraries and Python home of Banana Native v0.3.54, the V39 driver and the optional DSP library.
release = out / "elden-native-v0.30.apk"
release_sha = "086a88f08867a821d6475327a1258885ca9895d1dd0e2a92af4145e48fb54d45"
fetch(release, "https://github.com/0xm3trix/elden-native/releases/download/v0.30/Elden-Native.apk", release_sha)
if hashlib.sha256(release.read_bytes()).hexdigest() != release_sha:
    raise ValueError("Expected the original project's v0.30 release")
# Banana Native's own v0.3.54 release takes its place when draft/ has it.
if not apk.exists():
    apk = release
elif hashlib.sha256(apk.read_bytes()).hexdigest() != "462157f548bbbd12fb632720333985899afcfc89e667e44beace58e508116ebc":
    raise ValueError("Expected the same Banana Native v0.3.54 Android release used for this build")


def unpack(path, member):
    """Take one of the release's files, unless draft/ already has it."""
    if not path.exists():
        with zipfile.ZipFile(release) as z:
            path.write_bytes(z.read(member))


libs = stage / "lib"
drivers = {
    "Turnip_Gen8_V39.zip": "572e415c11b636ea2a4c4968c60a9b24e459302549c8ea38e814dbd07e40654d",
    "Turnip-v27.0.0-20261217-r2.zip": "e7a8c20e62a3e29b6291cbc0841fc6bf3bc65f63c6e8ed4fa87c1c238955c869",
}
assets = stage / "turnip-assets"
(assets / "drivers").mkdir(parents=True, exist_ok=True)
unpack(out / "Turnip_Gen8_V39.zip", "assets/drivers/Turnip_Gen8_V39.zip")
fetch(out / "Turnip-v27.0.0-20261217-r2.zip",
      "https://github.com/The412Banner/Banners-Turnip/releases/download/v27.0.0-20261217-r2/Turnip-v27.0.0-20261217-r2.zip",
      drivers["Turnip-v27.0.0-20261217-r2.zip"])
for name, digest in drivers.items():
    if hashlib.sha256((out / name).read_bytes()).hexdigest() != digest:
        raise ValueError(f"Unexpected driver archive: {name}")
    shutil.copyfile(out / name, assets / "drivers" / name)
skel = out / "libthorflow_skel.so"
if args.dsp:
    unpack(skel, "assets/lsfg/libthorflow_skel.so")
packed_skel = assets / "lsfg" / skel.name
if skel.exists():
    if hashlib.sha256(skel.read_bytes()).hexdigest() != "9f5082b66836784283cbe0d3f289b2db37c57c5e740b84474a74aaa4678eb539":
        raise ValueError("Expected the verified lsfg-hexagon a931d0b library with BacterIA")
    packed_skel.parent.mkdir(exist_ok=True)
    shutil.copyfile(skel, packed_skel)
else:
    packed_skel.unlink(missing_ok=True)
libs.mkdir(exist_ok=True, parents=True)
with zipfile.ZipFile(apk) as z:
    for lib in ("python3.14", "nxpack", "zbicdec", "cra", "dmsh_xlate", "SPIRV-Tools-shared"):
        name = "lib" + lib + ".so"
        (libs / name).write_bytes(z.read("lib/arm64-v8a/" + name))
    with zipfile.ZipFile(io.BytesIO(z.read("assets/pack/python.zip"))) as python_home:
        python_home.extractall(stage / "python")

windows = os.name == "nt"
exe = ".exe" if windows else ""
sdk = Path(os.environ["LOCALAPPDATA"]) / "Android/Sdk" if windows else Path(os.environ["ANDROID_HOME"])
python = Path(os.environ["TEMP"]) / "er-nup-env/Scripts/python.exe" if windows else Path(sys.executable)
toolchain = sdk / "ndk/30.0.16248370/toolchains/llvm/prebuilt" / ("windows-x86_64" if windows else "linux-x86_64") / "bin"
os.environ.update(ANDROID_HOME=str(sdk), PYTHONUTF8="1",
                  CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER=str(toolchain / ("aarch64-linux-android33-clang" + (".cmd" if windows else ""))),
                  RUSTFLAGS="-C link-arg=-Wl,-z,max-page-size=16384")
subprocess.run([python, "-c", "import fontTools"], check=True)
subprocess.run(["cargo", "build", "--locked", "--release", "--target", "aarch64-linux-android",
                "--manifest-path", "decoder/Cargo.toml"], check=True)
shutil.copyfile("decoder/target/aarch64-linux-android/release/liber_dcx.so", libs / "liber_dcx.so")
# Build only the standalone Vulkan layer. Keep its exact source (including
# COPYING notices and third-party licences) with the separately loaded .so.
revision = "98abe0c06eef8c3a3cf42b758af0c60a2da0ffd4"
bridge = out / "MaliBridge"
if not bridge.exists():
    subprocess.run(["git", "init", str(bridge)], check=True)
git = ["git", "-C", str(bridge)]
if subprocess.run(git + ["cat-file", "-e", revision], stderr=subprocess.DEVNULL).returncode:
    subprocess.run(git + ["fetch", "--depth=1", "https://github.com/ASEbrahim/MaliBridge.git", revision], check=True)
source = out / ("mb-" + revision)
archive = assets / "MaliBridge-source.zip"
upstream = out / ("mb-" + revision + ".zip")
subprocess.run(git + ["archive", "--format=zip", "-o", str(upstream), revision], check=True)
# Android's loader requires identical exported instance and device layer
# properties to chain vkCreateDevice. Package the adapted source alongside it.
adapter = root / "runtime/android/mali/device-layer.inc"
with zipfile.ZipFile(upstream) as z, zipfile.ZipFile(archive, "w") as packaged:
    for entry in z.infolist():
        if entry.is_dir():
            continue
        data = z.read(entry)
        if entry.filename == "layer/layer.cpp":
            data = data.replace(b"VK_LAYER_MALIBRIDGE_compat", b"VK_LAYER_ELDEN_compat")
            data = data.replace(b"MaliBridge Compatibility & Feature Emulation Layer for Arm Mali",
                                b"Elden Native Android compatibility layer (modified)")
            data += b"\n" + adapter.read_bytes()
        target = source / entry.filename
        if not target.is_file() or target.read_bytes() != data:
            target.parent.mkdir(exist_ok=True, parents=True)
            target.write_bytes(data)
        packaged.writestr(entry, data)
cm = sdk / "cmake/3.22.1/bin"
build = out / ("mb-build-" + revision[:8])
subprocess.run([cm / ("cmake" + exe), "-S", source, "-B", build, "-G", "Ninja",
                f"-DCMAKE_MAKE_PROGRAM={cm / ('ninja' + exe)}",
                f"-DCMAKE_TOOLCHAIN_FILE={sdk / 'ndk/30.0.16248370/build/cmake/android.toolchain.cmake'}",
                "-DANDROID_ABI=arm64-v8a", "-DANDROID_PLATFORM=android-29",
                "-DANDROID_STL=c++_static", "-DCMAKE_BUILD_TYPE=Release"], check=True)
layer = "VkLayer_malibridge_compat"
subprocess.run([cm / ("cmake" + exe), "--build", build, "--target", layer, "-j", "4"], check=True)
layer_lib = "lib" + layer + ".so"
shutil.copyfile(build / layer_lib, libs / layer_lib)
subprocess.run([app / ("gradlew.bat" if windows else "gradlew"), "-PnxGames=0400F5802371E000", "-PnxPlay=true",
                f"-PnxForkId={FORK_ID}", f"-PnxForkLabel={FORK_LABEL}",
                *extra, f"-PnxVersion={VERSION}", f"-PnxVersionCode={VERSION_CODE}",
                f"-PnxTurnipAssets={assets}",
                "-PnxPackEngine=native", f"-PnxPackStage={stage}", f"-PnxPython={python}",
                "--max-workers=3", "assembleDebug",
                *(["assembleDebugAndroidTest"] if args.dual_tests else [])], cwd=app, check=True)
artifact = app / "build/outputs/apk/debug/nxnative-debug.apk"
with zipfile.ZipFile(artifact) as z:
    for name, digest in drivers.items():
        if hashlib.sha256(z.read("assets/drivers/" + name)).hexdigest() != digest:
            raise ValueError(f"Bundled driver archive differs from the original: {name}")
    for name in ("lib/arm64-v8a/" + layer_lib, "assets/MaliBridge-source.zip", "assets/pack/python.zip", "assets/pack/tools.zip", "lib/arm64-v8a/liber_dcx.so",
                 "lib/arm64-v8a/libnxpack.so", "lib/arm64-v8a/libdmsh_xlate.so"):
        z.getinfo(name)
    if dual:
        for lib in ("ps4platform", "bbprepare", "bbgpu", "main", "SDL3", "orbis_pkg", "ps4_hook_impl", "hook_impl"):
            z.getinfo("lib/arm64-v8a/lib" + lib + ".so")
        z.getinfo("assets/ps4/licenses.txt")
target = out / ("Elden-Native-Update.apk" if args.dual_update else "Elden-Native-Dual.apk" if dual else "Elden-Native.apk")
shutil.copyfile(artifact, target)
target.with_suffix(".apk.sha256").write_text(hashlib.sha256(target.read_bytes()).hexdigest() + "  " + target.name + "\n", encoding="ascii")
