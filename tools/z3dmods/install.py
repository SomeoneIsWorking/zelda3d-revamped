"""Install a game's mod set into Azahar's load/ folders, recording every file it writes.

A set is built whole in a folder beside its target and moved in only when nothing failed, so a
failed install leaves the installed set as it was."""

from __future__ import annotations

import hashlib
import json
import shutil
import struct
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path

from z3dmods import (
    azahar_config,
    bgcheck,
    bps,
    ctr,
    games,
    grass,
    ground_blend,
    ground_smooth,
    ground_uv,
    hud,
    hud_icons,
    ips,
    lzs,
    options,
    pack_fixes,
    patch_build,
    set_inputs,
    source_check,
    stairs,
    stairs_stone,
    symbols,
    text,
    zsi,
)
from z3dmods.app_keys import AppKeys
from z3dmods.config import Config
from z3dmods.texture_pack import TexturePack

RECORD = "z3dmods-install.json"
PAGE = 0x1000
EXHEADER_BSS_SIZE = 0x3C
HUD_FOLDER = "z3dmods-hud"
STAIRS_FOLDER = "z3dmods-stairs"
TEXT_FOLDER = "z3dmods-text"
PACK_FIXES_FOLDER = "z3dmods-pack-fixes"
# The pack's variant the core shows while the player last used the keyboard (app/src/hud.cpp).
KEYBOARD_VARIANT = Path("variants") / "keyboard"
STAGING = ".z3dmods-new"
# The layer option in the patch's options.toml that picks the stepped stairs' style and size.
STAIRS_OPTION = "stair_steps"


@dataclass(frozen=True)
class GameSet:
    title_id: str
    # The dump the set is made for, in the player's words.
    dump: str
    code_sha256: str
    base: dict
    textures: dict | None
    azahar_global: dict
    patch: str | None
    # Where the patch's payload starts: the page after the base mod's .bss.
    payload: int | None
    # The screen layout the set is made for: "single_screen" when the mod draws everything on top.
    screen_layout: str
    # Fold the ramps drawn with a texture whose name matches this into steps, in the folder of
    # the patch's "stair_steps" layer option.
    stairs: str | None
    # Stand the upright grass cards drawn with a texture whose name matches this up as blades.
    grass: str | None
    # The menu-texture edit table (sets/hud/): the base mod's edits redone on the texture pack's
    # copies, and the pad glyphs drawn over the game's button prompts.
    hud: str | None
    # The text table (sets/text/): the text font drawn from an outline font and the prompts'
    # words for our inputs.
    text: str | None


    @classmethod
    def named(cls, repo: Path, name: str) -> GameSet:
        """A game's set, sets/<name>.json."""
        raw = json.loads((repo / "sets" / f"{name}.json").read_text())
        return cls(raw["title_id"], raw["dump"], raw["code_sha256"], raw["base"], raw.get("textures"),
                   raw.get("azahar_global", {}), raw.get("patch"),
                   int(raw["payload"], 16) if "payload" in raw else None, raw.get("screen_layout", "default"),
                   raw.get("stairs"), raw.get("grass"), raw.get("hud"), raw.get("text"))


def _sources(cfg: Config, game: GameSet) -> tuple[Path, Path | None]:
    """The base mod's folder and the texture pack's among the player's downloads: the copies
    the set names by hash (source_check.py)."""
    used = {game.base[key] for key in ("code_patch", "exheader", "romfs") if key in game.base}
    if used != set(game.base["sha256"]):
        raise RuntimeError(f"{game.title_id}: the set's base hashes do not cover exactly {sorted(used)}")
    source_check.unpack(cfg.mod_sources)
    base = source_check.find_files(cfg.mod_sources, game.base["name"], game.base["from"],
                                   game.base["code_patch"], game.base["sha256"])
    textures = game.textures and source_check.find_folder(
        cfg.mod_sources, game.textures["name"], game.textures["from"], game.textures["folder"],
        game.textures["sha256"])
    return base, textures


