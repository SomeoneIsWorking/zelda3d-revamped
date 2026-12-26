"""recomplauncher.json, what RecompLauncher reads of a download: tracked at the top of the repository
and copied into every package. Its settings write a game's options file by choice number
(app/src/game_options.hpp), so each is checked against the options the package holds. The dumps it and
the README tell the player of are checked against the sets'."""

from __future__ import annotations

import json
import re
import shutil
from pathlib import Path

from z3dmods import config, games, options
from z3dmods.config import Config
from z3dmods.game_set import GameSet

NAME = "recomplauncher.json"
README = "README.md"
# A dump's line in the README: the edition and its CRC32.
README_DUMP = re.compile(r"^ *- (.+): `([0-9A-Fa-f]{8})`$", re.MULTILINE)


def _choices(option: dict) -> tuple[list[str], int]:
    """An option's labels by the number the app keeps, and the one it starts on, as the app reads
    them from the manifest."""
    if "scales" in option:
        return [f"{scale:g}x" for scale in option["scales"]], option["default"]
    if "choices" in option:
        return option["choices"], option["default"]
    if "layers" in option:
        return ["Off", *(layer["label"] for layer in option["layers"])], option["default"]
    return ["Off", "On"], int(option["default"])


def _check(described: dict, kit: Path) -> None:
    """Refuses a setting that names an option's choices or its default otherwise than the app does."""
    wrong = []
    for game in games.TITLES:
        manifest = json.loads((kit / config.PREBUILT / game / options.MANIFEST).read_text())
        known = {option["id"]: _choices(option) for option in manifest["options"]}
        for setting in described["settings"]:
            (key, default), = setting["defaults"].items()
            if setting["in"] != game or key in APP_OPTIONS:
                continue
            labels = [choice["label"] for choice in setting["choices"]]
            values = [choice["set"] for choice in setting["choices"]]
            if known.get(key) != (labels, int(default)) or values != [{key: str(i)} for i in range(len(labels))]:
                wrong.append(setting["id"])
    if wrong:
        raise RuntimeError(f"{NAME} does not match the games' options: {', '.join(wrong)}")


def _check_dumps(described: dict, readme: str, sets: list[GameSet]) -> None:
    """Refuses a launcher's file or a README that tells the player of other dumps than the sets do."""
    told = {entry["id"]: (entry["check"]["ids"], entry["dumps"]) for entry in described["inputs"] if entry["role"] == "game"}
    # An entry's name is the edition alone, "USA, Rev 1": the launcher says one name for all the files it read.
    ours = {game.name: ([game.title_id], [{"name": ", ".join(re.findall(r"\((.+?)\)", game.dump)), **dump} for dump in game.dumps])
            for game in sets}
    if told != ours:
        raise RuntimeError(f"{NAME} does not list the dumps of sets/: {told} is not {ours}")
    lines = README_DUMP.findall(readme)
    wanted = [(game.dump, dump["crc32"]) for game in sets for dump in game.dumps]
    if lines != wanted:
        raise RuntimeError(f"{README} does not list the dumps of sets/: {lines} is not {wanted}")


# Options the app adds to every game (app/src/game_options.cpp), which no manifest names.
APP_OPTIONS = ("resolution", "textures")


def place(cfg: Config, kit: Path, folder: Path) -> None:
    """Puts the file in `folder`, the top of a download whose kit is `kit`."""
    source = cfg.repo / NAME
    described = json.loads(source.read_text())
    _check(described, kit)
    _check_dumps(described, (cfg.repo / README).read_text(), [GameSet.named(cfg.repo, name) for name in games.TITLES])
    shutil.copyfile(source, folder / NAME)


# RecompLauncher's name for a kind of achievement; the bonus ones have a mark of their own.
ACHIEVEMENT_TYPES = {"story": "progression", "win": "win", "missable": "missable"}


def achievements(repo: Path) -> dict:
    """The games' achievements as RecompLauncher's website takes them (RecompAchievements docs/SPEC.md): one list for
    the one download, each unlocked by the event of its id (app/src/recomp_launcher.hpp). A number never changes."""
    listed = [(games.TITLES[game], entry) for game in games.TITLES
              for entry in games.layout(repo, game).achievements["list"]]
    numbers = [entry["number"] for _, entry in listed]
    if len(set(numbers)) != len(numbers):
        raise SystemExit("two achievements of the games have one number")
    out = []
    for title, entry in listed:
        one = {"id": entry["number"], "title": entry["title"], "description": f"{title}: {entry['text']}",
               "points": entry["points"], "event": entry["id"]}
        kind = entry.get("kind")
        if kind == "bonus":
            one["bonus"] = True
        elif kind:
            one["type"] = ACHIEVEMENT_TYPES[kind]
        out.append(one)
    return {"format": 1, "game": config.PRODUCT, "source": "events", "console": "3ds", "achievements": out}
