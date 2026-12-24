"""The z3d package for Windows (x86-64), cross-built here with llvm-mingw from the shared
target-platform checkout, and the zip of it a release carries.

    zelda3d-revamped.exe  the app, with the core, SDL3, SDL3_ttf, SDL3_image, FreeType, OpenSSL, xz, zlib
                          and the C++ runtime linked in, so it imports only DLLs Windows ships

Vulkan is the system's vulkan-1.dll, which every Vulkan driver installs. The app runs here under
Wine once, for its keys (package.py finish).
"""

from __future__ import annotations

import shutil
import subprocess
from pathlib import Path

from z3dmods import app, config, launcher_file, package, sources
from z3dmods.config import Config

ZIP = f"{config.PRODUCT}-windows-x86_64.zip"
# The target-platform libraries the app links (shared/target-platform's libraries.json).
LIBRARIES = ("zlib", "openssl", "xz", "SDL3", "SDL3_image", "freetype", "SDL3_ttf")
# What a cross find_package searches: the core's prefix joins the libraries'.
JOINED = ("CMAKE_PREFIX_PATH", "CMAKE_FIND_ROOT_PATH")


def _platform(cfg: Config, *words: str) -> str:
    """target-platform's output for `words`, with its dependency root under ours."""
    checkout = sources.folder(cfg, "target-platform")
    return subprocess.run(["uv", "run", "--directory", str(checkout), "--frozen", "python", "-m", "target_platform",
                           *words, "--root", str(cfg.dependencies / "target-platform")],
                          check=True, capture_output=True, text=True).stdout


def _flags(cfg: Config) -> list[str]:
    """The toolchain and the libraries' prefix, with the core's prefix in both search lists."""
    library_words = [word for name in LIBRARIES for word in ("--library", name)]
    definitions = _platform(cfg, "provision", "windows", *library_words).split()
    core = app.core_prefix(cfg, BUILDER)
    joined = []
    for definition in definitions:
        key, _, value = definition.removeprefix("-D").partition("=")
        joined.append(f"-D{key}={core};{value}" if key in JOINED else definition)
    return [*joined, *sources.package_flags(cfg)]


def _run_here(_cfg: Config, command: list[str]) -> None:
    subprocess.run(command, check=True)


BUILDER = app.Builder("llvm-mingw", lambda cfg: cfg.repo / "build" / "windows-app", _run_here, _flags,
                      compilers=(), binary="z3d.exe", release=True)


def _licenses(cfg: Config, licenses: Path) -> None:
    """The licences the libraries linked into the app installed into their prefix."""
    prefix = Path(next(d for d in _flags(cfg) if d.startswith("-DCMAKE_FIND_ROOT_PATH=")).split(";")[-1])
    for folder in sorted((prefix / "share" / "licenses").iterdir()):
        shutil.copytree(folder, licenses / folder.name)


def folder(cfg: Config) -> Path:
    return package.made_in(cfg) / "windows" / config.PRODUCT


def build(cfg: Config, out: Path) -> Path:
    """Builds the package folder `out` from this checkout, replacing an earlier one, and the zip beside it."""
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    program = out / f"{config.PRODUCT}.exe"
    shutil.copy2(app.current_binary(cfg, BUILDER), program)
    print(_platform(cfg, "audit-windows", str(program)), end="")
    package.check_updates(cfg, program)
    package.app_contents(cfg, out)
    _licenses(cfg, out / "licenses")
    package.finish(cfg, out, ["wine", str(program)])
    launcher_file.place(cfg, out / "kit", out)
    archive = out.with_name(ZIP)
    archive.unlink(missing_ok=True)
    shutil.make_archive(str(archive.with_suffix("")), "zip", out.parent, out.name)
    return archive