def _sha(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _recorded(folder: Path) -> list[Path]:
    """The files the last install put in `folder`; refuses a folder or a file that is not ours to replace."""
    record = folder / RECORD
    if not record.exists():
        if folder.exists() and any(folder.iterdir()):
            raise RuntimeError(f"{folder} has files z3dmods did not install; move them first")
        return []
    files = []
    for rel, digest in json.loads(record.read_text())["files"].items():
        path = folder / rel
        if path.exists() and _sha(path) != digest:
            raise RuntimeError(f"{path} changed since install; not removing it")
        files.append(path)
    return files + [record]


def _staging(folder: Path) -> Path:
    """An empty folder beside `folder`, on its filesystem, to build its next contents in."""
    staging = folder.with_name(folder.name + STAGING)
    if staging.exists():
        shutil.rmtree(staging)
    staging.mkdir(parents=True)
    return staging


def _replace(folder: Path, staging: Path, recorded: list[Path]) -> None:
    """Takes the last install's files out of `folder` and moves the staged ones in."""
    for path in recorded:
        path.unlink(missing_ok=True)
    for source in sorted(p for p in staging.rglob("*") if p.is_file()):
        target = folder / source.relative_to(staging)
        target.parent.mkdir(parents=True, exist_ok=True)
        source.replace(target)
    for directory in sorted((p for p in folder.rglob("*") if p.is_dir()), reverse=True):
        if not any(directory.iterdir()):
            directory.rmdir()


def _write_record(folder: Path, sources: dict[str, str]) -> None:
    files = {str(p.relative_to(folder)): _sha(p) for p in folder.rglob("*") if p.is_file()}
    (folder / RECORD).write_text(json.dumps({"sources": sources, "files": files}, indent=2) + "\n")


def _copy_tree(source: Path, dest: Path, replaced: frozenset[str] = frozenset()) -> None:
    """Copies a folder; files named in `replaced` stay out."""
    for path in source.rglob("*"):
        if path.is_file() and path.name not in replaced:
            target = dest / path.relative_to(source)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, target)


def _page(value: int) -> int:
    return (value + PAGE - 1) & ~(PAGE - 1)


def _apply(patch_name: str, patch: bytes, code: bytes) -> bytes:
    return bps.apply(patch, code) if patch_name.endswith(".bps") else ips.apply(patch, code)


def _layer(cfg: Config, game: GameSet, code: bytes, base_exheader: bytes, mods: Path, layers: set[str]) -> None:
    """Write the base mod's code as code.bin and put our patch on top as code.ips."""
    exheader = ctr.Exheader.parse(base_exheader)
    data_end = exheader.data.address + exheader.data.pages * PAGE
    payload = data_end + _page(exheader.bss_size)
    if payload != game.payload:
        raise RuntimeError(f"{game.title_id}: the base mod leaves 0x{payload:X} for our patch, the set says "
                           f"0x{game.payload or 0:X}")
    ours = patch_build.patch(cfg.repo, game.patch, payload)
    for offset, original in ours.expected.items():
        if code[offset:offset + len(original)] != original:
            raise RuntimeError(f"0x{offset + patch_build.CODE_BASE:08X} in the base mod's code is not the "
                               f"instruction our hook replaces")
    grown = bytearray(base_exheader)
    struct.pack_into("<I", grown, EXHEADER_BSS_SIZE, _page(ours.payload_end - data_end))
    (mods / "code.bin").write_bytes(code)
    (mods / "code.ips").write_bytes(ips.build(ours.records))
    (mods / "exheader.bin").write_bytes(bytes(grown))
    inputs = set_inputs.digest(cfg.repo, game.patch, AppKeys(cfg).listing)
    (mods / options.MANIFEST).write_text(options.manifest(cfg.repo, game.patch, ours.payload_start, layers,
                                                              ours.link, inputs))


def _read_romfs(files: ctr.Romfs, base_romfs: Path | None, path: str) -> bytes:
    """A RomFS file unpacked, from the base mod's copy when it replaces it."""
    base = base_romfs / path if base_romfs else None
    return lzs.unpacked(base.read_bytes() if base and base.exists() else files.read(path))


def _rooms(rom: ctr.Ncch, base_romfs: Path | None) -> dict[str, bytes]:
    """Every room file, unpacked, the base mod's copy where it replaces one."""
    files = rom.romfs()
    return {path: _read_romfs(files, base_romfs, path) for path in files.files if stairs.scene_of(path)}


def _floored_rooms(rooms: dict[str, bytes]) -> dict[str, bytes]:
    """Every room with a patchwork floor, its floors mapped by position (ground_uv)."""
    out = {}
    for path, data in rooms.items():
        mapped, textures = ground_uv.room(data)
        if textures:
            out[path] = mapped
    return out


