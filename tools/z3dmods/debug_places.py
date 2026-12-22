"""The options menu's Debug category (patch/<game>/debug.toml): the warp's places by area, each
checked against the game's own entrance table in the code being installed, and the times the Time
row sets. The manifest's "debug" is what the app's menu lists (app/src/debug_tools.hpp)."""

from __future__ import annotations

import struct
import tomllib
from pathlib import Path

from z3dmods import symbols


def _cstring(code: bytes, address: int) -> str:
    at = address - symbols.CODE_BASE
    return code[at:code.index(b"\0", at)].decode()


def _leads_to(game: str, d: symbols.Decomp, code: bytes, entrance: int, scene: str) -> str | None:
    """None when `entrance` leads to `scene` in the game's table, else where it leads: OoT3D's
    gEntranceTable entry against the decomp's SCENE_ enumerator, MM3D's gSceneEntranceTable entry
    by its own name."""
    if game == "oot3d":
        at = symbols.global_(d, "gEntranceTable") + entrance * symbols.size(d, "EntranceInfo")
        found = struct.unpack_from("<b", code, at - symbols.CODE_BASE + symbols.offset(d, "EntranceInfo.scene"))[0]
        return None if found == d.define(scene) else f"scene 0x{found:02X}"
    index = entrance >> d.define("ENTRANCE_SCENE_SHIFT")
    if index >= d.define("ENTRANCE_SCENE_COUNT"):
        return "no scene"
    at = symbols.global_(d, "gSceneEntranceTable") + index * symbols.size(d, "SceneEntranceTableEntry")
    count = struct.unpack_from("<i", code, at - symbols.CODE_BASE)[0]
    name = struct.unpack_from("<I", code, at - symbols.CODE_BASE + symbols.offset(d, "SceneEntranceTableEntry.name"))[0]
    spawn = (entrance >> d.define("ENTRANCE_SPAWN_SHIFT")) & 0x1F
    if not name or spawn >= count:
        return "no spawn"
    found_name = _cstring(code, name)
    return None if found_name == scene else found_name


def checks(repo: Path, game: str) -> list[dict[str, object]]:
    """What the app's setup compares with the player's code before it lists each place
    (app/setup/install/debug_places.cpp): where the game's table keeps the entrance's scene, and the scene."""
    d = symbols.load(repo, game)
    out: list[dict[str, object]] = []
    for area in tomllib.loads((repo / "patch" / game / "debug.toml").read_text())["area"]:
        for place in area["places"]:
            entrance = place["entrance"]
            if game == "oot3d":
                at = symbols.global_(d, "gEntranceTable") + entrance * symbols.size(d, "EntranceInfo")
                out.append({"name": place["name"], "scene_at": at + symbols.offset(d, "EntranceInfo.scene"),
                            "scene": d.define(place["scene"])})
                continue
            index = entrance >> d.define("ENTRANCE_SCENE_SHIFT")
            if index >= d.define("ENTRANCE_SCENE_COUNT"):
                raise ValueError(f"{place['name']}'s entrance 0x{entrance:04X} names no scene")
            at = symbols.global_(d, "gSceneEntranceTable") + index * symbols.size(d, "SceneEntranceTableEntry")
            out.append({"name": place["name"], "count_at": at,
                        "name_at": at + symbols.offset(d, "SceneEntranceTableEntry.name"),
                        "spawn": (entrance >> d.define("ENTRANCE_SPAWN_SHIFT")) & 0x1F, "scene": place["scene"]})
    return out


def listed(repo: Path, game: str) -> dict[str, object]:
    """debug.toml as the app reads it."""
    table = tomllib.loads((repo / "patch" / game / "debug.toml").read_text())
    areas = [{"name": area["name"], "places": [{"name": p["name"], "entrance": p["entrance"]} for p in area["places"]]}
             for area in table["area"]]
    times = [{"label": t["label"], "clock": t["clock"], "day": t.get("day", 0)} for t in table.get("times", [])]
    return {"areas": areas, "times": times}


def manifest(repo: Path, game: str, code: bytes) -> dict[str, object] | None:
    """debug.toml as the app reads it; refuses a place whose entrance leads elsewhere in `code`."""
    path = repo / "patch" / game / "debug.toml"
    if not path.exists():
        return None
    table = tomllib.loads(path.read_text())
    d = symbols.load(repo, game)
    for area in table["area"]:
        for place in area["places"]:
            elsewhere = _leads_to(game, d, code, place["entrance"], place["scene"])
            if elsewhere is not None:
                raise SystemExit(f"{path}: {place['name']}'s entrance 0x{place['entrance']:04X} leads to "
                                 f"{elsewhere} in the game's table, not {place['scene']}")
    return listed(repo, game)
