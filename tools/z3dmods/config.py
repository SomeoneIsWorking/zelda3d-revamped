"""The one reader of the environment and of the local settings: the checkout's gitignored
env-assets/local.json."""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]


def _main_checkout(repo: Path) -> Path:
    """The main checkout: the repo itself, or for a worktree the one its .git file names."""
    marker = repo / ".git"
    if not marker.is_file():
        return repo
    gitdir = Path(marker.read_text().removeprefix("gitdir:").strip())
    # <main>/.git/worktrees/<name>
    return (repo / gitdir).resolve().parents[2]


# A worktree without its own env-assets uses the main checkout's.
ENV_ASSETS = next((p for p in (REPO / "env-assets", _main_checkout(REPO) / "env-assets") if p.exists()),
                  REPO / "env-assets")


@dataclass(frozen=True)
class Config:
    repo: Path
    # The player's own third-party mod downloads, which the setup searches by the sets' hashes.
    mod_sources: Path
    azahar_data: Path
    azahar_config: Path
    # Standalone Azahar, which the tools run; None on a machine without openSU's.
    azahar_appimage: Path | None
    roms: dict[str, Path]
    # The SomeoneIsWorking/azahar checkout the app builds inside (local.json "azahar_source").
    azahar_source: Path | None
    # Third-party builds shared across repos, one prefix per revision and toolchain (dev/ in the home folder).
    dependencies: Path
    # The Android SDK: its NDK, build tools and platform (package_android.py).
    android_sdk: Path
    # The z3d app (app/) and the data it plays from (saves, system files, a link to load/).
    app_binary: Path
    app_data: Path
    # The desktop session's display variables, so a tool started outside it reaches it too.
    session_env: dict[str, str]
    # The shared port-assets checkout ($PORT_ASSETS_DIR, else shared/port-assets beside this repo's parent).
    port_assets: Path
    # This program as the desktop entry starts it.
    tool_command: tuple[str, ...]
    # Builds' parallel jobs; 0 leaves it to ninja.
    jobs: int = 0
    # A package to try an update with, and never one of a release.
    test_release: TestRelease | None = None

    def rom(self, title_id: str) -> Path:
        if title_id not in self.roms:
            raise KeyError(f"no dump of {title_id} is known")
        return self.roms[title_id]

    def rom_folder(self) -> Path:
        """The one folder of the dumps, which the setup and the picker look in."""
        folders = {rom.parent for rom in self.roms.values()}
        if len(folders) != 1:
            raise RuntimeError(f"the dumps in local.json are not in one folder: {sorted(map(str, folders))}")
        return folders.pop()

    def app_env(self) -> dict[str, str]:
        """The environment the app runs in: the player's session."""
        return dict(os.environ, **self.session_env)

    def mods_dir(self, title_id: str) -> Path:
        return self.azahar_data / "load" / "mods" / title_id

    def textures_dir(self, title_id: str) -> Path:
        return self.azahar_data / "load" / "textures" / title_id

    def key_font(self) -> Path:
        """port-assets' key-label typeface, which new HUD lettering uses."""
        font = self.port_assets / "fonts" / "NotoSans-Bold-keys.ttf"
        if not font.exists():
            raise RuntimeError(f"no port-assets checkout at {self.port_assets}: clone "
                               "github.com/SomeoneIsWorking/port-assets there or set PORT_ASSETS_DIR")
        return font

    def glyph_sets(self) -> tuple[Path, ...]:
        """port-assets' drawings (SVG) the menus' images are made of: the pads' glyphs, the
        key caps, the HUD's frames, and what a finger presses."""
        glyphs = tuple(self.port_assets / "sets" / name for name in ("gamepad-xbox360", "gamepad-playstation", "keyboard", "hud", "touch-controls", "touch-painted"))
        if not all(folder.is_dir() for folder in glyphs):
            raise RuntimeError(f"no port-assets checkout at {self.port_assets}: clone "
                               "github.com/SomeoneIsWorking/port-assets there or set PORT_ASSETS_DIR")
        return glyphs


@dataclass(frozen=True)
class TestRelease:
    """A package that says it is `version` and takes the updates signed with `key`, or the real ones without it, to
    try an update with."""
    version: str
    key: str | None = None