def _grassed_rooms(rooms: dict[str, bytes], pattern: str | None, label: str = "") -> dict[str, bytes]:
    """Every room with grass cards (textures named by `pattern`), its cards stood up as blades (grass)."""
    out = {}
    for path, data in rooms.items() if pattern else ():
        grown, lines = grass.room(data, pattern)
        for line in lines:
            print(f"Grass{label}, {path}: {line}")
        if grown != data:
            out[path] = grown
    return out


def _scenes(rooms: dict[str, bytes], wanted: set[str | None] | None = None) -> list[dict[str, bytes]]:
    """The rooms by scene; with `wanted`, just those scenes."""
    scenes: dict[str | None, dict[str, bytes]] = defaultdict(dict)
    for path, data in rooms.items():
        scene = stairs.scene_of(path)
        if wanted is None or scene in wanted:
            scenes[scene][path] = data
    return list(scenes.values())


def _smoothed_rooms(rooms: dict[str, bytes], stairs_named: str | None, only: set[str] | None = None,
                    label: str = "") -> dict[str, bytes]:
    """Every room with an opaque floor (with `only`, just those rooms), its floors but the stair
    ramps bent smoothly where their faces meet (ground_smooth). A room is cut coarser, or stays
    flat, where smoothing would leave one of its scene's ground fades (ground_blend) no room in a
    model."""
    candidates = set(rooms) if only is None else only
    out = {}
    for scene in _scenes(rooms, {stairs.scene_of(path) for path in candidates}):
        refused = ground_blend.scene(scene)[2]
        trying = candidates & set(scene)
        for first in range(len(ground_smooth.LEVELS)):
            smooth, notes = {}, {}
            for path in trying:
                bent, lines = ground_smooth.room(scene[path], stairs_named, ground_smooth.LEVELS[first:])
                if bent != scene[path]:
                    smooth[path], notes[path] = bent, lines
            lost = ground_blend.scene({**scene, **{p: out.get(p, d) for p, d in scene.items()}, **smooth})[2] - refused
            crowded = {room for room, _, _ in lost}
            for path, bent in smooth.items():
                if path not in crowded:
                    for line in notes[path]:
                        print(f"Ground smoothed{label}, {path}: {line}")
                    out[path] = bent
            trying = crowded & set(smooth)
            if not trying:
                break
        for path in sorted(trying):
            print(f"Ground smoothed{label}, {path}: left flat, a ground fade would not fit beside it")
    return out


def _faded_rooms(rooms: dict[str, bytes], only: set[str] | None = None, label: str = "") -> dict[str, bytes]:
    """The rooms whose ground ground_blend faded over the floors it meets, each scene's rooms
    read together; with `only`, just the scenes of those rooms, and just those rooms."""
    wanted = {stairs.scene_of(path) for path in only} if only is not None else None
    out = {}
    for scene in _scenes(rooms, wanted):
        faded, lines, _ = ground_blend.scene(scene)
        out.update(faded)
        for line in lines:
            print(f"Ground faded{label}, {line}")
    return out if only is None else {path: data for path, data in out.items() if path in only}


def _stepped_rooms(rom: ctr.Ncch, base_romfs: Path | None, floored: dict[str, bytes], named: str,
                   pack: TexturePack | None, rules: bgcheck.Rules,
                   style) -> tuple[dict[str, bytes], dict[str, bgcheck.Use]]:
    """Every room with stair ramps drawn in `style` (stairs.Painted or stairs_stone.Stone), and its
    scene with the collision on those ramps stepped; a room is stepped from its `floored` copy, else
    the base mod's, else the game's. With them, what each stepped scene's collision takes of the
    game's room for it; a scene over that is refused."""
    files = rom.romfs()

    def read(path: str) -> bytes:
        return floored[path] if path in floored else _read_romfs(files, base_romfs, path)

    out = {}
    drawn: dict[str, list[stairs.Ramp]] = {}
    for path in files.files:
        scene = stairs.scene_of(path)
        if scene is None:
            continue
        data, stepped = stairs.room(read(path), named, pack, style)
        if stepped:
            out[path] = data
            drawn.setdefault(scene, []).extend(stairs.room_ramps(read(path), named, pack, style.rise))
    ids = rules.scene_ids()
    uses = {}
    for scene, ramps in drawn.items():
        data = stairs.collision(zsi.Scene.parse(read(scene)), ramps, style)
        if data is None:
            continue
        if scene not in ids:
            raise RuntimeError(f"{scene}: not in the game's scene table")
        uses[scene] = rules.use(zsi.Scene.parse(data), ids[scene])
        if (over := uses[scene].over()) is not None:
            raise RuntimeError(f"{scene}: stepped, it has {over}")
        out[scene] = data
    return out, uses


