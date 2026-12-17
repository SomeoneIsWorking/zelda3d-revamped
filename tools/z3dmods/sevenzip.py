"""Files read out of a .7z archive with Python's own LZMA: the archives whose folders are packed
with LZMA or LZMA2 alone (no filters, no encryption), as a mod's release is (Project
Restoration's). The layout is 7-Zip's 7zFormat.txt: a signature header, the packed streams, and
a header after them, itself packed when it starts with kEncodedHeader.
"""

from __future__ import annotations

import lzma
import struct
from dataclasses import dataclass
from pathlib import Path

SIGNATURE = b"7z\xbc\xaf\x27\x1c"
SIGNATURE_SIZE = 32
# Property ids (7zFormat.txt).
END, HEADER, MAIN_STREAMS, FILES_INFO = 0x00, 0x01, 0x04, 0x05
PACK_INFO, UNPACK_INFO, SUB_STREAMS = 0x06, 0x07, 0x08
SIZE, CRC, FOLDER, CODERS_UNPACK_SIZE, NUM_UNPACK_STREAM = 0x09, 0x0A, 0x0B, 0x0C, 0x0D
EMPTY_STREAM, NAMES, ENCODED_HEADER = 0x0E, 0x11, 0x17
LZMA2, LZMA = b"\x21", b"\x03\x01\x01"


class Unreadable(ValueError):
    """An archive this reader does not open: another coder, a filter, encryption."""


@dataclass
class _Folder:
    coder: bytes
    props: bytes
    unpack_size: int = 0
    has_crc: bool = False


class _Reader:
    def __init__(self, data: bytes) -> None:
        self.data, self.at = data, 0

    def byte(self) -> int:
        self.at += 1
        return self.data[self.at - 1]

    def take(self, count: int) -> bytes:
        self.at += count
        return self.data[self.at - count:self.at]

    def number(self) -> int:
        first = self.byte()
        mask, value = 0x80, 0
        for extra in range(8):
            if not first & mask:
                return value | ((first & (mask - 1)) << (8 * extra))
            value |= self.byte() << (8 * extra)
            mask >>= 1
        return value

    def bits(self, count: int) -> list[bool]:
        out, current, mask = [], 0, 0
        for _ in range(count):
            if mask == 0:
                current, mask = self.byte(), 0x80
            out.append(bool(current & mask))
            mask >>= 1
        return out

    def digests(self, count: int) -> list[bool]:
        """Skips `count` CRCs; which of them are defined."""
        defined = [True] * count if self.byte() else self.bits(count)
        self.take(4 * sum(defined))
        return defined


