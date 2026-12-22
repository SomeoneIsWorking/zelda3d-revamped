"""A game's mod set put into Azahar's load/ folders by the app's own setup (app/setup/)."""

from __future__ import annotations

import subprocess
from collections.abc import Callable
from pathlib import Path

from z3dmods import app, azahar_config, kit
from z3dmods.config import Config
from z3dmods.game_set import GameSet


def set_up_args(cfg: Config, name: str, user: Path, place: Callable[[Path], Path] = lambda path: path) -> list[str]:
    """The app making `name`'s set in the user folder `user`; `place` gives each path where it runs."""
    return [str(place(app.binary(cfg))), "--set-up", name, "--kit", str(place(kit.folder(cfg))), "--user", str(user),
            "--roms", str(place(cfg.rom_folder())), "--mods", str(place(cfg.mod_sources))]


def install(cfg: Config, name: str) -> Path:
    """Makes the set from this checkout's kit; returns its mods folder."""
    game = GameSet.named(cfg.repo, name)
    app.seed_user(cfg, cfg.app_data, fresh=False)
    subprocess.run(set_up_args(cfg, name, cfg.app_data), check=True)
    if game.azahar_global:
        azahar_config.set_global(cfg.azahar_config, game.azahar_global)
    return cfg.mods_dir(game.title_id)
