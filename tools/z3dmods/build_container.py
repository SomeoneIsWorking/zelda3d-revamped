"""The container the package's app and core are built in (packaging/Containerfile), so the
package runs on desktops older than this machine: the image's glibc and libstdc++ are the
oldest it needs. The checkout and the shared checkouts the app builds from are mounted at their
own paths, and commands run in it as this user.
"""

from __future__ import annotations

import hashlib
import shutil
import subprocess
from pathlib import Path

from z3dmods import app, core_store, sources
from z3dmods.config import Config

IMAGE = "localhost/z3d-package-build"
CONTAINERFILE = "packaging/Containerfile"
# The image's distribution, in the name of the core's prefix.
TOOLCHAIN = "clang-ubuntu24.04"
# The container's own compiler cache, under the home folder: its clang is not the host's.
CCACHE = ".cache/zelda3d-revamped/ccache"
# The newest glibc the image links against: what a desktop must have (package.py checks it).
GLIBC_FLOOR = (2, 39)


def image(cfg: Config) -> str:
    """The build image, built from the Containerfile unless one of its content exists."""
    if shutil.which("podman") is None:
        raise RuntimeError("podman is missing: sudo dnf install podman (Fedora), sudo apt install podman (Debian/Ubuntu)")
    recipe = cfg.repo / CONTAINERFILE
    tag = f"{IMAGE}:{hashlib.sha256(recipe.read_bytes()).hexdigest()[:12]}"
    if subprocess.run(["podman", "image", "exists", tag], check=False).returncode != 0:
        subprocess.run(["podman", "build", "-t", tag, "-f", str(recipe), str(recipe.parent)], check=True)
    return tag


def _command(cfg: Config, command: list[str]) -> list[str]:
    home = Path.home()
    cores = cfg.dependencies / core_store.STORE
    cores.mkdir(parents=True, exist_ok=True)
    cache = home / CCACHE
    cache.mkdir(parents=True, exist_ok=True)
    mounts = [f"{cfg.repo}:{cfg.repo}", f"{cores}:{cores}", f"{cache}:{cache}", f"{app.azahar_source(cfg)}:{app.azahar_source(cfg)}:ro",
              *(f"{home / checkout}:{home / checkout}:ro" for checkout in sources.HOME_CHECKOUTS.values())]
    words = ["podman", "run", "--rm", "--userns=keep-id", "--security-opt", "label=disable", "-e", f"HOME={home}",
             "-e", f"CCACHE_DIR={cache}", "-e", f"CCACHE_BASEDIR={home}", "-e", "CCACHE_NOHASHDIR=1",
             "-e", "CCACHE_MAXSIZE=5G"]
    for mount in mounts:
        words += ["-v", mount]
    return [*words, image(cfg), *command]


def run(cfg: Config, command: list[str]) -> None:
    subprocess.run(_command(cfg, command), check=True)


def output(cfg: Config, command: list[str]) -> str:
    return subprocess.run(_command(cfg, command), check=True, capture_output=True, text=True).stdout


def _flags(cfg: Config) -> list[str]:
    # The package's lib/ beside the app, for its libraries' own libraries too: that takes the older DT_RPATH.
    return [*sources.package_flags(cfg, "$ORIGIN/lib"), "-DCMAKE_EXE_LINKER_FLAGS=-Wl,--disable-new-dtags"]


BUILDER = app.Builder(TOOLCHAIN, lambda cfg: cfg.repo / "build" / "package-app", run, _flags, release=True)
