"""Install a game's mod set into Azahar's load/ folders, recording every file it writes.

A set is built whole in a folder beside its target and moved in only when nothing failed, so a
failed install leaves the installed set as it was."""

from __future__ import annotations

import hashlib
import json
import os
import re
import shutil
import struct
from collections import defaultdict
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path
from typing import Any

from z3dmods import (
    azahar_config,
    bgcheck,
    bps,
    chains,
    chests,
    cores,
    ctr,
    debug_places,
    games,
    grass,
    ground_blend,
    ground_uv,
    hud,
    hud_icons,
    ips,
    ivy,
    lawn,
    lzs,
    menu_atlas,
    menu_text,
    mod_download,
    options,
    pack_fixes,
    patch_build,
    room_cache,
    set_inputs,
    source_check,
    stairs,
    stairs_stone,
    symbols,
    text,
    vine_walls,
    vines,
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
    # The vine cards stood out as 3D vines: each kind and the texture names it takes. "climb" and
    # "hang" are baked into the rooms (vines.py); "stems", moss cards cut where their stems begin
    # (vines.py), whose stems the app hangs in 3D (ivy.py); "regions", opaque cards that paint vines
    # on a climbable wall, whose triangles on the scene's climbable collision the ivy grows over
    # (vines.region_rooms); "region_walls", each region texture's plain wall beside it (by texture
    # name), painted over the patch under the ivy (vine_walls.region_wall).
    vines: dict[str, Any] | None = None
    # Grow ivy the z3d app draws over the climbable cards drawn with a texture whose name matches this.
    ivy: str | None = None
    # Actor archives whose chain is two crossed cards, and the model in each: made of links (chains.py).
    chains: dict[str, str] | None = None
    # The game whose brown chest the treasure chests take, where the player has it (chests.py).
    chests: str | None = None

    @classmethod
    def named(cls, repo: Path, name: str) -> GameSet:
        """A game's set, sets/<name>.json."""
        raw = json.loads((repo / "sets" / f"{name}.json").read_text())
        return cls(raw["title_id"], raw["dump"], raw["code_sha256"], raw["base"], raw.get("textures"),
                   raw.get("azahar_global", {}), raw.get("patch"),
                   int(raw["payload"], 16) if "payload" in raw else None,
                   raw.get("stairs"), raw.get("grass"), raw.get("hud"), raw.get("text"), raw.get("vines"), raw.get("ivy"),
                   raw.get("chains"), raw.get("chests"))


def _sources(cfg: Config, game: GameSet) -> tuple[Path, Path | None]:
    """The base mod's folder and the texture pack's among the player's downloads: the copies
    the set names by hash (source_check.py). The pack is None when the player has none; a base mod
    the player has no copy of is downloaded (mod_download.py)."""
    used = {game.base[key] for key in ("code_patch", "exheader", "romfs") if key in game.base}
    if used != set(game.base["sha256"]):
        raise RuntimeError(f"{game.title_id}: the set's base hashes do not cover exactly {sorted(used)}")
    if cfg.mod_sources.is_dir():
        source_check.unpack(cfg.mod_sources)
    try:
        base = source_check.find_files(cfg.mod_sources, game.base["name"], game.base["from"],
                                       game.base["code_patch"], game.base["sha256"])
    except source_check.Refused:
        if "download" not in game.base:
            raise
        base = mod_download.base(cfg.app_data, game.title_id, game.base)
    textures = game.textures and source_check.find_pack(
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
    """Copies a folder; files named in `replaced` stay out. A file is linked where the folders
    share a disk (the install writes new files and never into a copied one), else copied."""
    for path in source.rglob("*"):
        if path.is_file() and path.name not in replaced:
            target = dest / path.relative_to(source)
            target.parent.mkdir(parents=True, exist_ok=True)
            try:
                os.link(path, target)
            except OSError:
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
            raise RuntimeError(f"0x{offset + symbols.CODE_BASE:08X} in the base mod's code is not the "
                               f"instruction our hook replaces")
    grown = bytearray(base_exheader)
    struct.pack_into("<I", grown, EXHEADER_BSS_SIZE, _page(ours.payload_end - data_end))
    (mods / "code.bin").write_bytes(code)
    (mods / "code.ips").write_bytes(ips.build(ours.records))
    (mods / "exheader.bin").write_bytes(bytes(grown))
    inputs = set_inputs.digest(cfg.repo, game.patch, AppKeys(cfg).listing)
    (mods / options.MANIFEST).write_text(options.manifest(cfg.repo, game.patch, ours.payload_start, layers,
                                                              ours.link, inputs,
                                                              debug_places.manifest(cfg.repo, game.patch, code)))


def _base_or_rom(files: ctr.Romfs, base_romfs: Path | None, path: str) -> bytes:
    """A RomFS file as stored, from the base mod's copy when it replaces it."""
    base = base_romfs / path if base_romfs else None
    return base.read_bytes() if base and base.exists() else files.read(path)


def _read_romfs(files: ctr.Romfs, base_romfs: Path | None, path: str) -> bytes:
    """A RomFS file unpacked, from the base mod's copy when it replaces it."""
    return lzs.unpacked(_base_or_rom(files, base_romfs, path))


def _rooms(rom: ctr.Ncch, base_romfs: Path | None) -> dict[str, bytes]:
    """Every room and scene file, unpacked, the base mod's copy where it replaces one."""
    files = rom.romfs()
    paths = [path for path in files.files if stairs.scene_of(path)]
    stored = [_base_or_rom(files, base_romfs, path) for path in paths]
    return dict(zip(paths, cores.each(lzs.unpacked, stored), strict=True))


def _floored_rooms(rooms: dict[str, bytes]) -> dict[str, bytes]:
    """Every room with a patchwork floor, its floors mapped by position (ground_uv)."""
    return {path: mapped for path, (mapped, textures) in zip(rooms, cores.each(ground_uv.room, rooms.values()),
                                                             strict=True) if textures}


def _grassed_rooms(rooms: dict[str, bytes], pattern: str | None, label: str = "") -> dict[str, bytes]:
    """Every room with grass cards (textures named by `pattern`), its cards dropped (grass)."""
    if not pattern:
        return {}
    out = {}
    for (path, data), (grown, lines) in zip(rooms.items(), cores.each(grass.room, rooms.values(), pattern),
                                            strict=True):
        for line in lines:
            print(f"Grass{label}, {path}: {line}")
        if grown != data:
            out[path] = grown
    return out


def _vined(data: bytes, wanted: list[vines.Kind], cleared: vines.Cleared
           ) -> tuple[bytes, list[str], dict[str, bytes]]:
    """vines.room in a worker, with the pack images its copy of `cleared` holds after it."""
    grown, lines = vines.room(data, wanted, cleared)
    return grown, lines, cleared.pack_images


def _vined_rooms(rooms: dict[str, bytes], kinds: dict[str, str] | None, cleared: vines.Cleared,
                 label: str = "") -> dict[str, bytes]:
    """Every room with vine cards, its cards stood out as 3D vines (vines)."""
    wanted = [vines.Kind(name, pattern) for name, pattern in (kinds or {}).items() if name in vines.BAKED]
    if not wanted:
        return {}
    out = {}
    for (path, data), (grown, lines, images) in zip(rooms.items(), cores.each(_vined, rooms.values(), wanted, cleared),
                                                    strict=True):
        cleared.pack_images.update(images)
        for line in lines:
            print(f"Vines{label}, {path}: {line}")
        if grown != data:
            out[path] = grown
    return out


def _lawns(rooms: dict[str, bytes], rules: bgcheck.Rules | None) -> Callable[[], tuple[dict[str, bytes], set[int]]]:
    """The files of the lawn grass the z3d app draws over the game's rooms (lawn), and the scene
    ids with one: begun now, beside the other rooms; the returned call finishes it."""
    if rules is None:
        return lambda: ({}, set())
    laying = lawn.files_later(rooms, rules.scene_ids())

    def finish() -> tuple[dict[str, bytes], set[int]]:
        out, laid, lines = laying()
        for line in lines:
            print(f"Lawn, {line}")
        return out, laid
    return finish


def _either(first: str, second: str | None) -> str:
    """A pattern matching either."""
    return f"(?:{first})|(?:{second})" if second else first


def _ivy(rooms: dict[str, bytes], pattern: str | None, kinds: dict[str, str] | None, rules: bgcheck.Rules | None
         ) -> Callable[[], tuple[dict[str, bytes], set[int], set[int]]]:
    """The files of the ivy the z3d app draws over the climbable cards (and the climbable patches
    of opaque cards, the vines' "regions") and of the stems it hangs from the moss cards (the
    vines' "stems", ivy), and the scene ids with each: begun now, beside the other rooms (the ivy's
    cards are the install's longest pieces of work); the returned call finishes it."""
    if pattern is None or rules is None:
        return lambda: ({}, set(), set())
    regions = (kinds or {}).get("regions")
    growing = ivy.files_later(rooms, _either(pattern, regions), (kinds or {}).get("stems"), rules.scene_ids(),
                              regions)

    def finish() -> tuple[dict[str, bytes], set[int], set[int]]:
        out, grown, hung, lines = growing()
        for line in lines:
            print(f"Ivy, {line}")
        return out, grown, hung
    return finish


def _faded_rooms(rooms: dict[str, bytes], only: set[str] | None = None, label: str = "") -> dict[str, bytes]:
    """The rooms whose ground ground_blend faded over the floors it meets, each scene's rooms
    read together; with `only`, just the scenes of those rooms, and just those rooms."""
    return _faded_later(rooms, only, label)()


def _faded_later(rooms: dict[str, bytes], only: set[str] | None = None, label: str = ""
                 ) -> Callable[[], dict[str, bytes]]:
    """_faded_rooms begun now (cores.each_later); the returned call finishes it."""
    wanted = {stairs.scene_of(path) for path in only} if only is not None else None
    scenes: dict[str, dict[str, bytes]] = defaultdict(dict)
    for path, data in rooms.items():
        scene = stairs.scene_of(path)
        if wanted is None or scene in wanted:
            scenes[scene][path] = data
    fading = cores.each_later(ground_blend.scene, scenes.values())

    def finish() -> dict[str, bytes]:
        out = {}
        for faded, lines in fading():
            out.update(faded)
            for line in lines:
                print(f"Ground faded{label}, {line}")
        return out if only is None else {path: data for path, data in out.items() if path in only}
    return finish


def _stepped_rooms(rooms: dict[str, bytes], named: str, pack: TexturePack | None, rules: bgcheck.Rules,
                   styles: list) -> list[tuple[dict[str, bytes], dict[str, bgcheck.Use]]]:
    """For each style (stairs.Painted or stairs_stone.Stone), every room with stair ramps drawn in
    it, and its scene with the collision on those ramps stepped; `rooms` are every room and scene
    file as the stairs start from (floors mapped). With them, what each stepped scene's collision
    takes of the game's room for it; a scene over that is refused."""
    # A texture's name is in its room's file as it is: a room whose bytes never match has no stairs.
    name = re.compile(named.encode(), re.IGNORECASE)
    paths = [path for path in rooms if stairs.scene_of(path) and name.search(rooms[path])]
    outs: list[dict[str, bytes]] = [{} for _ in styles]
    drawn: list[dict[str, list[stairs.Ramp]]] = [{} for _ in styles]
    jobs = [(rooms[path], styles[number]) for path in paths for number in range(len(styles))]
    made = iter(cores.each(_stepped, jobs, named, pack))
    for path in paths:
        for number, style in enumerate(styles):
            data, ramps, textures = next(made)
            if textures is not None:
                style.textures.pack_images.update(textures.pack_images)
                style.textures.chosen.update(textures.chosen)
            if ramps is not None:
                outs[number][path] = data
                drawn[number].setdefault(stairs.scene_of(path), []).extend(ramps)
    ids = rules.scene_ids()
    collisions = [(number, scene, ramps) for number, scenes in enumerate(drawn) for scene, ramps in scenes.items()]
    for scene in {scene for _, scene, _ in collisions}:
        if scene not in ids:
            raise RuntimeError(f"{scene}: not in the game's scene table")
    uses: list[dict[str, bgcheck.Use]] = [{} for _ in styles]
    for (number, scene, _), (data, use) in zip(
            collisions, cores.each(_collided, [(rooms[scene], ramps, styles[number], ids[scene])
                                               for number, scene, ramps in collisions], rules), strict=True):
        if data is None:
            continue
        if (over := use.over()) is not None:
            raise RuntimeError(f"{scene}: stepped, it has {over}")
        uses[number][scene] = use
        outs[number][scene] = data
    return list(zip(outs, uses, strict=True))


def _stepped(job: tuple, named: str, pack: TexturePack | None
             ) -> tuple[bytes, list[stairs.Ramp] | None, stairs_stone.StoneTextures | None]:
    """stairs.room in a worker, a room in a style: the room, its ramps when it was stepped (else
    None), and what the worker's copy of the style's stone textures holds after it."""
    data, style = job
    stepped_data, stepped = stairs.room(data, named, pack, style)
    ramps = stairs.room_ramps(data, named, pack, style.rise) if stepped else None
    return stepped_data, ramps, getattr(style, "textures", None)


def _collided(job: tuple, rules: bgcheck.Rules) -> tuple[bytes | None, bgcheck.Use | None]:
    """stairs.collision in a worker: a scene file with its ramps' collision stepped, and what it
    takes of the game's room for it; (None, None) when no triangle lies on a ramp."""
    scene_data, ramps, style, scene_id = job
    data = stairs.collision(zsi.Scene.parse(scene_data), ramps, style)
    return (None, None) if data is None else (data, rules.use(zsi.Scene.parse(data), scene_id))


def _made_rooms(game: GameSet, rom: ctr.Ncch, base_romfs: Path | None, pack: TexturePack | None, code: bytes,
                stairs_layers: tuple[options.Layer, ...], decomp: symbols.Decomp | None,
) -> room_cache.Rooms:
    """Every room the set changes: floors mapped, grounds faded, grass, lawns, and each stairs
    layer's stepped rooms with the stone's images."""
    game_rooms = _rooms(rom, base_romfs)
    # The scene file of each room: its collision.
    game_scenes = {scene: _read_romfs(rom.romfs(), base_romfs, scene)
                   for scene in sorted({stairs.scene_of(path) for path in game_rooms})}
    rules = bgcheck.Rules(game.patch, decomp, code) if decomp is not None else None
    # The vines grow over the climbable patches' triangles alone; the game draws its cards whole.
    regions = (game.vines or {}).get("regions")
    climbing = {**game_rooms, **(vines.region_rooms(game_rooms, game_scenes, regions) if regions else {})}
    ivy_grown = _ivy(climbing, game.ivy, game.vines, rules)
    lawn_laid = _lawns(game_rooms, rules if game.grass else None)
    cards_cleared = (cores.later(ivy.card_images, climbing, game.ivy, regions, (game.vines or {}).get("region_walls"),
                                 pack) if game.ivy else None)
    floored = _floored_rooms(game_rooms)
    grounds = {**floored, **_faded_rooms({**game_rooms, **floored})}
    grounds = {**grounds, **_grassed_rooms({path: grounds.get(path, data) for path, data in game_rooms.items()},
                                           game.grass)}
    cleared = vines.Cleared(pack)
    grounds = {**grounds, **_vined_rooms({path: grounds.get(path, data) for path, data in game_rooms.items()},
                                         game.vines, cleared)}
    # Each size of steps is a layer of its own.
    rooms: dict[str, dict[str, bytes]] = {}
    # Every stone size wears the same stone textures.
    stone = stairs_stone.StoneTextures(pack)
    styles = [stairs_stone.Stone(layer.rise, stone) if layer.style == "stone" else stairs.Painted(layer.rise)
              for layer in stairs_layers]
    every = _stepped_rooms({**game_rooms, **floored, **game_scenes}, game.stairs, pack, rules, styles) if styles else []
    # The ground fades after the stairs, in what room the stairs leave: every layer's at once.
    fading = [_faded_later({**game_rooms, **floored, **stepped}, set(stepped), f" ({layer.label})")
              for layer, (stepped, _) in zip(stairs_layers, every, strict=True)]
    for layer, (stepped, uses), faded in zip(stairs_layers, every, fading, strict=True):
        label = f" ({layer.label})"
        layered = {**stepped, **faded()}
        rooms[layer.folder] = {**layered, **_grassed_rooms(
            {path: data for path, data in layered.items() if path in game_rooms}, game.grass, label)}
        rooms[layer.folder] = {**rooms[layer.folder], **_vined_rooms(
            {path: data for path, data in rooms[layer.folder].items() if path in game_rooms}, game.vines, cleared, label)}
        for scene, use in uses.items():
            print(f"{layer.label} {scene}: {use}")
    lawns, with_lawn = lawn_laid()
    grounds = {**grounds, **lawns}
    grown, with_ivy, with_stems = ivy_grown()
    grounds = {**grounds, **grown}
    variants = {}
    if with_ivy:
        variants[ivy.VARIANT] = cards_cleared.result()
    if with_ivy or with_stems or with_lawn:
        grounds[vine_walls.SCENES_PATH] = vine_walls.scenes(with_ivy, with_stems, with_lawn)
    for name, steps in sorted(stone.chosen.items()):
        print(f"Stone layers, {name}: {'stone' if stairs_stone.reads_as_stone(steps) else 'painted'}"
              f" (hue {steps.hue:.0f}, saturation {steps.saturation:.2f})")
    return room_cache.Rooms(grounds, rooms, {**stone.pack_images, **cleared.pack_images},
                            {name: images for name, images in variants.items() if images})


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
    if game.stairs and not game.patch:
        raise RuntimeError(f"{game.title_id}: stairs want the patch whose options.toml switches them")
    stairs_layers = options.layers(cfg.repo, game.patch, STAIRS_OPTION) if game.stairs else ()
    code = _apply(game.base["code_patch"], code_patch.read_bytes(), vanilla) if game.patch else vanilla
    decomp = symbols.load(cfg.repo, game.patch) if game.stairs or game.grass or game.ivy else None
    # The menus and the words need none of the rooms: each is made on a core of its own meanwhile.
    menus_made = (cores.later(hud.build, rom.romfs(), base_romfs, pack, cfg.repo / "sets" / game.hud, cfg.key_font(),
                              cfg.glyph_set(), cfg.hud_set(), AppKeys(cfg))
                  if game.hud else None)
    words_made = cores.later(_text, cfg, game, rom, base_romfs, pack, code)
    icons_made = cores.later(hud_icons.build, cfg.repo, game.patch, rom.romfs(), pack, code) if game.patch else None
    sheet_made = cores.later(hud_icons.cleaned_sheet, cfg.repo, game.patch, rom.romfs(), pack) if game.patch else None
    ivy_made = cores.later(ivy.pack_images, pack.new_hash if pack else False) if game.ivy else None
    key = room_cache.digest(cfg.repo, game, stairs_layers, decomp)
    made = room_cache.load(cfg.app_data, game.title_id, key)
    if made is None:
        made = _made_rooms(game, rom, base_romfs, pack, code, stairs_layers, decomp)
        room_cache.save(cfg.app_data, game.title_id, key, made)
    else:
        print(f"{game.title_id}: rooms reused, their inputs unchanged")
    grounds, rooms = made.grounds, made.layers
    menus, keyboard = menus_made.result() if menus_made else ({}, {})
    menus = {**menus, **menu_atlas.pack_images(game.patch or "", pack.new_hash if pack else False)}
    if ivy_made:
        menus = {**menus, **ivy_made.result()}
    if sheet_made:
        menus = {**menus, **sheet_made.result()}

    words, letters = words_made.result()
    fixes = (pack_fixes.build(texture_root, cfg.repo / "sets" / game.textures["fixes"])
             if texture_root and game.textures and "fixes" in game.textures else {})

    boxes, box_images = _chests(cfg, game, rom, base_romfs, pack)
    fixes = {**fixes, **box_images}
    mods = cfg.mods_dir(game.title_id)
    textures = cfg.textures_dir(game.title_id) if game.textures or menus or letters or made.stone_images else None
    staged = [(folder, _staging(folder)) for folder in (mods, textures) if folder is not None]
    try:
        _build_mods(cfg, game, rom, pack, code, root, base_romfs, staged[0][1], grounds, rooms,
                    {**words, **boxes, **_chained(game, rom, base_romfs)}, icons_made.result() if icons_made else {})
        if textures is not None:
            _build_textures(game, texture_root, menus, keyboard, letters, made.stone_images, fixes, staged[1][1],
                            made.variant_images)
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


def _chained(game: GameSet, rom: ctr.Ncch, base_romfs: Path | None) -> dict[str, bytes]:
    """The set's actor archives with their chains linked."""
    return {path: chains.archive(_read_romfs(rom.romfs(), base_romfs, path), model)
            for path, model in (game.chains or {}).items()}


def _dump(cfg: Config, game: GameSet) -> ctr.Ncch | None:
    """The player's dump of a game this set only borrows from, None unless it is the one that game's set is
    made for."""
    path = cfg.roms.get(game.title_id)
    if path is None or not path.is_file():
        return None
    try:
        rom = ctr.open_cci(path)
        return rom if ctr.sha256(rom.code()) == game.code_sha256 else None
    except ValueError:
        # Not decrypted.
        return None


def _pack(cfg: Config, game: GameSet) -> TexturePack | None:
    """The player's texture pack for a game this set only borrows from, None unless it is that set's."""
    wanted = game.textures
    if not wanted:
        return None
    try:
        root = source_check.find_pack(cfg.mod_sources, wanted["name"], wanted["from"], wanted["folder"], wanted["sha256"])
    except source_check.Refused:
        # Another version of the pack.
        return None
    return TexturePack(root) if root else None


def _chests(cfg: Config, game: GameSet, rom: ctr.Ncch, base_romfs: Path | None,
            pack: TexturePack | None) -> tuple[dict[str, bytes], dict[str, bytes]]:
    """The chest archive with the other game's treasure chest and the pack's image of it. Nothing without
    that game's dump, or where our pack has its own chest in high resolution and that game's has not."""
    if not game.chests:
        return {}, {}
    other = GameSet.named(cfg.repo, game.chests)
    theirs = _dump(cfg, other)
    if theirs is None:
        print(f"The treasure chests stay as they are: no dump of {other.dump}")
        return {}, {}
    chest = chests.source(theirs)
    images = {}
    if pack is not None:
        their_pack = _pack(cfg, other)
        image = chests.pack_image(chest, their_pack, pack.new_hash) if their_pack else None
        if image is None:
            print(f"The treasure chests stay as they are: no texture pack for {other.dump}")
            return {}, {}
        images = dict([image])
    path = chests.OOT3D.archive
    return {path: chests.archive(_read_romfs(rom.romfs(), base_romfs, path), chest)}, images


def _text(cfg: Config, game: GameSet, rom: ctr.Ncch, base_romfs: Path | None,
          pack: TexturePack | None, code: bytes) -> tuple[dict[str, bytes], dict[str, bytes]]:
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
    def added(language: str) -> text.Added:
        return text.Added(menu_text.added(cfg.repo, game.patch, language, code, read), menu_text.like(cfg.repo, game.patch),
                          menu_text.splits(cfg.repo, game.patch))

    return text.build(read, cfg.repo / "sets" / game.text, pack.new_hash if pack else False,
                      added if game.patch and menu_text.load(cfg.repo, game.patch) else None)


def _build_mods(cfg: Config, game: GameSet, rom: ctr.Ncch, pack: TexturePack | None, code: bytes, root: Path,
                base_romfs: Path | None, mods: Path, grounds: dict[str, bytes], rooms: dict[str, dict[str, bytes]],
                replaced: dict[str, bytes], icons: dict[str, bytes]) -> None:
    """The game's mods folder, whole, with its record. `grounds` are the rooms whose ground changed
    (ground_uv, ground_blend), `rooms` the stepped files by layer folder, `replaced` the text's
    and the actors', `icons` the HUD's (hud_icons)."""
    if game.patch:
        _layer(cfg, game, code, (root / game.base["exheader"]).read_bytes(), mods, set(rooms))
    else:
        shutil.copyfile(root / game.base["code_patch"], mods / Path(game.base["code_patch"]).name)
        shutil.copyfile(root / game.base["exheader"], mods / "exheader.bin")
    if base_romfs:
        _copy_tree(base_romfs, mods / "romfs")
    for path, data in [*grounds.items(), *replaced.items()]:
        target = mods / "romfs" / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    for item, png in icons.items():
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
                    fixes: dict[str, bytes], textures: Path,
                    variants: dict[str, dict[str, bytes]] | None = None) -> None:
    """The game's textures folder, whole, with its record. `steps` are the stone stairs' textures,
    `fixes` the pack's images moved onto the game's layout (pack_fixes), `variants` the pack's
    variants' images by variant (the core's variants/<name>/, which the app selects)."""
    if texture_root:
        # Azahar keeps one texture per hash: ours stand in for the pack's copies of the same name.
        _copy_tree(texture_root, textures, frozenset(menus) | frozenset(fixes) | frozenset(steps))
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
    for variant, images in (variants or {}).items():
        for name, png in images.items():
            target = textures / "variants" / variant / name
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