def install(cfg: Config, game: GameSet) -> Path:
    rom_path = cfg.rom(game.title_id)
    try:
        rom = ctr.open_cci(rom_path)
        vanilla = rom.code()
    except ValueError as error:
        raise source_check.Refused(f"{rom_path.name} is not a decrypted 3DS dump\n{error}") from error
    if ctr.sha256(vanilla) != game.code_sha256:
        raise source_check.Refused(f"{rom_path.name} is not the dump this setup was made for\n"
                                   f"It needs {game.dump}")
    root, texture_root = _sources(cfg, game)
    code_patch = root / game.base["code_patch"]

    base_romfs = root / game.base["romfs"] if "romfs" in game.base else None
    pack = TexturePack(texture_root) if texture_root else None
    if game.hud and not pack:
        raise RuntimeError(f"{game.title_id}: the menu textures are built on a texture pack, and the set has none")
    if game.stairs and not game.patch:
        raise RuntimeError(f"{game.title_id}: stairs want the patch whose options.toml switches them")
    stairs_layers = options.layers(cfg.repo, game.patch, STAIRS_OPTION) if game.stairs else ()
    code = _apply(game.base["code_patch"], code_patch.read_bytes(), vanilla) if game.patch else vanilla
    game_rooms = _rooms(rom, base_romfs)
    floored = _floored_rooms(game_rooms)
    smoothed = _smoothed_rooms({**game_rooms, **floored}, game.stairs)
    grounds = {**floored, **smoothed, **_faded_rooms({**game_rooms, **floored, **smoothed})}
    grounds = {**grounds, **_grassed_rooms({path: grounds.get(path, data) for path, data in game_rooms.items()},
                                           game.grass)}
    # Each size of steps is a layer of its own.
    rooms: dict[str, dict[str, bytes]] = {}
    rules = bgcheck.Rules(game.patch, symbols.load(cfg.repo, game.patch), code) if game.stairs else None
    # Every stone size wears the same stone textures.
    stone = stairs_stone.StoneTextures(pack)
    for layer in stairs_layers:
        style = stairs_stone.Stone(layer.rise, stone) if layer.style == "stone" else stairs.Painted(layer.rise)
        stepped, uses = _stepped_rooms(rom, base_romfs, floored, game.stairs, pack, rules, style)
        # Stairs step the flat rooms; the ground is smoothed, faded, then grassed in what room they leave.
        label = f" ({layer.label})"
        layered = {**game_rooms, **floored, **smoothed, **stepped}
        stepped = {**stepped, **_smoothed_rooms(layered, game.stairs, set(stepped) & set(game_rooms), label)}
        faded = {**stepped, **_faded_rooms({**layered, **stepped}, set(stepped), label)}
        rooms[layer.folder] = {**faded, **_grassed_rooms(
            {path: data for path, data in faded.items() if path in game_rooms}, game.grass, label)}
        for scene, use in uses.items():
            print(f"{layer.label} {scene}: {use}")
    for name, steps in sorted(stone.chosen.items()):
        print(f"Stone layers, {name}: {'stone' if stairs_stone.reads_as_stone(steps) else 'painted'}"
              f" (hue {steps.hue:.0f}, saturation {steps.saturation:.2f})")
    menus, keyboard = (hud.build(rom.romfs(), base_romfs, pack, cfg.repo / "sets" / game.hud, cfg.key_font(),
                                 cfg.glyph_set(), cfg.hud_set(), AppKeys(cfg))
                       if game.hud else ({}, {}))

    words, letters = _text(cfg, game, rom, base_romfs, pack)
    fixes = (pack_fixes.build(texture_root, cfg.repo / "sets" / game.textures["fixes"])
             if texture_root and game.textures and "fixes" in game.textures else {})

    mods = cfg.mods_dir(game.title_id)
    textures = cfg.textures_dir(game.title_id) if game.textures or menus or letters or stone.pack_images else None
    staged = [(folder, _staging(folder)) for folder in (mods, textures) if folder is not None]
    try:
        _build_mods(cfg, game, rom, pack, code, root, base_romfs, staged[0][1], grounds, rooms, words)
        if textures is not None:
            _build_textures(game, texture_root, menus, keyboard, letters, stone.pack_images, fixes, staged[1][1])
        # Every refusal comes before the first file is taken out.
        recorded = [_recorded(folder) for folder, _ in staged]
        for (folder, staging), files in zip(staged, recorded):
            _replace(folder, staging, files)
    finally:
        for _, staging in staged:
            shutil.rmtree(staging, ignore_errors=True)
    if game.azahar_global:
        azahar_config.set_global(cfg.azahar_config, game.azahar_global)
    return mods


