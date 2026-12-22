"""The z3d package for Android (arm64-v8a), cross-built here with the NDK against android-port's
libraries and assembled by Gradle from platform/android.

    lib/arm64-v8a/      libmain.so: the app with the core, SDL3_ttf, SDL3_image and FreeType linked in;
                        libSDL3.so and libc++_shared.so beside it
    assets/package.zip  what the app reads (package.py app_contents) and the setup's kit/ (kit.py), which the
                        app unpacks once per package (AppFiles.java); package.stamp names its contents

Signed with the SDK's debug key: a release key is the maintainer's, and no build makes one.
"""

from __future__ import annotations

import hashlib
import os
import shutil
import subprocess
import tempfile
import tomllib
import zipfile
from pathlib import Path

from z3dmods import android_icon, app, config, kit, package, sources
from z3dmods.app_keys import AppKeys
from z3dmods.config import Config

APK = f"{config.PRODUCT}-arm64.apk"
NDK = "28.2.13676358"
ABI = "arm64-v8a"
# What Azahar's own Android frontend asks for.
MIN_API = 29
# The API android-port's libraries are built for (android-port-profile.json).
LIBRARIES_API = 21
BUILD_TOOLS = "36.1.0"
# What a cross find_package searches: the core's prefix and the libraries'.
SEARCHED = ("CMAKE_PREFIX_PATH", "CMAKE_FIND_ROOT_PATH")
# The NDK's libc++ keeps std::jthread behind this flag. The core has a jthread of its own for a library
# without one, so the core and the app must agree on it.
CXX_FLAGS = "-fexperimental-library"
# The only files a package may never hold: dumps and keys.
PRIVATE = (".3ds", ".cci", ".cia", ".cxi", ".keystore", ".jks", ".p12")


def _ndk(cfg: Config) -> Path:
    ndk = cfg.android_sdk / "ndk" / NDK
    if not ndk.is_dir():
        raise RuntimeError(f"the Android NDK {NDK} is missing: sdkmanager 'ndk;{NDK}' into {cfg.android_sdk}")
    return ndk


def _work(cfg: Config) -> Path:
    return cfg.repo / "build" / "android"


def _libraries(cfg: Config) -> Path:
    """android-port's prefix, shared by every project that builds with this NDK."""
    return Path.home() / ".local/share/android-port-deps" / f"ndk-{NDK}" / f"android-{LIBRARIES_API}" / ABI


def _port(cfg: Config, *words: str) -> None:
    checkout = sources.folder(cfg, "android-port")
    subprocess.run(["uv", "run", "--directory", str(checkout), "--frozen", "python", "tools/android_port.py", *words],
                   check=True)


def _port_python(cfg: Config, code: str, *words: str) -> str:
    """What `code` prints, run on android-port's functions, which its command line does not have."""
    checkout = sources.folder(cfg, "android-port")
    return subprocess.run(["uv", "run", "--directory", str(checkout), "--frozen", "python", "-c",
                           "import sys; sys.path.insert(0, 'tools'); from pathlib import Path; import android_port; " + code,
                           *words], check=True, capture_output=True, text=True).stdout.strip()


def _flags(cfg: Config) -> list[str]:
    core = app.core_prefix(cfg, BUILDER)
    cached = [f"-DCMAKE_{language}_COMPILER_LAUNCHER=ccache" for language in ("C", "CXX")] if shutil.which("ccache") else []
    searched = f"{core};{_libraries(cfg)}"
    return [f"-DCMAKE_TOOLCHAIN_FILE={_ndk(cfg) / 'build/cmake/android.toolchain.cmake'}",
            f"-DANDROID_ABI={ABI}", f"-DANDROID_PLATFORM=android-{MIN_API}", "-DANDROID_STL=c++_shared",
            "-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON", "-DAZAHAR_CORE_STATIC=ON", "-DENABLE_LTO=OFF",
            *(f"-D{key}={searched}" for key in SEARCHED), *cached, *sources.package_flags(cfg, cxx=CXX_FLAGS)]


BUILDER = app.Builder(f"ndk-{NDK}", lambda cfg: _work(cfg) / "app", app.run_here, _flags, compilers=(),
                      binary="libmain.so")


def _version(cfg: Config) -> tuple[str, int]:
    """The product's version and the number Android orders its updates by."""
    name = tomllib.loads((cfg.repo / "pyproject.toml").read_text())["project"]["version"]
    major, minor, patch = map(int, name.split("."))
    return name, major * 10000 + minor * 100 + patch