def _filters(folder: _Folder) -> list[dict]:
    if folder.coder == LZMA2:
        prop = folder.props[0]
        size = 0xFFFFFFFF if prop >= 40 else (2 | (prop & 1)) << (prop // 2 + 11)
        return [{"id": lzma.FILTER_LZMA2, "dict_size": size}]
    if folder.coder == LZMA:
        settings, size = folder.props[0], struct.unpack_from("<I", folder.props, 1)[0]
        return [{"id": lzma.FILTER_LZMA1, "lc": settings % 9, "lp": settings // 9 % 5, "pb": settings // 45,
                 "dict_size": size}]
    raise Unreadable(f"coder {folder.coder.hex()} is not LZMA or LZMA2")


@dataclass
class _Streams:
    pack_pos: int
    pack_sizes: list[int]
    folders: list[_Folder]
    # Each folder's files' sizes, in order.
    files: list[list[int]]


def _streams(reader: _Reader) -> _Streams:
    streams = _Streams(0, [], [], [])
    while (kind := reader.byte()) != END:
        if kind == PACK_INFO:
            streams.pack_pos, count = reader.number(), reader.number()
            while (part := reader.byte()) != END:
                if part == SIZE:
                    streams.pack_sizes = [reader.number() for _ in range(count)]
                elif part == CRC:
                    reader.digests(count)
        elif kind == UNPACK_INFO:
            if reader.byte() != FOLDER:
                raise Unreadable("no folders")
            count = reader.number()
            if reader.byte():
                raise Unreadable("external folders")
            for _ in range(count):
                if reader.number() != 1:
                    raise Unreadable("a folder of more than one coder (a filter)")
                flags = reader.byte()
                coder = reader.take(flags & 0x0F)
                if flags & 0x10:
                    raise Unreadable("a coder of more than one stream")
                props = reader.take(reader.number()) if flags & 0x20 else b""
                streams.folders.append(_Folder(coder, props))
            if reader.byte() != CODERS_UNPACK_SIZE:
                raise Unreadable("no unpack sizes")
            for folder in streams.folders:
                folder.unpack_size = reader.number()
            while (part := reader.byte()) != END:
                if part == CRC:
                    for folder, defined in zip(streams.folders, reader.digests(len(streams.folders)), strict=True):
                        folder.has_crc = defined
        elif kind == SUB_STREAMS:
            counts = [1] * len(streams.folders)
            part = reader.byte()
            if part == NUM_UNPACK_STREAM:
                counts = [reader.number() for _ in streams.folders]
                part = reader.byte()
            sized = part == SIZE
            for folder, count in zip(streams.folders, counts, strict=True):
                sizes = [reader.number() for _ in range(count - 1)] if sized and count else []
                streams.files.append([*sizes, folder.unpack_size - sum(sizes)] if count else [])
            if sized:
                part = reader.byte()
            while part != END:
                if part == CRC:
                    reader.digests(sum(c for f, c in zip(streams.folders, counts, strict=True)
                                       if c != 1 or not f.has_crc))
                part = reader.byte()
        else:
            raise Unreadable(f"streams property {kind:#x}")
    if not streams.files:
        streams.files = [[folder.unpack_size] for folder in streams.folders]
    return streams


def _unpacked(data: bytes, streams: _Streams) -> list[bytes]:
    out, at = [], SIGNATURE_SIZE + streams.pack_pos
    for folder, size in zip(streams.folders, streams.pack_sizes, strict=True):
        decoder = lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=_filters(folder))
        unpacked = decoder.decompress(data[at:at + size], folder.unpack_size)
        if len(unpacked) != folder.unpack_size:
            raise Unreadable("a folder unpacked short")
        out.append(unpacked)
        at += size
    return out


def read(archive: Path) -> dict[str, bytes]:
    """Each file in `archive`, by its path inside it."""
    data = archive.read_bytes()
    if data[:6] != SIGNATURE:
        raise Unreadable(f"{archive.name} is not a 7z archive")
    offset, size = struct.unpack_from("<QQ", data, 12)
    reader = _Reader(data[SIGNATURE_SIZE + offset:SIGNATURE_SIZE + offset + size])
    kind = reader.byte()
    if kind == ENCODED_HEADER:
        (header,) = _unpacked(data, _streams(reader))
        reader = _Reader(header)
        kind = reader.byte()
    if kind != HEADER:
        raise Unreadable(f"header {kind:#x}")
    streams, names, empty = None, [], []
    while (part := reader.byte()) != END:
        if part == MAIN_STREAMS:
            streams = _streams(reader)
        elif part == FILES_INFO:
            count = reader.number()
            while (prop := reader.byte()) != END:
                body = _Reader(reader.take(reader.number()))
                if prop == EMPTY_STREAM:
                    empty = body.bits(count)
                elif prop == NAMES:
                    if body.byte():
                        raise Unreadable("external names")
                    names = body.data[1:].decode("utf-16-le").split("\0")[:count]
        else:
            raise Unreadable(f"header property {part:#x}")
    empty = empty or [False] * len(names)
    sizes = [size for folder in streams.files for size in folder] if streams else []
    blobs = []
    for folder, unpacked in zip(streams.files, _unpacked(data, streams), strict=True) if streams else ():
        at = 0
        for size in folder:
            blobs.append(unpacked[at:at + size])
            at += size
    if len(blobs) != len(sizes) or sum(not e for e in empty) != len(blobs):
        raise Unreadable("the files do not match the streams")
    files, next_blob = {}, iter(blobs)
    for name, is_empty in zip(names, empty, strict=True):
        if not is_empty:
            files[name.replace("\\", "/")] = next(next_blob)
    return files


def extract(archive: Path, target: Path) -> None:
    """`archive`'s files written under `target`; a path that leaves it is refused."""
    root = target.resolve()
    for name, data in read(archive).items():
        path = (target / name).resolve()
        if not path.is_relative_to(root):
            raise Unreadable(f"{name} leaves the folder")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
