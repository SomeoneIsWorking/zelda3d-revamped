"""Where each address of one build of a game's code is in another build of the same source.

Code: the words, with what a move changes masked out (branch targets, words that are addresses),
are aligned by runs that occur once in each build and grown word by word. Data and .bss: the
literals and pointers that aligned words hold say where each address went; two votes that disagree
make it ambiguous.
"""
from __future__ import annotations

import bisect
import collections
from dataclasses import dataclass, field

import numpy as np

BASE = 0x00100000
RUN = 6


@dataclass
class Layout:
    code: bytes
    end: int  # past .bss
    text_end: int

    def __post_init__(self) -> None:
        self.words = np.frombuffer(self.code[:len(self.code) & ~3], dtype="<u4")
        w = self.words
        op = w & 0x0E000000
        branch = (op == 0x0A000000) & ((w >> 28) != 0xF)
        pointer = (w >= BASE) & (w < self.end)
        self.masked = np.where(branch, w & 0xFF000000, w).astype(np.uint64)
        self.masked[pointer] = 1 << 32
        self.branch, self.pointer = branch, pointer
        # past .text nothing is an instruction
        first = (self.text_end - BASE) // 4
        self.masked[first:] = np.where(pointer[first:], np.uint64(1 << 32), w[first:].astype(np.uint64))
        self.branch[first:] = False

    def target(self, index: int) -> int:
        offset = int(self.words[index] & 0xFFFFFF)
        offset -= (offset & 0x800000) << 1
        return BASE + 4 * (index + 2 + offset)


@dataclass
class Mapping:
    old: Layout
    new: Layout
    to: np.ndarray  # index of each old word in new, or -1
    calls: dict[int, collections.Counter] = field(default_factory=dict)
    pointers: dict[int, collections.Counter] = field(default_factory=dict)

    def __post_init__(self) -> None:
        for i in np.flatnonzero(self.to >= 0):
            j = self.to[i]
            if self.old.branch[i] and self.new.branch[j]:
                votes, target, went = self.calls, self.old.target(int(i)), self.new.target(int(j))
            elif self.old.pointer[i] and self.new.pointer[j]:
                votes, target, went = self.pointers, int(self.old.words[i]), int(self.new.words[j])
            else:
                continue
            votes.setdefault(target, collections.Counter())[went] += 1
        self._known = sorted(self.pointers)

    def place(self, old: int) -> int | None:
        index = (old - BASE) // 4
        word = int(self.to[index]) if 0 <= index < len(self.to) else -1
        return BASE + 4 * word + (old & 3) if word >= 0 else None

    def address(self, old: int) -> tuple[int | None, str]:
        """The new address and how it is known."""
        if old < self.old.text_end:
            place = self.place(old)
            if place is None:
                return None, "unmatched"
            calls = self.calls.get(old, collections.Counter())
            # A word of data that happens to be an address keeps its value: no reference.
            pointers = {n: c for n, c in self.pointers.get(old, {}).items() if n != old or n == place}
            against = {hex(n): c for n, c in [*calls.items(), *pointers.items()] if n != place}
            if against:
                return None, f"ambiguous: place {place:X}, references {against}"
            return place, f"place, {calls[place]} calls, {pointers.get(place, 0)} pointers"
        votes = self.pointers.get(old)
        if votes:
            best, count = votes.most_common(1)[0]
            if count * 10 >= sum(votes.values()) * 9:
                return best, f"{count} of {sum(votes.values())} pointers"
            return None, f"ambiguous {({hex(n): c for n, c in votes.items()})}"
        if (place := self.place(old)) is not None and old < BASE + len(self.old.code):
            return place, "place"
        at = bisect.bisect(self._known, old)
        around = [self._shift(k) for k in (*self._known[max(at - 2, 0):at], *self._known[at:at + 2])]
        if len(set(around)) == 1:
            return old + around[0], f"moved by {around[0]:+d} with the {len(around)} known about it"
        return None, f"unmatched, moves about it {around}"

    def _shift(self, old: int) -> int:
        return self.pointers[old].most_common(1)[0][0] - old


def _runs(masked: np.ndarray, start: int, stop: int) -> dict[int, int]:
    """Hash of RUN words -> index, for the runs that occur once."""
    m = masked[start:stop]
    h = np.zeros(len(m) - RUN + 1, dtype=np.uint64)
    with np.errstate(over="ignore"):
        for k in range(RUN):
            h = h * np.uint64(0x9E3779B97F4A7C15) + m[k:len(m) - RUN + 1 + k] + np.uint64(k + 1)
            h ^= h >> np.uint64(29)
    values, index, counts = np.unique(h, return_index=True, return_counts=True)
    return {int(v): start + int(i) for v, i, c in zip(values, index, counts) if c == 1}


def align(old: Layout, new: Layout, parts: list[tuple[int, int, int, int]]) -> np.ndarray:
    to = np.full(len(old.words), -1, dtype=np.int64)
    taken = np.full(len(new.words), -1, dtype=np.int64)
    a, b = old.masked, new.masked
    for old_start, old_stop, new_start, new_stop in parts:
        s = [(x - BASE) // 4 for x in (old_start, old_stop, new_start, new_stop)]
        left, right = _runs(a, s[0], s[1]), _runs(b, s[2], s[3])
        seeds = sorted((i, right[h]) for h, i in left.items() if h in right)
        # Grow each seed; the longest runs first take their words.
        runs = {}
        last = None
        for i, j in seeds:
            if last and i < last[1] and j - i == last[2]:
                continue
            lo, hi = 0, RUN
            while i + lo > s[0] and j + lo > s[2] and a[i + lo - 1] == b[j + lo - 1]:
                lo -= 1
            while i + hi < s[1] and j + hi < s[3] and a[i + hi] == b[j + hi]:
                hi += 1
            runs[(i + lo, j + lo)] = hi - lo
            last = (i + lo, i + hi, j - i)
        for (i, j), n in sorted(runs.items(), key=lambda r: -r[1]):
            free = (to[i:i + n] < 0) & (taken[j:j + n] < 0)
            to[i:i + n][free] = np.arange(j, j + n)[free]
            taken[j:j + n][free] = np.arange(i, i + n)[free]
        # A short stretch changed in place between two runs with one shift: its words keep their place.
        index = s[0]
        while index < s[1]:
            if to[index] >= 0:
                index += 1
                continue
            stop = index
            while stop < s[1] and to[stop] < 0:
                stop += 1
            if index > s[0] and stop < s[1] and to[stop] - to[index - 1] == stop - index + 1:
                j = to[index - 1] + 1
                gap = np.arange(j, j + stop - index)
                if (taken[gap] < 0).all():
                    to[index:stop], taken[gap] = gap, np.arange(index, stop)
            index = stop
    return to


def build(old: Layout, new: Layout, parts: list[tuple[int, int, int, int]]) -> Mapping:
    return Mapping(old, new, align(old, new, parts))
