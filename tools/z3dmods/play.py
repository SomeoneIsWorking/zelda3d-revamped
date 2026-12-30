"""Play in the z3d app with the installed mods, in a window on the player's session: its title
picker over every set, or one game directly.

The app keeps its own saves in <app_data>/Azahar, seeded once from the player's Azahar; standalone
Azahar's saves are not touched.
"""

from __future__ import annotations

import subprocess
from pathlib import Path

from z3dmods import app, config, games, kit
from z3dmods.config import Config
from z3dmods.game_set import GameSet

# Each game's text typeface at its weight (sets/text), beside the picker's font: the options' words.
MENU_FONTS = {"oot3d": "Arimo-Medium.ttf", "mm3d": "Jost-SemiBold.ttf"}
# The desktop entry (shortcut.py) and window app id, so the window gets its icon.
DESKTOP_ID = config.PRODUCT


def picker_args(cfg: Config, user: Path, roms: Path | None, mods: Path | None) -> list[str]:
    """The title picker on the user folder `user`, over the dumps in `roms`; a game's set is made from
    them and the downloads in `mods`. Without them it knows what the user folder says."""
    args = [str(app.binary(cfg)), "--kit", str(kit.current(cfg)), "--font", str(cfg.repo / app.UI_FONT), "--assets",
            str(cfg.port_assets), "--user", str(user)]
    for option, folder in (("--roms", roms), ("--mods", mods)):
        if folder is not None:
            args += [option, str(folder)]
    return args


def launch_args(cfg: Config, name: str | None, user: Path) -> list[str]:
    """The windowed app as the player runs it on the user folder `user`: game `name`, or the picker."""
    if name is None:
        return picker_args(cfg, user, cfg.rom_folder(), cfg.mod_sources)
    return app.launch_args(cfg, GameSet.named(cfg.repo, name), user, None) + [
        "--title", games.TITLES[name], "--app-id", DESKTOP_ID, "--font", str(cfg.repo / app.UI_FONT),
        "--menu-font", MENU_FONTS[name]]


def play(cfg: Config, name: str | None) -> int:
    app.seed_user(cfg, cfg.app_data, fresh=False)
    args = launch_args(cfg, name, cfg.app_data)
    return subprocess.run(args, env=cfg.app_env(), check=False).returncode
