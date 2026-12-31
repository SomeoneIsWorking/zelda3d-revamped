"""The z3d app (app/) as the tools see it: its build, the user folder the core reads, its flags.

The app builds against the SomeoneIsWorking/azahar core (local.json "azahar_source", checked out at
AZAHAR_REVISION), installed once per revision and toolchain into a prefix under the dependency
folder and found with find_package(AzaharCore). A user folder holds Azahar/ in the core's layout:
copies of the player's nand, sdmc and sysdata, and a link to the installed load/ folder (mods and
textures, which the core only reads).
"""

from __future__ import annotations

import json
import shutil
import subprocess
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path
from typing import TYPE_CHECKING

from z3dmods import config, core_store, options
from z3dmods.config import Config

if TYPE_CHECKING:
    from z3dmods.game_set import GameSet

# The picker's font, in the checkout: Open Sans Bold (SIL Open Font License 1.1, OpenSans-OFL.txt
# beside it), from github.com/googlefonts/opensans fonts/ttf. The games' fonts are beside it.
UI_FONT = Path("app") / "fonts" / "OpenSans-Bold.ttf"

# The fork's z3d-harness branch the app is built against.
AZAHAR_REVISION = "861eb3986"
TOOLCHAIN = "clang"
COMPILERS = ["-DCMAKE_C_COMPILER=clang", "-DCMAKE_CXX_COMPILER=clang++"]
AZAHAR_OPTIONS = {
    "ENABLE_QT": "OFF", "ENABLE_SDL2": "OFF", "ENABLE_LIBRETRO": "OFF", "ENABLE_TESTS": "OFF",
    "ENABLE_ROOM": "OFF", "ENABLE_WEB_SERVICE": "OFF", "ENABLE_SCRIPTING": "OFF",
    "ENABLE_GDBSTUB": "OFF", "ENABLE_OPENGL": "OFF", "ENABLE_SOFTWARE_RENDERER": "OFF",
    "ENABLE_OPENAL": "OFF", "ENABLE_LIBUSB": "OFF",
    "AZAHAR_CORE_PACKAGE": "ON", "CMAKE_POSITION_INDEPENDENT_CODE": "ON",
}
COPIED = ("nand", "sdmc", "sysdata")
LINKED = ("load",)


def azahar_source(cfg: Config) -> Path:
    if cfg.azahar_source is None:
        raise RuntimeError('set "azahar_source" in env-assets/local.json to the SomeoneIsWorking/azahar checkout')
    def git(*args: str, check: bool = True) -> subprocess.CompletedProcess[str]:
        return subprocess.run(["git", "-C", str(cfg.azahar_source), *args],
                              capture_output=True, text=True, check=check)

    def resolve() -> str | None:
        found = git("rev-parse", "--verify", "--quiet", f"{AZAHAR_REVISION}^0", check=False)
        return found.stdout.strip() if found.returncode == 0 else None

    pinned = resolve()
    if pinned is None:
        # A new pin pulled from the repo: the checkout has not fetched it yet.
        print(f"fetching {AZAHAR_REVISION} into {cfg.azahar_source}", flush=True)
        git("fetch", "--quiet", "origin")
        pinned = resolve()
        if pinned is None:
            raise RuntimeError(f"{cfg.azahar_source} has no commit {AZAHAR_REVISION}, even after a fetch from origin")
    head = git("rev-parse", "HEAD").stdout.strip()
    if head != pinned:
        if git("status", "--porcelain", "--untracked-files=no").stdout.strip():
            raise RuntimeError(f"{cfg.azahar_source} is at {head[:12]} with uncommitted changes; "
                               f"the app pins {AZAHAR_REVISION}")
        # A clean checkout moves to the pin, keeping its branch when the branch holds it.
        print(f"moving {cfg.azahar_source} from {head[:12]} to {AZAHAR_REVISION}", flush=True)
        branch = git("symbolic-ref", "--quiet", "--short", "HEAD", check=False).stdout.strip()
        upstream = git("rev-parse", "--abbrev-ref", "@{upstream}", check=False).stdout.strip()
        if branch and upstream and git("merge-base", "--is-ancestor", head, pinned, check=False).returncode == 0:
            git("merge", "--quiet", "--ff-only", pinned)
        else:
            git("checkout", "--quiet", "--detach", pinned)
        git("submodule", "update", "--init", "--recursive", "--quiet")
    return cfg.azahar_source


@dataclass(frozen=True)
class Builder:
    """Where the core and the app are built: this machine, or the package's container
    (build_container.py)."""
    # Names the core's prefix beside its revision.
    toolchain: str
    # The app's build tree.
    tree: Callable[[Config], Path]
    run: Callable[[Config, list[str]], None]
    # What it adds to the core's and the app's CMake configure.
    flags: Callable[[Config], list[str]] = lambda _cfg: []
    # What it adds to the core's alone, which is installed away from its build tree.
    core_flags: tuple[str, ...] = ()
    # The compilers it names; a cross toolchain file names its own.
    compilers: tuple[str, ...] = tuple(COMPILERS)
    # The app's file in its tree.
    binary: str = "z3d"
    # Its app is a package's, which may replace itself with a newer one (app/src/app_update.hpp).
    release: bool = False