def _archive(folder: Path, assets: Path) -> None:
    """`folder` as the APK's package.zip, and the stamp that changes with any byte of it."""
    digest = hashlib.sha256()
    with zipfile.ZipFile(assets / "package.zip", "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(p for p in folder.rglob("*") if p.is_file()):
            name = path.relative_to(folder).as_posix()
            data = path.read_bytes()
            digest.update(f"{name}\n{len(data)}\n".encode() + data)
            archive.writestr(zipfile.ZipInfo(name), data, zipfile.ZIP_DEFLATED)
    (assets / "package.stamp").write_text(digest.hexdigest() + "\n")


def _project(cfg: Config, project: Path) -> None:
    """The Gradle project: ours, with SDL's and android-port's Java and the Gradle wrapper."""
    source = cfg.repo / "platform" / "android"
    if project.exists():
        shutil.rmtree(project)
    shutil.copytree(source, project, ignore=shutil.ignore_patterns("android-port-profile.json", "gradle-wrapper.properties"))
    _port_python(cfg, "android_port.stage_gradle_runtime(Path(sys.argv[1]), Path(sys.argv[2]))",
                 str(_libraries(cfg)), str(project))
    shutil.copyfile(source / "gradle-wrapper.properties", project / "gradle/wrapper/gradle-wrapper.properties")


def _inspect(cfg: Config, apk: Path) -> None:
    """Refuses an APK that lacks a part it runs on, or holds a dump or a key."""
    _port_python(cfg, "android_port.inspect_apk_runtime(Path(sys.argv[1]), sys.argv[2])", str(apk), ABI)
    with zipfile.ZipFile(apk) as outer, outer.open("assets/package.zip") as file, zipfile.ZipFile(file) as inner:
        found = [name for name in [*outer.namelist(), *inner.namelist()] if name.lower().endswith(PRIVATE)]
    if found:
        raise RuntimeError(f"{apk.name} holds {', '.join(found)}")
    with tempfile.TemporaryDirectory() as unpacked, zipfile.ZipFile(apk) as outer:
        outer.extractall(unpacked, [name for name in outer.namelist() if name.startswith("lib/")])
        package.check_private(cfg, Path(unpacked))
    signer = _port_python(cfg, "print(android_port.verify_apk_signature(Path(sys.argv[1]), Path(sys.argv[2]), "
                          "sys.argv[3], int(sys.argv[4])))", str(apk), str(cfg.android_sdk), BUILD_TOOLS, str(MIN_API))
    print(f"package: signed by {signer} (debug)", flush=True)


def _licenses(cfg: Config, licenses: Path) -> None:
    """The licences the libraries linked into the app installed into their prefix."""
    for folder in sorted((_libraries(cfg) / "share" / "licenses").glob("*")):
        shutil.copytree(folder, licenses / folder.name)


def folder(cfg: Config) -> Path:
    return cfg.repo / "build" / "package" / "android"


def build(cfg: Config, out: Path) -> Path:
    """Builds the APK in `out` from this checkout, replacing an earlier one."""
    work = _work(cfg)
    work.mkdir(parents=True, exist_ok=True)
    profile = cfg.repo / "platform" / "android" / "android-port-profile.json"
    libraries = _libraries(cfg)
    libraries.mkdir(parents=True, exist_ok=True)
    # The profile names its prefix beside itself; the prefix is the machine's.
    (work / "deps").unlink(missing_ok=True)
    (work / "deps").symlink_to(libraries, target_is_directory=True)
    _port(cfg, "build-profile-native-deps", "--profile", str(profile), "--ndk", str(_ndk(cfg)))
    built = app.current_binary(cfg, BUILDER)
    _port_python(cfg, "android_port.verify_native_entry(Path(sys.argv[1]), Path(sys.argv[2]), 'SDL_main')",
                 str(built), str(_ndk(cfg)))
    _port(cfg, "stage-package-runtime", "--profile", str(profile))

    contents = work / "package"
    if contents.exists():
        shutil.rmtree(contents)
    contents.mkdir()
    package.app_contents(cfg, contents)
    kit.write(cfg, contents / "kit", AppKeys(cfg).listing)
    _licenses(cfg, contents / "licenses")
    package.check_private(cfg, contents)
    assets = work / "assets"
    assets.mkdir(exist_ok=True)
    _archive(contents, assets)
    android_icon.save(cfg.repo / "app" / "icon" / "z3d.svg", work / "icon")

    project = work / "project"
    _project(cfg, project)
    name, code = _version(cfg)
    inputs = {"ndkVersion": NDK, "minSdk": MIN_API, "versionName": name, "versionCode": code,
              "jniLibs": work / "jniLibs", "assets": assets, "icon": work / "icon"}
    java = _port_python(cfg, "print(android_port.select_java_home())")
    subprocess.run([str(project / "gradlew"), "--no-daemon", "--project-dir", str(project),
                    *(f"-Pz3d.{key}={value}" for key, value in inputs.items()), ":app:assembleDebug"],
                   env=dict(os.environ, JAVA_HOME=java, ANDROID_HOME=str(cfg.android_sdk)), check=True)
    out.mkdir(parents=True, exist_ok=True)
    apk = out / APK
    shutil.copyfile(project / "app/build/outputs/apk/debug/app-debug.apk", apk)
    _inspect(cfg, apk)
    return apk
