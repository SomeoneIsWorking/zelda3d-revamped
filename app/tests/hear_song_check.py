"""Checks the app's song recogniser (app/src/song_ear.hpp) on made sounds: both games' songs hummed, whistled and
played in any key, tempo and closeness of pitch, and speech, noise and other tunes, which must match nothing.

    uv run --frozen python app/tests/hear_song_check.py [--each N]

Builds app/tests/hear_song.cpp with c++; speech needs espeak-ng and ffmpeg. The sounds are the same each run. Fails
when a kind of sound falls below its share of songs heard, or more is heard where nothing should be."""

from __future__ import annotations

import argparse
import random
import subprocess
import sys
import tempfile
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

APP = Path(__file__).resolve().parents[1]
RATE = 48000
THREADS = 4
# The ocarina's notes in semitones from the lowest, and each game's songs by their numbers (gOcarinaSongButtons).
STEPS = (0, 3, 7, 9, 12)
SONGS = {
    "oot3d": ("043232", "10102121", "01223", "010210", "3220321", "424234", "123123", "432432", "342342", "214214",
              "201201", "014014"),
    "mm3d": ("4343021", "02302320", "3432132", "2321243", "210124", "123123", "201201", "321321", "432432", "134134",
             "014014", "102102", "220011", "023023"),
}
# How far a singer's notes are from true, in semitones, and the least share of songs then heard.
VOICES = {"hum": ((0.0, 0.95), (0.3, 0.85), (0.5, 0.65)), "whistle": ((0.0, 0.9), (0.3, 0.8), (0.5, 0.65)),
          "instrument": ((0.0, 1.0),)}
LOWEST = {"hum": (43, 62), "whistle": (80, 96), "instrument": (55, 80)}
PARTIALS = {"hum": (0.5, 0.3, 0.18, 0.1, 0.06, 0.04), "whistle": (1.0, 0.02),
            "instrument": (0.3, 0.5, 0.35, 0.25, 0.15, 0.1)}
MOST_WRONG = 0.015
# The Song of Storms as a player whistled it on a Mac, phrase by phrase, by the app's log: each note's pitch and
# length in hundredths of a second. The middle note is hurried past, half way up instead of three semitones up.
STORMS = "014014"
WHISTLED = (((79.8, 5), (86.5, 5), (90.4, 29)), ((80.2, 5), (84.8, 9), (90.4, 29)),
            ((79.0, 5), (85.8, 6), (89.4, 19), (90.5, 19)), ((80.3, 8), (85.8, 8), (90.7, 36)),
            ((79.9, 9), (86.3, 8), (90.3, 39)), ((80.2, 11), (86.0, 8), (90.8, 44)), ((80.4, 9), (86.0, 10), (91.2, 45)))
LEAST_WHISTLED = 0.65
MOST_FALSE_PER_MINUTE = 0.15


