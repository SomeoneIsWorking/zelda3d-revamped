"""The checkouts the app is built from besides this one: where each lives, the revision
`z3dmods sources` fetches on a machine without them (the release workflow), and the commit a
build was made from, which a package names as its source (SOURCE.txt).
"""

from __future__ import annotations

import json
import shutil
import subprocess
import urllib.request
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from z3dmods import app, config, core_store
from z3dmods.config import Config

# The shared checkouts app/CMakeLists.txt builds from, under the home folder.
HOME_CHECKOUTS = {"lucent": "repo/lucent", "setup-ui": "repo/shared/setup-ui", "bug-report": "repo/shared/bug-report",
                  "self-update": "repo/shared/self-update", "game-suspend": "repo/shared/game-suspend",
                  "RmlUi": "repo/RmlUi", "RecompAchievements": "repo/RecompAchievements",
                  "target-platform": "repo/shared/target-platform", "android-port": "repo/shared/android-port",
                  "ubuntu-build-image": "repo/shared/ubuntu-build-image"}
# The AppImage runtime (github.com/AppImage/type2-runtime, MIT): the program a squashfs image of
# the package folder is appended to.
RUNTIME_RELEASE = "20251108"
RUNTIME_SHA256 = "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d"
RUNTIME_URL = f"https://github.com/AppImage/type2-runtime/releases/download/{RUNTIME_RELEASE}/runtime-x86_64"


@dataclass(frozen=True)
class Source:
    name: str
    url: str
    # What a fetch checks out. A build names the commit its checkout is at, not this.
    revision: str
    folder: Callable[[Config], Path]
    submodules: bool = False


def _home(name: str) -> Callable[[Config], Path]:
    return lambda _cfg: Path.home() / HOME_CHECKOUTS[name]


def _azahar(cfg: Config) -> Path:
    if cfg.azahar_source is None:
        raise RuntimeError('set "azahar_source" in env-assets/local.json to the SomeoneIsWorking/azahar checkout')
    return cfg.azahar_source


SOURCES = (
    Source("azahar", "https://github.com/SomeoneIsWorking/azahar", app.AZAHAR_REVISION, _azahar, submodules=True),
    Source("lucent", "https://github.com/SomeoneIsWorking/lucent", "283ea436ae384966f98ba1ec6fc1ff1e1cd4cd37",
           _home("lucent")),
    Source("setup-ui", "https://github.com/SomeoneIsWorking/setup-ui", "fe39d57a0d98fe1632e71f78580739cc65050074",
           _home("setup-ui")),
    Source("bug-report", "https://github.com/SomeoneIsWorking/bug-report", "28ccccb3d1527479f3fbae5264a10384928cb0f3",
           _home("bug-report")),
    Source("self-update", "https://github.com/SomeoneIsWorking/self-update", "31cbdcd26941e27be2719c230b7ef778421c5459",
           _home("self-update")),
    Source("game-suspend", "https://github.com/SomeoneIsWorking/game-suspend", "9213b6337c26defcb29d2f6369895cfae3185080",
           _home("game-suspend")),
    Source("RmlUi", "https://github.com/mikke89/RmlUi", "ba95ffe8bfb6370efb2cdcca927eaad4710c5413", _home("RmlUi")),
    # RecompLauncher's achievements library, under its own licence: a game may use it, a launcher may not.
    Source("RecompAchievements", "https://github.com/elripalda/RecompAchievements",
           "493eca89f4951a6055008bcdba83e00ed39aeae5", _home("RecompAchievements")),
    Source("port-assets", "https://github.com/SomeoneIsWorking/port-assets",
           "e1fb74b67516d4619bd4733091e662f23306192a", lambda cfg: cfg.port_assets),
    # The Windows toolchain and libraries (package_windows.py).
    Source("target-platform", "https://github.com/SomeoneIsWorking/target-platform",
           "1b413ad4a57025b544cac31ce3932721df767532", _home("target-platform")),
    # The Android activity, libraries and packaging (package_android.py).
    Source("android-port", "https://github.com/SomeoneIsWorking/android-port",
           "c24c84ac7ea8175aa1380791382cdb6d012482fe", _home("android-port")),
    # The image the Linux package is built in (build_container.py).
    Source("ubuntu-build-image", "https://github.com/SomeoneIsWorking/ubuntu-build-image",
           "ea54262d501ed2e288f982123933346afa7ce71e", _home("ubuntu-build-image")),
)


