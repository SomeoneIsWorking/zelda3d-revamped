"""Runs a packaged or installed app for a while on a copy of its data, silent and off the desktop.

The one way to try such a copy by script, on this machine or on another one's checkout."""

from __future__ import annotations

import shutil
import subprocess
from pathlib import Path

from z3dmods import app_keys, config
from z3dmods.config import Config
from z3dmods.input_test import Session

# The log's end is kept in sight this often, so that an app that ended early stops the run.
STEP = 10.0


def run(cfg: Config, program: Path, words: list[str], data: Path | None, seconds: float, out: Path) -> Path:
    """`data` is the app's user folder, copied: the run never writes the player's own."""
    if out.exists():
        shutil.rmtree(out)
    user = out / "user"
    user.parent.mkdir(parents=True)
    if data:
        subprocess.run(["cp", "-a", "--reflink=auto", str(data), str(user)], check=True)
    else:
        user.mkdir()
    program = program.resolve()
    with Session(out, [str(program), *words], app_keys.AppKeys(cfg), {config.APP_DATA_ENV: str(user)},
                 program=config.PRODUCT if program.suffix == ".AppImage" else program.name) as session:
        left = seconds
        while left > 0:
            session.wait(min(STEP, left))
            left -= STEP
        session.shot("end")
    return out