def sung(steps: list[int], voice: str, off: float, rng: random.Random) -> np.ndarray:
    """The steps as a player's voice or instrument gives them: glides, vibrato, drift, breaths, uneven time."""
    legato = rng.random() < 0.5
    tempo, key, width = rng.uniform(0.18, 0.5), rng.uniform(*LOWEST[voice]), rng.uniform(0.93, 1.07)
    pitches, loudness = [], []
    before = None
    for place, step in enumerate(steps):
        last = place == len(steps) - 1
        pitch = key + step * width + rng.gauss(0, off)
        count = int(tempo * rng.uniform(0.8, 1.25) * (1.6 if last else 1) * RATE)
        curve = np.full(count, pitch)
        if voice != "instrument":
            at = np.arange(count) / RATE
            curve += rng.uniform(0, 0.3) * np.sin(2 * np.pi * rng.uniform(4.5, 6.5) * at + rng.uniform(0, 6))
            curve += np.linspace(0, rng.gauss(0, 0.2), count)
            glide = min(int(rng.uniform(0.03, 0.2) * RATE), count // 2)
            start = before if before is not None and legato else pitch - rng.uniform(0, 2)
            curve[:glide] = start + (curve[:glide] - start) * (0.5 - 0.5 * np.cos(np.linspace(0, np.pi, glide)))
        envelope = np.ones(count)
        if not legato or before is None or steps[place - 1] == step:
            attack = RATE // 50
            envelope[:attack] = np.linspace(0, 1, attack)
        if not legato or last or steps[place + 1] == step:
            release, gap = RATE // 20, int(rng.uniform(0.03, 0.12) * RATE)
            envelope[-release:] = np.linspace(1, 0, release)
            envelope = np.concatenate([envelope, np.zeros(gap)])
            curve = np.concatenate([curve, np.full(gap, curve[-1])])
        pitches.append(curve)
        loudness.append(envelope)
        before = pitch
    phase = 2 * np.pi * np.cumsum(440 * 2 ** ((np.concatenate(pitches) - 69) / 12)) / RATE
    tone = sum(share * np.sin((number + 1) * phase + number) for number, share in enumerate(PARTIALS[voice]))
    return in_room(tone * np.concatenate(loudness) * 0.15, rng)


def whistled(phrases: tuple[tuple[tuple[float, int], ...], ...], slide: float, rest: float) -> np.ndarray:
    """Phrases of notes made sound again, `slide` seconds from note to note and `rest` after a phrase."""
    pitches, loudness = [], []
    for phrase in phrases:
        before = phrase[0][0]
        for pitch, hundredths in phrase:
            glide = np.linspace(before, pitch, int(slide * RATE) if pitch != before else 0)
            pitches += [glide, np.full(hundredths * RATE // 100, pitch)]
            before = pitch
        sounding = sum(map(len, pitches)) - sum(map(len, loudness))
        pitches.append(np.full(int(rest * RATE), before))
        loudness += [np.ones(sounding), np.zeros(int(rest * RATE))]
    phase = 2 * np.pi * np.cumsum(440 * 2 ** ((np.concatenate(pitches) - 69) / 12)) / RATE
    soft = np.convolve(np.concatenate(loudness), np.ones(RATE // 100) / (RATE // 100), "same")
    return in_room(np.sin(phase) * soft * 0.15, random.Random(len(phase)))


def in_room(sound: np.ndarray, rng: random.Random) -> np.ndarray:
    sound = np.concatenate([np.zeros(RATE // 3), sound, np.zeros(RATE * 9 // 10)])
    hiss = np.random.default_rng(rng.randrange(1 << 30)).standard_normal(len(sound))
    return (sound + hiss * 0.008).astype(np.float32)


def others(rng: random.Random) -> dict[str, list[np.ndarray]]:
    """Sounds with no song in them."""
    words = (APP.parent / "README.md").read_text().split()
    speech = []
    for number, voice in enumerate(("en-us", "en-gb", "fr", "de", "tr", "es") * 2):
        text = " ".join("".join(c for c in word if c.isalnum()) for word in words[number * 70:number * 70 + 140])
        wav = subprocess.run(["espeak-ng", "-v", voice, "-p", str(20 + number * 6), "-s", str(120 + number * 8),
                              "--stdout", text], check=True, capture_output=True).stdout
        raw = subprocess.run(["ffmpeg", "-v", "error", "-i", "-", "-ar", str(RATE), "-ac", "1", "-f", "f32le", "-"],
                             input=wav, check=True, capture_output=True).stdout
        speech.append(np.frombuffer(raw, np.float32)[:RATE * 40])
    tunes, ocarina = [], []
    for number in range(24):
        step, steps = 0, []
        for _ in range(100):
            step = max(-7, min(12, step + rng.choice((-7, -5, -4, -3, -2, -2, -1, 1, 2, 2, 3, 4, 5, 7))))
            steps.append(step)
        tunes.append(sung(steps, tuple(VOICES)[number % 3], 0.3, rng))
    for number in range(12):
        ocarina.append(sung([rng.choice(STEPS) for _ in range(100)], tuple(VOICES)[number % 3], 0.2, rng))
    hiss = np.random.default_rng(1).standard_normal(RATE * 40) * 0.1
    return {"speech": speech, "tunes": tunes, "tunes on the ocarina's notes": ocarina,
            "noise": [hiss.astype(np.float32)]}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--each", type=int, default=6, help="tries of each song by each kind of singer")
    each = parser.parse_args().each
    with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(THREADS) as pool:
        program = Path(folder) / "hear_song"
        sources = [APP / "tests/hear_song.cpp", *(APP / f"src/{name}.cpp" for name in
                                                  ("song_ear", "note_finder", "pitch_tracker"))]
        subprocess.run(["c++", "-std=c++20", "-O2", "-Wall", "-Wextra", *map(str, sources), "-o", str(program)],
                       check=True)

        def heard(sound: np.ndarray, game: str) -> list[str]:
            lines = subprocess.run([program, *SONGS[game]], input=sound.tobytes(), check=True,
                                   capture_output=True).stdout.decode().splitlines()
            return [line.split()[1] for line in lines]

        def attempt(game: str, voice: str, off: float, song: str, number: int) -> str:
            rng = random.Random(f"{voice} {off} {song} {number}")
            songs = heard(sung([STEPS[int(note)] for note in song], voice, off, rng), game)
            return "right" if songs == [song] else "wrong" if songs else "missed"

        failed = False
        for game, songs in SONGS.items():
            for voice, singers in VOICES.items():
                for off, least in singers:
                    tries = [pool.submit(attempt, game, voice, off, song, number)
                             for song in songs for number in range(each)]
                    counts = Counter(one.result() for one in tries)
                    bad = counts["right"] < least * len(tries) or counts["wrong"] > max(1, MOST_WRONG * len(tries))
                    failed |= bad
                    print(f"{game} {voice}, {off} off: {counts['right']} of {len(tries)} heard, {counts['wrong']} "
                          f"wrong{'  FAIL' if bad else ''}", flush=True)
        tries = [whistled(WHISTLED[first:first + 2], slide, rest) for first in range(len(WHISTLED) - 1)
                 for slide in (0.02, 0.04, 0.07) for rest in (0.06, 0.12, 0.25)]
        songs = list(pool.map(lambda sound: heard(sound, "oot3d"), tries))
        right = songs.count([STORMS])
        bad = right < LEAST_WHISTLED * len(tries) or any(one not in ([], [STORMS]) for one in songs)
        failed |= bad
        print(f"oot3d, Storms as whistled on a Mac: {right} of {len(tries)} heard{'  FAIL' if bad else ''}", flush=True)
        for kind, sounds in others(random.Random(5)).items():
            for game in SONGS:
                minutes = sum(map(len, sounds)) / RATE / 60
                count = sum(map(len, pool.map(lambda sound, game=game: heard(sound, game), sounds)))
                bad = count > max(1, MOST_FALSE_PER_MINUTE * minutes)
                failed |= bad
                print(f"{game} {kind}: {count} songs heard in {minutes:.1f} minutes{'  FAIL' if bad else ''}", flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
