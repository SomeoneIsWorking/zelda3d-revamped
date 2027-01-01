"""A game's switches (patch/<game>/options.toml), each under a `category` the app's options menu
lists them by, and in its submenu `group` when it names one. Those with a `field` are the patch's: one byte each, in file order, in a block at
the start of the patch's payload; one with `choices` holds the index of one of them, its `default`
one of their labels, and is otherwise on or off. Those with a `pad` are the
app's, applied to the pad it feeds the game (app/src/pad_input.hpp); one with `choices` picks one of
them by its label, one with `scales` is a choice of those instead of on or off, its `default` one of them. One with `app` is an app switch
read by the owner it names (`frame_interpolation`: app/src/frame_interpolation.hpp; `ocarina_microphone`: app/src/ocarina_listener.hpp). Those with `layers` are a
choice of Off or one of their folders of replacement game files beside the installed `romfs/`,
which the app layers in; `default` names the one it starts on. One with `hidden` keeps its default for
every player: the app does not list it and neither keeps nor reads a choice of it, and only a run's own
`--option` sets another. Generates the patch's `options.hpp` and the manifest the app's options
menu reads and writes guest memory from (docs/app.md, "Options").
"""

from __future__ import annotations

import json
import tomllib
from dataclasses import dataclass
from pathlib import Path

from z3dmods import games, set_inputs, slot_link

# The manifest's name inside a game's installed mod folder.
MANIFEST = "z3d-options.json"


@dataclass(frozen=True)
class Layer:
    label: str
    # The folder beside the installed romfs/.
    folder: str
    # Stepped stairs: how high each step rises (N64 units).
    rise: float
    # Stepped stairs: "painted" folds the game's painted steps, "stone" builds our stone steps.
    style: str = "painted"


@dataclass(frozen=True)
class Option:
    id: str
    label: str
    # On or off; for an option with scales, the scale it starts on; for one with layers, its label.
    default: bool | float | str
    # The member of the patch's Options struct, or None for an app switch.
    field: str | None
    # What the app does to the pad for it: mouse_scale, gyro_aim, gyro_scale, gyro_invert,
    # first_person_invert.
    pad: str | None
    # The folders in the installed mod it picks from, or empty.
    layers: tuple[Layer, ...]
    # What the option picks from (mouse_scale: times the mouse's degrees a count; gyro_scale: view degrees
    # per degree the pad turned), or None for a switch.
    scales: tuple[float, ...] | None = None
    # The app owner that reads the switch (frame_interpolation), or None.
    app: str | None = None
    # The menu's group it is listed in.
    category: str = ""
    # The submenu of the category it is listed in, or empty for the category itself.
    group: str = ""
    # A patch byte's or a pad option's labels by value, or None for on or off.
    choices: tuple[str, ...] | None = None
    # Its default for every player, unlisted.
    hidden: bool = False


def load(repo: Path, game: str) -> list[Option]:
    path = repo / "patch" / game / "options.toml"
    entries = tomllib.loads(path.read_text())["option"]
    options = [Option(e["id"], e["label"], e["default"], e.get("field"), e.get("pad"),
                      tuple(Layer(**layer) for layer in e.get("layers", ())),
                      tuple(e["scales"]) if "scales" in e else None, e.get("app"), e["category"],
                      e.get("group", ""), tuple(e["choices"]) if "choices" in e else None,
                      e.get("hidden", False))
               for e in entries]
    for option in options:
        if sum((option.field is not None, option.pad is not None, bool(option.layers),
                option.app is not None)) != 1:
            raise ValueError(f"{path}: {option.id} wants one of field, pad, layers and app")
        if option.layers and option.default not in [layer.label for layer in option.layers]:
            raise ValueError(f"{path}: {option.id}'s default is one of its layers' labels")
        if option.choices is not None and ((option.field is None and option.pad is None)
                                           or option.default not in option.choices):
            raise ValueError(f"{path}: {option.id}'s choices are a patch byte's or the pad's, its default one of them")
        if option.scales is not None and (option.pad is None or option.default not in option.scales):
            raise ValueError(f"{path}: {option.id}'s scales are the pad's, its default one of them")
    return options


