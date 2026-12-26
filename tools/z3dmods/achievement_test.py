"""Prove a game's achievements (patch/<game>/achievements.toml, app/src/achievements.hpp) in the harness.

In play, each one's conditions are written false, then true, in the game's memory: it must be earned then and
not before. The game saves that file, and a second run with nothing earned loads it: every one must be kept as
had earlier and none earned. Then, after the Debug menu's Refill, one that turns true is casual. The second run
stands for one openSU started: the file it names must say the same at each step, and no notice is drawn. The
first run's picture shows the app's own notice, and RecompLauncher's stand-in must hear the same from both. Those of an ending are earned last, by the game's own scene of it.
"""

from __future__ import annotations

import json
from dataclasses import replace
from pathlib import Path

from PIL import Image

from z3dmods import games, input_test, launcher_file, steps, symbols
from z3dmods.config import Config
from z3dmods.game_set import GameSet
from z3dmods.harness import HarnessSession
from z3dmods.stand_in_launcher import SESSION, StandInLauncher

BOOT = {"oot3d": input_test.OOT3D_BOOT, "mm3d": input_test.MM3D_BOOT}
# A scene change, at which autosave writes the file.
SAVE_AT = {"oot3d": input_test.OOT3D_DEKU_TREE, "mm3d": input_test.MM3D_FIELD}
SEEN_SECONDS = 0.2
# What the last boss's end sets: the next scene's cutscene (a halfword) and the entrance taken.
ENDING = {
    "oot3d": (("gSaveContext", "SaveContext.nextCutsceneIndex"), 0xFFF2, 0x6B),
    "mm3d": (("gCommonData", "CommonData.nextCutsceneIndex"), 0xFFF7, 0x5400),
}
ENDING_SECONDS = 4
SAVED_WITHIN_SECONDS = 120
AFTER_SAVE_SECONDS = 4
# From the boot to the loaded file in play: Start, then A presses.
LOADED_WITHIN_PRESSES = 90
AFTER_LOAD_SECONDS = 5
# Twice the 3DS's own size, so that a notice can be read in the pictures.
RESOLUTION = 2


def _place(session: HarnessSession, condition: dict) -> int:
    if "hop" in condition:
        raise RuntimeError("a condition through an actor cannot be written")
    base = session.u32(condition["pointer"]) if "pointer" in condition else 0
    return base + condition["address"]


def _parts(condition: dict) -> tuple[int, int]:
    return condition.get("mask", (1 << 8 * condition["bytes"]) - 1), condition.get("shift", 0)


def _listed(values: int | list[int]) -> list[int]:
    return values if isinstance(values, list) else [values]


def _holds(session: HarnessSession, condition: dict) -> bool:
    if condition.get("pointer") and not session.u32(condition["pointer"]):
        return False
    mask, shift = _parts(condition)
    value = (int.from_bytes(session.read(_place(session, condition), condition["bytes"]), "little") & mask) >> shift
    if value in _listed(condition.get("except", [])):
        return False
    if "equals" in condition:
        return value in _listed(condition["equals"])
    return condition.get("least", 0) <= value <= condition.get("most", mask >> shift)


def _write(session: HarnessSession, condition: dict, holds: bool) -> None:
    """The smallest change to the condition's value that makes it hold, or not."""
    mask, shift = _parts(condition)
    if "equals" in condition:
        values = _listed(condition["equals"])
        value = values[0] if holds else next(v for v in (0, *range(1, 256)) if v not in values)
    elif "except" in condition:
        value = mask >> shift if holds else _listed(condition["except"])[0]
    elif condition.get("least"):
        value = condition["least"] - (0 if holds else 1)
    else:
        value = condition["most"] + (0 if holds else 1)
    address, size = _place(session, condition), condition["bytes"]
    before = int.from_bytes(session.read(address, size), "little")
    session.write(address, (before & ~mask | value << shift & mask).to_bytes(size, "little"))


