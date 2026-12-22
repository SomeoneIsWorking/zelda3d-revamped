"""OoT3D's treasure chests as MM3D's: its lid and body with their own texture, from the player's own
MM3D dump, and its texture pack's image of that texture.

Both games' chest is one model (`tr_box`): the same pivots, axes and size, a lid and a body a kind of
chest. OoT3D's treasure kind takes the shapes of MM3D's brown one and keeps its own material, so the
game opens, lights and fades it as before; the boss key's chest stays OoT3D's."""

from __future__ import annotations

import io
from dataclasses import dataclass

from z3dmods import cmb, ctr, gar, lzs, pica_texture, zar
from z3dmods.texture_pack import TexturePack

ARRAYS = ("position", "normal", "color", "tex0")


@dataclass(frozen=True)
class Kind:
    """A game's chest archive, the chest's model in it and the texture of the kind of chest wanted."""
    archive: str
    model: str
    texture: str


OOT3D = Kind("actor/zelda_box.zar", "Model/tr_box.cmb", "cmn_tr_tbox")
MM3D = Kind("actors/zelda2_box.gar.lzs", "model/tr_box.cmb", "t_box_01")


def _texture(model: cmb.Cmb, name: str) -> int:
    return next(index for index, texture in enumerate(model.textures) if texture.name == name)


def _lid_and_body(model: cmb.Cmb, texture: int) -> tuple[int, int]:
    """The two shapes drawn with a texture: the lid, which reaches further behind its hinge, first."""
    shapes = [mesh.shape for mesh in model.meshes if model.materials[mesh.material][0] == texture]
    if len(shapes) != 2:
        raise ValueError(f"{model.name}: {len(shapes)} shapes wear {model.textures[texture].name}, not 2")
    lid, body = sorted(shapes, key=lambda shape: min(x for x, _, _ in model.vertices(model.shapes[shape], "position")))
    return lid, body


def source(rom: ctr.Ncch) -> cmb.Cmb:
    """MM3D's chest, from its dump."""
    return cmb.Cmb.parse(gar.files(lzs.unpacked(rom.romfs().read(MM3D.archive)))[MM3D.model])


def archive(data: bytes, chest: cmb.Cmb) -> bytes:
    """OoT3D's chest archive with its treasure chest drawn as `chest`'s brown one."""
    model = cmb.Cmb.parse(zar.read(data, OOT3D.model))
    theirs, ours = _texture(chest, MM3D.texture), _texture(model, OOT3D.texture)
    image, old = chest.textures[theirs], model.textures[ours]
    if (image.width, image.height, image.format, image.size) != (old.width, old.height, old.format, old.size):
        raise ValueError(f"{image.name} is not {old.name}'s size and format")
    pairs = zip(_lid_and_body(model, ours), _lid_and_body(chest, theirs), strict=True)
    for shape, their_shape in pairs:
        wanted = chest.shapes[their_shape]
        model = cmb.Cmb.parse(model.with_shape(shape, {name: chest.vertices(wanted, name) for name in ARRAYS},
                                               chest.indices(wanted)))
    levels, held = 0, 0
    while held < image.size:
        held += pica_texture.level_size(image.width >> levels, image.height >> levels, image.format)
        levels += 1
    return zar.replaced(data, OOT3D.model, model.with_image(ours, image.width, image.height, levels,
                                                            chest.texture_data(image)))


def pack_image(chest: cmb.Cmb, theirs: TexturePack, new_hash: bool) -> tuple[str, bytes] | None:
    """MM3D's pack's image of the chest and the file name it has in OoT3D's pack, None without one."""
    texture = chest.textures[_texture(chest, MM3D.texture)]
    # A pack names a texture by its first level.
    data = chest.texture_data(texture)[:pica_texture.level_size(texture.width, texture.height, texture.format)]
    pixels = pica_texture.decode(data, texture.width, texture.height, texture.format)
    found = theirs.replacement(pixels, data, texture.format)
    if found is None:
        return None
    png = io.BytesIO()
    found.save(png, "PNG")
    return pica_texture.pack_name(pixels, data, texture.format, new_hash), png.getvalue()
