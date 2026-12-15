"""3DS ETC1 and ETC1A4 textures to RGBA texels, and back.

PICA200 stores 4x4 ETC1 blocks as little-endian 64-bit words, ordered in 8x8 tiles of four blocks
(left to right, top to bottom); ETC1A4 puts a 64-bit word of 4-bit alphas before each block.
Within a block, texel x * 4 + y is the word's bit. Both ways work on every block at once (numpy).
"""

from __future__ import annotations

import numpy as np
from PIL import Image

MODIFIERS = ((2, 8), (5, 17), (9, 29), (13, 42), (18, 60), (24, 80), (33, 106), (47, 183))
ETC1 = 0x675A
ETC1A4 = 0x675B

_MODIFIERS = np.array(MODIFIERS, dtype=np.int32)
# Texel i of a block, i = x * 4 + y.
_I = np.arange(16, dtype=np.uint64)
_X = np.arange(16) // 4
_Y = np.arange(16) % 4
# An encoded texel's four choices, in the order a tie goes to: small, large, -small, -large.
_SIGN = np.array([1, 1, -1, -1], dtype=np.int32)
_LARGE = np.array([0, 1, 0, 1], dtype=np.int32)


def _blocks_to_image(blocks: np.ndarray, width: int, height: int) -> np.ndarray:
    """(blocks, 16, c) texels, each block's in x * 4 + y order, as (height, width, c) rows."""
    c = blocks.shape[-1]
    # A block: (x, y); the blocks: tiles of 2x2, tiles left to right, top to bottom.
    grid = blocks.reshape(height // 8, width // 8, 2, 2, 4, 4, c)
    return grid.transpose(0, 2, 5, 1, 3, 4, 6).reshape(height, width, c)


def _image_to_blocks(rows: np.ndarray, width: int, height: int) -> np.ndarray:
    c = rows.shape[-1]
    grid = rows.reshape(height // 8, 2, 4, width // 8, 2, 4, c)
    return grid.transpose(0, 3, 1, 4, 5, 2, 6).reshape(-1, 16, c)


def decode(data: bytes, width: int, height: int, alpha: bool) -> np.ndarray:
    """The texture as (height, width, 4) RGBA bytes, top row first."""
    count = width * height // 16
    words = np.frombuffer(data, "<u8", count=count * (2 if alpha else 1))
    if alpha:
        alphas, words = words[0::2], words[1::2]
    else:
        alphas = np.full(count, 0xFFFFFFFFFFFFFFFF, dtype=np.uint64)

    def bits(shift: int, mask: int) -> np.ndarray:
        return ((words >> np.uint64(shift)) & np.uint64(mask)).astype(np.int32)

    flip = bits(32, 1).astype(bool)
    diff = bits(33, 1).astype(bool)
    tables = np.stack([bits(37, 7), bits(34, 7)], axis=1)
    base1 = np.stack([bits(s, 0x1F) for s in (59, 51, 43)], axis=1)
    delta = np.stack([bits(s, 7) for s in (56, 48, 40)], axis=1)
    base2 = (base1 + np.where(delta & 4, delta - 8, delta)) & 0x1F
    differential = np.stack([(base1 << 3) | (base1 >> 2), (base2 << 3) | (base2 >> 2)], axis=1)
    individual = np.stack([np.stack([bits(s, 0xF) * 17 for s in (60, 52, 44)], axis=1),
                           np.stack([bits(s, 0xF) * 17 for s in (56, 48, 40)], axis=1)], axis=1)
    colors = np.where(diff[:, None, None], differential, individual)
    sub = np.where(flip[:, None], _Y[None, :] >= 2, _X[None, :] >= 2).astype(np.int32)
    low = ((words[:, None] >> _I[None, :]) & np.uint64(1)).astype(np.int32)
    high = ((words[:, None] >> (_I[None, :] + np.uint64(16))) & np.uint64(1)).astype(bool)
    table = np.take_along_axis(tables, sub, axis=1)
    modifier = _MODIFIERS[table, low]
    modifier = np.where(high, -modifier, modifier)
    base = np.take_along_axis(colors, sub[:, :, None], axis=1)
    rgb = np.clip(base + modifier[:, :, None], 0, 255)
    a = ((alphas[:, None] >> (_I[None, :] * np.uint64(4))) & np.uint64(0xF)).astype(np.int32) * 17
    texels = np.concatenate([rgb, a[:, :, None]], axis=2).astype(np.uint8)
    return _blocks_to_image(texels, width, height)


def _encode_words(rgb: np.ndarray) -> np.ndarray:
    """(blocks, 16, 3) texels as ETC1 words in individual mode: for each split, each half's mean in
    4 bits and the table that fits it best."""
    rgb = rgb.astype(np.int64)
    best_error = None
    best_word = None
    for flip in (0, 1):
        word = np.full(len(rgb), flip << 32, dtype=np.uint64)
        error = np.zeros(len(rgb), dtype=np.int64)
        for sub in (0, 1):
            members = np.array([i for i in range(16) if ((i % 4 >= 2) if flip else (i // 4 >= 2)) == bool(sub)])
            texels = rgb[:, members, :]
            base = np.clip(np.rint(texels.sum(axis=1) / len(members) / 17), 0, 15).astype(np.int64)
            for c, shift in enumerate((60, 52, 44) if sub == 0 else (56, 48, 40)):
                word |= base[:, c].astype(np.uint64) << np.uint64(shift)
            base = base * 17
            # (blocks, table, option): the modifier.
            offsets = _MODIFIERS[:, _LARGE][None, :, :] * _SIGN[None, None, :]
            # (blocks, member, table, option, channel)
            shown = np.clip(base[:, None, None, None, :] + offsets[:, None, :, :, None], 0, 255)
            errors = ((shown - texels[:, :, None, None, :]) ** 2).sum(axis=4)
            found = errors.argmin(axis=3)
            totals = np.take_along_axis(errors, found[:, :, :, None], axis=3)[..., 0].sum(axis=1)
            table = totals.argmin(axis=1)
            error += np.take_along_axis(totals, table[:, None], axis=1)[:, 0]
            chosen = np.take_along_axis(found, table[:, None, None], axis=2)[:, :, 0]
            bits = np.zeros(len(rgb), dtype=np.uint64)
            for at, i in enumerate(members):
                option = chosen[:, at]
                bits |= (_LARGE[option].astype(np.uint64) << np.uint64(i)) | (
                    (_SIGN[option] < 0).astype(np.uint64) << np.uint64(i + 16))
            word |= (table.astype(np.uint64) << np.uint64(37 if sub == 0 else 34)) | bits
        if best_word is None:
            best_error, best_word = error, word
        else:
            better = error < best_error
            best_word = np.where(better, word, best_word)
            best_error = np.where(better, error, best_error)
    return best_word


def encode(pixels, width: int, height: int, alpha: bool) -> bytes:
    """RGBA texels (an image, or a sequence of tuples, rows top first) as an ETC1 texture, or
    ETC1A4 with each alpha in 4 bits."""
    if isinstance(pixels, Image.Image):
        rows = np.asarray(pixels.convert("RGBA"), dtype=np.uint8)
    else:
        rows = np.asarray(pixels, dtype=np.uint8)
    blocks = _image_to_blocks(rows.reshape(height, width, 4), width, height)
    words = _encode_words(blocks[:, :, :3])
    if not alpha:
        return words.astype("<u8").tobytes()
    levels = ((blocks[:, :, 3].astype(np.uint64) + np.uint64(8)) // np.uint64(17)) << (_I * np.uint64(4))
    alphas = np.bitwise_or.reduce(levels, axis=1)
    return np.stack([alphas, words], axis=1).astype("<u8").tobytes()