def _text(cfg: Config, game: GameSet, rom: ctr.Ncch, base_romfs: Path | None,
          pack: TexturePack | None) -> tuple[dict[str, bytes], dict[str, bytes]]:
    """The set's text: the game's font and message files to replace, and the pack's images of
    the font. A file the base mod replaces is refused: two owners of one file."""
    if not game.text:
        return {}, {}
    files = rom.romfs()

    def read(path: str) -> bytes:
        if base_romfs and (base_romfs / path).exists():
            raise RuntimeError(f"{path}: the base mod replaces it, and so would the set's text")
        return files.read(path)

    # Azahar names a texture by its decoded pixels unless a pack's config says otherwise.
    return text.build(read, cfg.repo / "sets" / game.text, pack.new_hash if pack else False)


def _build_mods(cfg: Config, game: GameSet, rom: ctr.Ncch, pack: TexturePack | None, code: bytes, root: Path,
                base_romfs: Path | None, mods: Path, grounds: dict[str, bytes], rooms: dict[str, dict[str, bytes]],
                words: dict[str, bytes]) -> None:
    """The game's mods folder, whole, with its record. `grounds` are the rooms whose ground changed
    (ground_uv, ground_blend), `rooms` the stepped files by layer folder."""
    if game.patch:
        _layer(cfg, game, code, (root / game.base["exheader"]).read_bytes(), mods, set(rooms))
    else:
        shutil.copyfile(root / game.base["code_patch"], mods / Path(game.base["code_patch"]).name)
        shutil.copyfile(root / game.base["exheader"], mods / "exheader.bin")
    if base_romfs:
        _copy_tree(base_romfs, mods / "romfs")
    for path, data in [*grounds.items(), *words.items()]:
        target = mods / "romfs" / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    for item, png in (hud_icons.build(cfg.repo, game.patch, rom.romfs(), pack, code) if game.patch else {}).items():
        target = mods / games.HUD_ICONS / f"{item}.png"
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(png)
    for folder, files in rooms.items():
        for path, data in files.items():
            target = mods / folder / path
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
    _write_record(mods, {"base": game.base["name"], "patch": game.patch or "",
                         "stairs": "yes" if game.stairs else "no"})


def _build_textures(game: GameSet, texture_root: Path | None, menus: dict[str, bytes],
                    keyboard: dict[str, bytes], letters: dict[str, bytes], steps: dict[str, bytes],
                    fixes: dict[str, bytes], textures: Path) -> None:
    """The game's textures folder, whole, with its record. `steps` are the stone stairs' textures,
    `fixes` the pack's images moved onto the game's layout (pack_fixes)."""
    if texture_root:
        # Azahar keeps one texture per hash: ours stand in for the pack's copies of the same name.
        _copy_tree(texture_root, textures, frozenset(menus) | frozenset(fixes))
    for name, png in fixes.items():
        target = textures / PACK_FIXES_FOLDER / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(png)
    for name, png in menus.items():
        target = textures / HUD_FOLDER / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(png)
    for name, png in keyboard.items():
        target = textures / KEYBOARD_VARIANT / HUD_FOLDER / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(png)
    for name, png in letters.items():
        target = textures / TEXT_FOLDER / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(png)
    for name, png in steps.items():
        target = textures / STAIRS_FOLDER / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(png)
    _write_record(textures, {"textures": game.textures["name"] if game.textures else "",
                             "hud": game.hud or "", "text": game.text or ""})