# Moves the app's data (saves included) for a test run of the installed shortcut or of a package
# (input_test.py).
APP_DATA_ENV = "Z3D_APP_DATA"
# Opens the app's loopback channel for the input tests' gamepad (app/src/test_pad.hpp).
TEST_PAD_ENV = "Z3D_TEST_PAD"
# The app plays no sound: set for every run a tool makes.
SILENT_ENV = "Z3D_SILENT"
# No frame limit or vsync: set for a tool's run that measures no pacing.
UNPACED_ENV = "Z3D_UNPACED"
# Where the app looks for its new versions instead of GitHub: a server on this machine.
UPDATE_API_ENV = "Z3D_UPDATE_API"
# Runs an app built elsewhere, such as against a core checkout with uncommitted changes.
APP_BINARY_ENV = "Z3D_APP_BINARY"
SESSION_KEYS = ("WAYLAND_DISPLAY", "DISPLAY", "XAUTHORITY", "XDG_SESSION_TYPE")


def _session_env() -> dict[str, str]:
    if os.environ.get("WAYLAND_DISPLAY") or os.environ.get("DISPLAY"):
        return {key: os.environ[key] for key in SESSION_KEYS if key in os.environ}
    if shutil.which("systemctl") is None:
        # macOS: windows go to the logged-in session, no display variable names it.
        return {}
    # A machine without a user session (a build runner) has no display to name.
    shown = subprocess.run(["systemctl", "--user", "show-environment"], capture_output=True,
                           text=True, check=False).stdout
    found = dict(line.split("=", 1) for line in shown.splitlines() if "=" in line)
    return {key: found[key] for key in SESSION_KEYS if key in found}


# The kit's folder of what a checkout builds from source: each game's patch and names, the glyphs.
PREBUILT = "prebuilt"
# The product's name in every file and folder the player sees: the downloads, the package's
# folder and launcher, the desktop entry and its icon, the macOS bundle.
PRODUCT = "zelda3d-revamped"
# The app's file name in its build tree.
APP_FILE = "z3d.exe" if sys.platform == "win32" else "z3d"
# The player's folders, in the app's user folder: {"roms": <folder>, "mods": <folder>}
# (app/setup/install/player_files.hpp).
FOLDERS = "folders.json"


def _checkout_data(data_home: Path) -> Path:
    """A checkout's app data, apart from a package's; the folder it had under the repository's
    old name (z3d-mods) is moved there the first time."""
    folder = data_home / PRODUCT
    old = data_home / "z3d-mods"
    if old.is_dir() and not folder.exists():
        old.rename(folder)
    return folder


def load() -> Config:
    home = Path.home()
    data_home = Path(os.environ.get("XDG_DATA_HOME") or home / ".local/share")
    config_home = Path(os.environ.get("XDG_CONFIG_HOME") or home / ".config")
    uv = shutil.which("uv")
    if uv is None:
        raise RuntimeError("uv is not on PATH")
    env_assets = ENV_ASSETS
    local = json.loads((env_assets / "local.json").read_text())
    installed = data_home / "opensu/emulators/azahar/installed.json"
    return Config(
        repo=REPO,
        mod_sources=env_assets / "downloads",
        azahar_data=data_home / "azahar-emu",
        azahar_config=config_home / "azahar-emu",
        azahar_appimage=installed.parent / json.loads(installed.read_text())["file"] if installed.exists() else None,
        roms={tid: Path(path) for tid, path in local["roms"].items()},
        azahar_source=Path(local["azahar_source"]) if "azahar_source" in local else None,
        dependencies=home / "dev",
        android_sdk=Path(os.environ.get("ANDROID_HOME") or data_home / "android"),
        app_binary=Path(os.environ.get(APP_BINARY_ENV) or REPO / "build" / "app" / APP_FILE),
        app_data=Path(os.environ.get(APP_DATA_ENV) or _checkout_data(data_home)),
        session_env=_session_env(),
        port_assets=Path(os.environ.get("PORT_ASSETS_DIR") or home / "repo" / "shared" / "port-assets"),
        tool_command=(uv, "--directory", str(REPO), "run", "--frozen", "z3dmods"),
    )