def package_flags(cfg: Config, run_path: str | None = None, cxx: str = "") -> list[str]:
    """CMake flags that keep this machine's folders out of what a package holds: a source file is
    named from its checkout, and what is built has `run_path` alone, or none. `cxx` is added for C++."""
    home = Path.home()
    named = {app.azahar_source(cfg): "azahar", cfg.repo: "z3d", cfg.dependencies / core_store.STORE: "azahar-core",
             **{home / checkout: name for name, checkout in HOME_CHECKOUTS.items()}, home: "builder"}
    maps = " ".join(f"-ffile-prefix-map={folder}={name}" for folder, name in named.items())
    run = (["-DCMAKE_SKIP_RPATH=ON"] if run_path is None
           else ["-DCMAKE_BUILD_WITH_INSTALL_RPATH=ON", f"-DCMAKE_INSTALL_RPATH={run_path}"])
    return [f"-DCMAKE_C_FLAGS={maps}", f"-DCMAKE_CXX_FLAGS={f'{maps} {cxx}'.rstrip()}", *run]


def folder(cfg: Config, name: str) -> Path:
    """Where the checkout `name` lives on this machine."""
    return next(source for source in SOURCES if source.name == name).folder(cfg)


def _git(folder: Path, *words: str) -> str:
    return subprocess.run(["git", "-C", str(folder), *words], check=True, capture_output=True, text=True).stdout.strip()


def built_from(folder: Path) -> str:
    """The commit the checkout `folder` is at, and whether its tracked files differ from it."""
    changed = _git(folder, "status", "--porcelain", "--untracked-files=no")
    return _git(folder, "rev-parse", "HEAD") + (" with uncommitted changes" if changed else "")


def runtime(cfg: Config) -> Path:
    return cfg.dependencies / "appimage-runtime" / RUNTIME_RELEASE / "runtime-x86_64"


def _local() -> None:
    """A checkout's local settings for a machine that has none: no dumps, the core beside it."""
    local = config.ENV_ASSETS / "local.json"
    if not local.exists():
        local.parent.mkdir(exist_ok=True)
        local.write_text(json.dumps({"roms": {}, "azahar_source": str(config.REPO.parent / "azahar")}, indent=2) + "\n")


def fetch() -> list[Path]:
    """Clones every checkout this machine lacks at its revision, and downloads the AppImage
    runtime; what exists is left as it is. Returns what it made."""
    _local()
    cfg = config.load()
    made = []
    for source in SOURCES:
        folder = source.folder(cfg)
        if folder.exists():
            continue
        folder.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["git", "clone", "--quiet", "--no-checkout", source.url, str(folder)], check=True)
        subprocess.run(["git", "-C", str(folder), "checkout", "--quiet", "--detach", source.revision], check=True)
        hook = folder / "hooks" / "pre-commit"
        if hook.exists():
            # The core's configure copies its hook in, and the build container cannot write the checkout.
            shutil.copy(hook, folder / ".git" / "hooks" / "pre-commit")
        if source.submodules:
            subprocess.run(["git", "-C", str(folder), "submodule", "update", "--quiet", "--init", "--recursive",
                            "--depth", "1"], check=True)
        made.append(folder)
    program = runtime(cfg)
    if not program.exists():
        program.parent.mkdir(parents=True, exist_ok=True)
        with urllib.request.urlopen(RUNTIME_URL) as reply:
            program.write_bytes(reply.read())
        made.append(program)
    return made
