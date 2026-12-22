"""Play in the z3d app with the installed mods, in a window on the player's session: its title
picker over every set, or one game directly.

The app keeps its own saves in <app_data>/Azahar, seeded once from the player's Azahar; standalone
Azahar's saves are not touched.
"""

from __future__ import annotations

import json
import subprocess
from pathlib import Path

from z3dmods import app, config, ctr, set_inputs
from z3dmods.app_keys import AppKeys
from z3dmods.config import Config
from z3dmods.install import GameSet

TITLES = {"oot3d": "Ocarina of Time 3D", "mm3d": "Majora's Mask 3D"}
# Each game's text typeface at its weight (sets/text), beside the picker's font: the options' words.
MENU_FONTS = {"oot3d": "Arimo-Medium.ttf", "mm3d": "Jost-SemiBold.ttf"}
# The desktop entry (shortcut.py) and window app id, so the window gets its icon.
DESKTOP_ID = config.PRODUCT


DUMP_SUFFIXES = (".3ds", ".cci")


def dumps(cfg: Config, folder: Path) -> dict[str, Path]:
    """The dumps in `folder` of the games a set is made for, by title ID."""
    titles = {GameSet.named(cfg.repo, name).title_id for name in TITLES}
    found: dict[str, Path] = {}
    for path in sorted(folder.iterdir()):
        if path.suffix.lower() not in DUMP_SUFFIXES:
            continue
        try:
            title_id = f"{ctr.open_cci(path).program_id:016X}"
        except (ValueError, OSError):
            continue
        if title_id in titles:
            found.setdefault(title_id, path)
    return found


def write_library(cfg: Config, folder: Path, rom_folder: Path | None = None) -> Path:
    """The picker's games (app/src/game_library.hpp) as `folder`/library.json; `rom_folder` puts the
    ROMs, under their own names, in another machine's ROM folder."""
    entries = []
    keys = AppKeys(cfg).listing if cfg.packaged else ""
    for name in TITLES:
        game = GameSet.named(cfg.repo, name)
        if game.title_id not in cfg.roms:
            continue
        rom = cfg.rom(game.title_id)
        if rom_folder is not None:
            rom = rom_folder / rom.name
        entry = {"rom": str(rom), "textures": app.uses_textures(game),
                 "options": str(app.options_manifest(game)), "font": MENU_FONTS[name]}
        if cfg.packaged:
            # The picker sets a game up again when its set was made from something else.
            entry[set_inputs.KEY] = set_inputs.digest(cfg.repo, name, keys)
        entries.append(entry)
    path = folder / "library.json"
    path.write_text(json.dumps(entries, indent=2) + "\n")
    return path


def picker_args(binary: Path, library: Path, font: Path, assets: Path, user: Path,
                tools: tuple[str, ...] = ()) -> list[str]:
    """`assets` is a port-assets copy, which the play HUD draws from; `tools` is this program as
    the picker runs it, to set up a game whose set is missing from `user` (`setup`) and to take
    the player's folders (`folders`)."""
    args = [str(binary), "--library", str(library), "--font", str(font), "--assets", str(assets), "--user", str(user),
            "--app-id", DESKTOP_ID]
    return args + ["--tools", *tools] if tools else args


def launch_args(cfg: Config, name: str | None, user: Path) -> list[str]:
    """The windowed app as the player runs it on the user folder `user`: game `name`, or the picker."""
    if name is None:
        return picker_args(app.binary(cfg), write_library(cfg, user), cfg.ui_font(), cfg.port_assets, user,
                           cfg.tool_command)
    return app.launch_args(cfg, GameSet.named(cfg.repo, name), user, None) + [
        "--title", TITLES[name], "--app-id", DESKTOP_ID, "--font", str(cfg.ui_font()),
        "--menu-font", MENU_FONTS[name]]


def play(cfg: Config, name: str | None) -> int:
    app.seed_user(cfg, cfg.app_data, fresh=False)
    args = launch_args(cfg, name, cfg.app_data)
    return subprocess.run(args, env=cfg.app_env(), check=False).returncode
