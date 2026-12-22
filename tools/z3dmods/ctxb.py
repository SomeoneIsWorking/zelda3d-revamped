"""CTXB texture bundles (menu and message art), written: a header and one CMB-style texture table."""

from __future__ import annotations

import struct

MAGIC = b"ctxb"
# The header, then the table at 0x18, then pixels.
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
