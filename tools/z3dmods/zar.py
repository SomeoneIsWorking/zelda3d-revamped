"""ZAR archives (OoT3D's actor files): a file by the name it was packed from, and one replaced."""

from __future__ import annotations

import struct

MAGIC = b"ZAR\x01"
SIZE = 4
COUNT = 0x0A
# Each file's (size, name offset), and each file's start.
ENTRIES = 0x10
OFFSETS = 0x14
ENTRY = 8


def _file(data: bytes, name: str) -> int:
    if data[:4] != MAGIC:
        raise ValueError("not a ZAR archive")
    entries, = struct.unpack_from("<I", data, ENTRIES)
    for index in range(struct.unpack_from("<H", data, COUNT)[0]):
        at, = struct.unpack_from("<I", data, entries + index * ENTRY + 4)
        if data[at:data.index(b"\0", at)].decode("ascii") == name:
            return index
    raise ValueError(f"the archive has no {name}")


def _place(data: bytes, index: int) -> tuple[int, int]:
    entries, offsets = struct.unpack_from("<II", data, ENTRIES)
    size, = struct.unpack_from("<I", data, entries + index * ENTRY)
    start, = struct.unpack_from("<I", data, offsets + index * 4)
    return start, size


def read(data: bytes, name: str) -> bytes:
    start, size = _place(data, _file(data, name))
    return data[start:start + size]


def replaced(data: bytes, name: str, contents: bytes) -> bytes:
    """The archive with one file's contents replaced, the files after it moved."""
    index = _file(data, name)
    start, size = _place(data, index)
    end = start + size + -(start + size) % 4
    new = contents + bytes(-len(contents) % 4)
    out = bytearray(data[:start] + new + data[end:])
    entries, offsets = struct.unpack_from("<II", data, ENTRIES)
    struct.pack_into("<I", out, SIZE, len(out))
    struct.pack_into("<I", out, entries + index * ENTRY, len(contents))
    for other in range(struct.unpack_from("<H", data, COUNT)[0]):
        at, _ = _place(data, other)
        if at > start:
            struct.pack_into("<I", out, offsets + other * 4, at + start + len(new) - end)
    return bytes(out)