def _earned(path: Path) -> dict[str, dict]:
    return {entry["id"]: entry for entry in json.loads(path.read_text())["earned"]} if path.exists() else {}


def _written(folder: Path) -> dict[str, bytes]:
    return {str(path.relative_to(folder)): path.read_bytes() for path in folder.rglob("*") if path.is_file()}


def _shows(picture: Path) -> bool:
    """Some of the game's icons are wholly transparent, a song's among them."""
    with Image.open(picture) as image:
        return image.convert("RGBA").getchannel("A").getbbox() is not None


def _told(path: Path, table: dict) -> dict[str, int]:
    """openSU's file: when each one earned was, after checking that it lists every one as the list does."""
    listed = json.loads(path.read_text())["achievements"]
    _expect("openSU's file lists every one with its picture", [
        (one["id"], one["title"], one["text"], one.get("secret", False), _shows(Path(one["picture"]))) for one in listed
    ] == [(one["id"], one["title"], one["text"], one.get("secret", False), True) for one in table["list"]])
    return {one["id"]: one["unlocked"] for one in listed if "unlocked" in one}


def _expect(what: str, right: bool) -> None:
    print(f"{'ok  ' if right else 'FAIL'} {what}", flush=True)
    if not right:
        raise RuntimeError(what)


def _turn_true(session: HarnessSession, entry: dict, path: Path) -> dict:
    """Writes `entry` false, then true; what the app then keeps for it. It must not be earned between."""
    before = _earned(path).get(entry["id"])
    for condition in entry["when"]:
        _write(session, condition, False)
    session.wait(SEEN_SECONDS)
    _expect(f"{entry['id']} false: nothing", _earned(path).get(entry["id"]) == before)
    for condition in entry["when"]:
        _write(session, condition, True)
    session.wait(SEEN_SECONDS)
    return _earned(path).get(entry["id"], {"at": 0})


def _of_ending(entry: dict) -> bool:
    return any("pointer" in condition for condition in entry["when"])


def _end(session: HarnessSession, cfg: Config, name: str, entries: list[dict], path: Path, out: Path) -> None:
    """The ending's entries, with what else they ask for written into the file first."""
    for entry in entries:
        for condition in entry["when"]:
            # Which ending it is, the scene itself says ("equals").
            if "pointer" not in condition and "equals" not in condition:
                _write(session, condition, True)
    d = symbols.load(cfg.repo, name)
    (place, field), cutscene, entrance = ENDING[name]
    session.wait(SEEN_SECONDS)
    _expect("before the ending: none of its own", not any(entry["id"] in _earned(path) for entry in entries))
    session.write(symbols.global_(d, place) + symbols.offset(d, field), cutscene.to_bytes(2, "little"))
    steps.run(session, [f"warp:{entrance:#x}", f"wait:{ENDING_SECONDS}", "shot:ending"], out, games.layout(cfg.repo, name))
    for entry in entries:
        _expect(f"{entry['id']}: earned by the ending", _earned(path).get(entry["id"], {"at": 0})["at"] > 0)