def run_here(_cfg: Config, command: list[str]) -> None:
    subprocess.run(command, check=True)


HOST = Builder(TOOLCHAIN, lambda cfg: cfg.app_binary.parent, run_here, binary=config.APP_FILE)


def _jobs(cfg: Config) -> list[str]:
    return ["-j", str(cfg.jobs)] if cfg.jobs else []


def core_prefix(cfg: Config, builder: Builder = HOST) -> Path:
    return cfg.dependencies / core_store.STORE / f"{AZAHAR_REVISION}-{builder.toolchain}" / "prefix"


def core(cfg: Config, builder: Builder = HOST) -> Path:
    """Builds and installs the core only when its prefix for this revision does not exist; a new one
    replaces the builds nothing uses any more."""
    prefix = core_prefix(cfg, builder)
    if not any(prefix.glob("lib*/cmake/AzaharCore/AzaharCoreConfig.cmake")):
        tree = prefix.parent / "build"
        tree.mkdir(parents=True, exist_ok=True)
        flags = [f"-D{key}={value}" for key, value in AZAHAR_OPTIONS.items()]
        builder.run(cfg, ["cmake", "-S", str(azahar_source(cfg)), "-B", str(tree), "-G", "Ninja",
                          "-DCMAKE_BUILD_TYPE=Release", *builder.compilers, f"-DCMAKE_INSTALL_PREFIX={prefix}", *flags,
                          *builder.flags(cfg), *builder.core_flags])
        # -k 0: a failed build names every unit that fails, not only the first.
        builder.run(cfg, ["ninja", "-k", "0", *_jobs(cfg), "-C", str(tree), "install"])
        core_store.drop_superseded(cfg)
    return prefix


def _release_flags(cfg: Config, builder: Builder) -> list[str]:
    if not builder.release:
        return []
    test = cfg.test_release
    return ["-DZ3D_RELEASE_BUILD=ON", *([f"-DZ3D_VERSION={test.version}"] if test else []),
            *([f"-DZ3D_UPDATE_KEYS={test.key}"] if test and test.key else [])]


# What an app tree records of the configure that made it.
CONFIGURED = "z3d-configure.json"


def _build(cfg: Config, builder: Builder) -> Path:
    tree = builder.tree(cfg)
    prefix = core(cfg, builder)
    configure = ["cmake", "--fresh", "-S", str(cfg.repo / "app"), "-B", str(tree), "-G", "Ninja",
                 "-DCMAKE_BUILD_TYPE=Release", *builder.compilers, f"-DCMAKE_PREFIX_PATH={prefix}",
                 f"-DZ3D_ZSTD_SOURCE={cfg.azahar_source}/externals/zstd", *_release_flags(cfg, builder), *builder.flags(cfg)]
    stamp = tree / CONFIGURED
    # A tree configured otherwise (another core revision, other flags) is configured from scratch:
    # its cache keeps what the old configure found.
    if not (tree / "build.ninja").exists() or not stamp.exists() or json.loads(stamp.read_text()) != configure:
        tree.mkdir(parents=True, exist_ok=True)
        builder.run(cfg, configure)
        stamp.write_text(json.dumps(configure) + "\n")
    builder.run(cfg, ["ninja", *_jobs(cfg), "-C", str(tree)])
    return tree / builder.binary


def binary(cfg: Config) -> Path:
    """Builds the app only when no build exists; an existing build is used as it is."""
    if not cfg.app_binary.exists():
        _build(cfg, HOST)
    return cfg.app_binary


def current_binary(cfg: Config, builder: Builder) -> Path:
    """The app built by `builder` from the checkout as it is now, which a package is made of."""
    return _build(cfg, builder)


def seed_user(cfg: Config, user: Path, fresh: bool) -> None:
    """`fresh` replaces the folder with new copies; otherwise only what is missing is added."""
    target = user / "Azahar"
    if fresh and target.exists():
        shutil.rmtree(target)
    target.mkdir(parents=True, exist_ok=True)
    for name in COPIED:
        source = cfg.azahar_data / name
        if source.exists() and not (target / name).exists():
            shutil.copytree(source, target / name, symlinks=True)
    for name in LINKED:
        source = cfg.azahar_data / name
        source.mkdir(parents=True, exist_ok=True)
        if not (target / name).exists():
            (target / name).symlink_to(source, target_is_directory=True)


def launch_args(cfg: Config, game: GameSet, user: Path, resolution: int | None,
                textures: bool | None = None, place: Callable[[Path], Path] = lambda path: path) -> list[str]:
    """`resolution` is the render scale (1 is the 3DS's own 400x240 top screen), None for the
    window's size and the player's choice; `textures` False leaves the set's custom textures out. `place`
    gives each file's path where the app runs (harness_host.py)."""
    args = [str(place(binary(cfg))), "--rom", str(place(cfg.rom(game.title_id))), "--user", str(place(user)),
            "--assets", str(place(cfg.port_assets))]
    if resolution is not None:
        args += ["--resolution", str(resolution)]
    if textures is not False:
        args.append("--textures")
    return args + ["--options", str(options_manifest(game))]


def options_manifest(game: GameSet) -> Path:
    """The installed patch's options manifest, relative to a user folder."""
    return Path("Azahar/load/mods") / game.title_id / options.MANIFEST