def layers(repo: Path, game: str, option_id: str) -> tuple[Layer, ...]:
    """The folders the layer option `option_id` picks from."""
    for option in load(repo, game):
        if option.id == option_id and option.layers:
            return option.layers
    raise ValueError(f"patch/{game}/options.toml has no layer option {option_id}")


def _value(option: Option) -> int:
    """A patch byte's default value."""
    return option.choices.index(option.default) if option.choices else int(option.default)


def generate(repo: Path, game: str, out: Path) -> Path:
    """The patch's view: `options()` returns the block; link.ld keeps `.options` first in the payload."""
    lines = [f"// Generated by tools/z3dmods/options.py from patch/{game}/options.toml; do not edit.",
             "#pragma once", "", "#include <stdint.h>", "", f"namespace z3dmods::{game} {{", "",
             "struct Options {"]
    lines += [f"  uint8_t {option.field} = {_value(option)};" for option in load(repo, game)
              if option.field is not None]
    lines += ["};", "",
              '[[gnu::section(".options"), gnu::used]] inline constinit volatile Options optionsBlock;', "",
              "inline const volatile Options &options() {", "  return optionsBlock;", "}", "",
              f"}} // namespace z3dmods::{game}", ""]
    out.mkdir(parents=True, exist_ok=True)
    header = out / "options.hpp"
    header.write_text("\n".join(lines))
    return header


def _linked(value: object, fields: dict[str, int]) -> object:
    """hud.toml's `{ link = "field" }`, what the patch writes in the slots' block, as its address."""
    if isinstance(value, list):
        return [_linked(entry, fields) for entry in value]
    if not isinstance(value, dict):
        return value
    out = {key: _linked(entry, fields) for key, entry in value.items() if key != "link"}
    return out | {"address": fields[value["link"]]} if "link" in value else out


def manifest(repo: Path, game: str, address: int, layers: set[str], link: int | None, inputs: str,
             debug: dict[str, object] | None = None) -> str:
    """`address` is the block's guest address: the payload's start. `layers` are the layer folders
    this install wrote; a layer option without all of its folders is left out. "screens" tells the app
    (app/src/game_screens.hpp) which touch screen is up; "inputs" is `inputs`, what
    the set was made from (set_inputs.py). `link` is where the patch keeps the item slots' block
    (slot_link.py). "debug" is the Debug category's places and times (debug_places.py)."""
    # A layer option's choices are Off and its layers, in order.
    items = [{"id": o.id, "label": o.label, "category": o.category, "default": o.default}
             | ({"group": o.group} if o.group else {})
             | ({"hidden": True} if o.hidden else {})
             | ({"pad": o.pad} if o.pad else {})
             | ({"choices": list(o.choices), "default": _value(o)} if o.choices else {})
             | ({"app": o.app} if o.app else {})
             | ({"layers": [{"label": layer.label, "folder": layer.folder} for layer in o.layers],
                 "default": 1 + [layer.label for layer in o.layers].index(o.default)} if o.layers else {})
             | ({"scales": list(o.scales), "default": o.scales.index(o.default)} if o.scales else {})
             for o in load(repo, game) if all(layer.folder in layers for layer in o.layers)]
    document: dict[str, object] = {"address": address, "options": items,
                                   set_inputs.KEY: inputs}
    layout = games.layout(repo, game)
    if layout.active_screen is not None:
        document["screens"] = {"active": layout.active_screen, "table": layout.screens,
                               "modes": layout.screen_modes,
                               "placements": layout.screen_placements, "outside": layout.screen_outside,
                               "hud": layout.hud_visibility, "hud_hidden": layout.hud_hidden}
    if layout.hud is not None:
        document["hud"] = _linked(layout.hud, slot_link.manifest(link) if link is not None else {})
    if layout.achievements is not None:
        document["achievements"] = layout.achievements
    if layout.aim is not None:
        document["aim"] = layout.aim
    if layout.interpolation is not None:
        document["interpolation"] = layout.interpolation
    if link is not None:
        document["link"] = {name: field for name, field in slot_link.manifest(link).items()
                            if name not in (slot_link.MM3D_FIELDS if game == "oot3d" else slot_link.OOT3D_FIELDS)}
    if debug is not None:
        document["debug"] = debug
    return json.dumps(document, indent=2) + "\n"
