"""The container the package's app and core are built in (packaging/Containerfile, on the shared
ubuntu-build-image), so the package runs on desktops older than this machine: the image's glibc is
the oldest it needs, and libc++ comes along in the package. The checkout and the shared checkouts the
app builds from are mounted at their own paths, and commands run in it as this user.
"""

from __future__ import annotations

import hashlib
import importlib.util
import shutil
import subprocess
from pathlib import Path
from types import ModuleType

from z3dmods import app, core_store, sources
from z3dmods.config import Config

IMAGE = "localhost/z3d-package-build"
CONTAINERFILE = "packaging/Containerfile"
# The image's distribution, in the name of the core's prefix.
TOOLCHAIN = "clang-ubuntu22.04"
# The newest glibc the image links against: what a desktop must have (package.py checks it).
GLIBC_FLOOR = (2, 35)


def _shared(cfg: Config) -> ModuleType:
    """ubuntu-build-image's own module: the shared image and how it is run."""
    file = sources.folder(cfg, "ubuntu-build-image") / "ubuntu_build_image.py"
    spec = importlib.util.spec_from_file_location(file.stem, file)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"{file} is no Python module")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def image(cfg: Config) -> str:
    """The build image, built from the Containerfile on the shared one unless one of both exists."""
    if shutil.which("podman") is None:
        raise RuntimeError("podman is missing: sudo dnf install podman (Fedora), sudo apt install podman (Debian/Ubuntu)")
    recipe = cfg.repo / CONTAINERFILE
    shared = _shared(cfg)
    tag = f"{IMAGE}:{hashlib.sha256(shared.tag().encode() + recipe.read_bytes()).hexdigest()[:12]}"
    if subprocess.run(["podman", "image", "exists", tag], check=False).returncode != 0:
        subprocess.run(["podman", "build", "-t", tag, "--build-arg", f"BASE={shared.ensure('podman')}",
                        "-f", str(recipe), str(recipe.parent)], check=True)
    return tag


def _command(cfg: Config, command: list[str]) -> list[str]:
    home = Path.home()
    cores = cfg.dependencies / core_store.STORE
    cores.mkdir(parents=True, exist_ok=True)
    mounts = [f"{cfg.repo}:{cfg.repo}", f"{cores}:{cores}", f"{app.azahar_source(cfg)}:{app.azahar_source(cfg)}:ro",
              *(f"{home / checkout}:{home / checkout}:ro" for checkout in sources.HOME_CHECKOUTS.values())]
    words = ["podman", "run", "--rm", *_shared(cfg).run_options("podman"), "-e", f"HOME={home}"]
    for mount in mounts:
        words += ["-v", mount]
    return [*words, image(cfg), *command]


def run(cfg: Config, command: list[str]) -> None:
    subprocess.run(_command(cfg, command), check=True)


def output(cfg: Config, command: list[str]) -> str:
    return subprocess.run(_command(cfg, command), check=True, capture_output=True, text=True).stdout


def _flags(cfg: Config) -> list[str]:
    # The package's lib/ beside the app, for its libraries' own libraries too: that takes the older DT_RPATH.
    return [*sources.package_flags(cfg, "$ORIGIN/lib", cxx="-stdlib=libc++"), "-DCMAKE_EXE_LINKER_FLAGS=-Wl,--disable-new-dtags"]


BUILDER = app.Builder(TOOLCHAIN, lambda cfg: cfg.repo / "build" / "package-app", run, _flags, release=True)
