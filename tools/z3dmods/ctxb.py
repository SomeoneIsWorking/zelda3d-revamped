"""CTXB texture bundles (menu and message art): a header and one CMB-style texture table."""

from __future__ import annotations

import struct

from PIL import Image

from z3dmods import cmb, pica_texture

MAGIC = b"ctxb"
TABLE = 0x10
DATA = 0x14


def image(data: bytes) -> tuple[Image.Image, int, bytes]:
    """The bundle's one texture, decoded, its GL format and its own bytes."""
    if data[:4] != MAGIC:
        raise ValueError("not a CTXB bundle")
    table, base = struct.unpack_from("<II", data, TABLE)
    textures = cmb.texture_table(data, table)
    if len(textures) != 1:
        raise ValueError(f"CTXB with {len(textures)} textures")
    texture = textures[0]
    start = base + texture.offset
    pixels = data[start:start + texture.size]
    return pica_texture.decode(pixels, texture.width, texture.height, texture.format), texture.format, pixels


# A bundle of one texture as single() writes it: the header, then the table at 0x18, then pixels.
_HEADER = 0x48


def single(pixels: bytes, width: int, height: int, gl_format: int) -> bytes:
    """A bundle of one texture, `pixels` already in the PICA layout of `gl_format`."""
    header = bytearray(_HEADER)
    header[0:4] = MAGIC
    struct.pack_into("<IIIII", header, 4, len(header) + len(pixels), 1, 0, 0x18, len(header))
    header[0x18:0x1C] = b"tex "
    struct.pack_into("<II", header, 0x1C, 0x30, 1)
    struct.pack_into("<IIHHII", header, 0x24, len(pixels), 0x00010001, width, height, gl_format, 0)
    return bytes(header) + pixels