def run(cfg: Config, name: str) -> Path:
    game = GameSet.named(cfg.repo, name)
    layout = games.layout(cfg.repo, name)
    table = layout.achievements
    in_play = [entry for entry in table["list"] if not _of_ending(entry)]
    out = cfg.repo / "scratch" / "achievement-test" / name
    names = {part: f"achievement-test-{name}-{part}" for part in ("played", "loaded")}
    kept = {part: cfg.repo / "scratch" / "harness" / run_name / "achievements" / f"{name}.json"
            for part, run_name in names.items()}

    told = out / "opensu.json"
    told.unlink(missing_ok=True)

    def started(launcher: StandInLauncher, **more: str) -> Config:
        return replace(cfg, session_env={**cfg.session_env, SESSION: str(launcher.path), **more})

    ids = [entry["id"] for entry in in_play]

    def nothing_earned(part: str) -> None:
        kept[part].unlink(missing_ok=True)

    out.mkdir(parents=True, exist_ok=True)
    with (StandInLauncher(out / "played.sock") as launcher,
          HarnessSession(started(launcher), game, names["played"], out / "played.log", resolution=RESOLUTION,
                         prepare=lambda _user: nothing_earned("played")) as session):
        steps.run(session, list(BOOT[name]), out, layout)
        for entry in in_play:
            got = _turn_true(session, entry, kept["played"])
            _expect(f"{entry['id']} true: earned, not casual", got["at"] > 0 and not got["casual"])
        _expect("the launcher heard the app's name", [line["game"] for line in launcher.said("hello")] == ["zelda3d-revamped"])
        heard = launcher.events(earlier=False)
        _expect("the launcher heard each one earned", all(name in heard for name in ids))
        steps.run(session, ["shot:all-earned"], out, layout)
        save = input_test.save_folder(cfg, game, names["played"])
        before = _written(save)
        steps.run(session, ["option:autosave,1", f"warp:{SAVE_AT[name]:#x}"], out, layout)
        # A cutscene at the new place comes first where the file has not seen it.
        for _ in range(SAVED_WITHIN_SECONDS):
            session.wait(1)
            if _written(save) != before:
                break
        session.wait(AFTER_SAVE_SECONDS)
        steps.run(session, ["shot:saved"], out, layout)
        _expect("autosave wrote the file", _written(save) != before)

    def loaded_file(user: Path) -> None:
        nothing_earned("loaded")
        input_test.copy_file(save, user)

    with (StandInLauncher(out / "loaded.sock") as launcher,
          HarnessSession(started(launcher, OPENSU_ACHIEVEMENTS_FILE=str(told)), game, names["loaded"], out / "loaded.log",
                         resolution=RESOLUTION, prepare=loaded_file) as session):
        steps.run(session, ["wait:20", "start", "wait:3"], out, layout)
        _expect("the title and the file select: nothing", not _earned(kept["loaded"]) and not _told(told, table))
        for _ in range(LOADED_WITHIN_PRESSES):
            if all(_holds(session, condition) for condition in table["playing"]):
                break
            session.press("a")
            session.wait(1)
        session.wait(AFTER_LOAD_SECONDS)
        steps.run(session, ["shot:loaded"], out, layout)
        had = _earned(kept["loaded"])
        _expect("the ending's loaded: nothing", len(had) == len(in_play))
        for entry in in_play:
            _expect(f"{entry['id']} loaded: had earlier, not earned", had.get(entry["id"], {"at": -1})["at"] == 0)
        _expect("openSU's file: had earlier", _told(told, table) == {one["id"]: 0 for one in in_play})
        _expect("the launcher heard of a load, and each one as had earlier",
                len(launcher.said("save_loaded")) == 1 and sorted(launcher.events(earlier=True)) == sorted(ids)
                and not launcher.events(earlier=False) and not launcher.said("casual"))
        steps.run(session, ["debug:refill", "wait:1"], out, layout)
        got = _turn_true(session, table["list"][0], kept["loaded"])
        _expect(f"{table['list'][0]['id']} after Refill: casual", got["at"] > 0 and got["casual"]
                and bool(launcher.said("casual")) and table["list"][0]["id"] in launcher.events(earlier=False))
        _expect("openSU's file: that one with its time", _told(told, table)[table["list"][0]["id"]] == got["at"])
        steps.run(session, ["shot:no-notice"], out, layout)
        endings = [entry for entry in table["list"] if _of_ending(entry)]
        _end(session, cfg, name, endings, kept["loaded"], out)
        _expect("the launcher heard the ending's", {one["id"] for one in endings} <= set(launcher.events(earlier=False)))
        listed = {one["event"] for one in launcher_file.achievements(cfg.repo)["achievements"]}
        _expect("the launcher's list has exactly the events heard",
                {*heard, *launcher.events(earlier=False)} == {event for event in listed if event.startswith(f"{name}.")})
    return out
