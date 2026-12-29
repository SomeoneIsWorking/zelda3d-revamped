"""Update a package to a newer one the way a player does: from the title picker's options.

`local` builds two packages that take a test key alone, serves the newer one on this machine as GitHub
would (self-update's tools/local_release.py), starts the older one in a headless Gamescope and presses
Update; `live` starts a downloaded earlier release and takes the one that is public now. Both wait for the
newer version to run in the older one's place, and refuse a file of the player's that changed. The
Windows package runs under Wine, with the player's data in the folder the update replaces files of. On a Mac
`by_hand` makes and serves the two packages, and whoever is there presses Update.
"""

from __future__ import annotations

import dataclasses
import hashlib
import json
import os
import shlex
import shutil
import subprocess
import sys
import zipfile
from collections.abc import Iterator
from contextlib import contextmanager
from pathlib import Path

from z3dmods import config, input_test, package, package_mac, package_windows, sources
from z3dmods.app_keys import AppKeys
from z3dmods.config import Config

OLD, NEW = "1.0.0", "1.1.0"
PRODUCT = config.PRODUCT
REPOSITORY = f"SomeoneIsWorking/{PRODUCT}"
# What the signed list calls each system, and its package.
PACKAGES = {"linux": ("linux-x86_64", package.APPIMAGE), "windows": ("windows-x86_64", package_windows.ZIP),
            "macos": ("macos-arm64", package_mac.ZIP)}
KEY = "working"
NOTES = """**A version to try the updater with.**

- The app can now update itself: Options, System, Updates.
- The previous version is kept until the new one has started.

## Downloads

Not shown in the app.
"""
# A folder and a file name with letters outside the Western code page, and a mode of its own.
FOLDER = "Gry ż"
MODE = 0o750
UPDATE_SECONDS = 300
START_SECONDS = 180


def _root(cfg: Config) -> Path:
    return cfg.repo / "build" / "package-test"


def _tool(cfg: Config) -> list[str]:
    return [sys.executable, str(sources.folder(cfg, "self-update") / "tools" / "local_release.py")]


def _built(cfg: Config, system: str, version: str, key: str, keep: bool) -> Path:
    test = dataclasses.replace(cfg, test_release=config.TestRelease(version, key))
    windows, mac = system == "windows", system == "macos"
    folder = (package_windows if windows else package_mac if mac else package).folder(test)
    made = folder.with_name(PACKAGES[system][1])
    if keep and made.exists():
        return made
    if windows:
        return package_windows.build(test, folder)
    if mac:
        folder.parent.mkdir(parents=True, exist_ok=True)
        return package_mac.build(test, folder)
    return package.appimage(test, package.build(test, folder))


@contextmanager
def _served(cfg: Config, system: str, new: Path) -> Iterator[str]:
    """The address of a server that has `new` as its newest release."""
    notes = _root(cfg) / "notes.md"
    notes.write_text(NOTES)
    server = subprocess.Popen(
        [*_tool(cfg), "serve", str(_root(cfg) / "keys"), "--key", KEY, "--repository", REPOSITORY, "--product", PRODUCT,
         "--version", NEW, "--notes", str(notes), f"{PACKAGES[system][0]}={new}"], stdout=subprocess.PIPE, text=True)
    try:
        assert server.stdout
        yield server.stdout.readline().strip()
    finally:
        server.kill()
        server.wait()


def _install(system: str, made: Path, folder: Path) -> Path:
    """The program a player would start."""
    folder.mkdir(parents=True)
    if system == "linux":
        program = folder / "Zelda ż.AppImage"
        shutil.copyfile(made, program)
        program.chmod(MODE)
        return program
    with zipfile.ZipFile(made) as archive:
        archive.extractall(folder)
    return folder / PRODUCT / f"{PRODUCT}.exe"


def _player_files(cfg: Config, user: Path) -> dict[Path, str]:
    """The player's data as an earlier version left it, with stand-ins for a save and an option file; each
    file's hash."""
    files = {config.FOLDERS: json.dumps({"roms": str(cfg.rom_folder()), "mods": str(user / "mods")}),
             "window.json": '{"fullscreen": true}\n', "options/oot3d.json": "{}\n",
             "mods/a mod ż.zip": "not one of the package's\n", "Azahar/sdmc/save00.bin": "a save\n"}
    for name, text in files.items():
        (user / name).parent.mkdir(parents=True, exist_ok=True)
        (user / name).write_text(text)
    return _hashes(user, [user / name for name in files])


def _hashes(user: Path, files: list[Path]) -> dict[Path, str]:
    return {file.relative_to(user): hashlib.sha256(_player_part(file)).hexdigest() for file in files}


def _player_part(file: Path) -> bytes:
    """What of the file is the player's: the app adds the dumps it found to the folders they chose."""
    data = file.read_bytes()
    if file.name != config.FOLDERS:
        return data
    return json.dumps({key: value for key, value in json.loads(data).items() if key != "found"}, sort_keys=True).encode()


def _wine(out: Path, program: Path) -> tuple[list[str], dict[str, str]]:
    """The command and environment of a program under Wine whose next version is a process of its own: the
    script ends with the last of them. The prefix is the run's own."""
    log = out / "app.log"
    script = out / "start.sh"
    script.write_text(f"""#!/bin/bash
: > {shlex.quote(str(log))}
tail -n +1 -F {shlex.quote(str(log))} & shown=$!
wine {shlex.quote(str(program))}
wineserver -w
kill $shown
""")
    script.chmod(0o755)
    home = out / "home"
    home.mkdir(parents=True)
    return [str(script)], {"WINEPREFIX": str(out / "prefix"), "HOME": str(home), "WINEDEBUG": "-all",
                           "WINEDLLOVERRIDES": "winemenubuilder.exe=d;mscoree=d;mshtml=d",
                           "LUCENT_LOG_FILE": f"Z:{log}"}


def _update(cfg: Config, system: str, made: Path, versions: tuple[str, str], api: str) -> Path:
    """Runs the package `made` and updates it from the first of `versions` to the second; the program."""
    old, new = versions
    out = cfg.repo / "scratch" / "input-test" / f"update-{system}"
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    program = _install(system, made, out / FOLDER)
    if system == "windows":
        user = program.parent / "user"
        args, env = _wine(out, program)
        started = "bash"
    else:
        user = out / "user"
        args, env, started = [str(program)], {config.APP_DATA_ENV: str(user)}, PRODUCT
    if api:
        env[config.UPDATE_API_ENV] = api
    before = _player_files(cfg, user)
    with input_test.Session(out, args, AppKeys(cfg), env, program=started) as session:
        def step(way: str) -> None:
            session.key("menu", way)

        def updates(shot: str) -> None:
            session.expect("picker: on", START_SECONDS)
            session.wait(3)
            session.shot(shot)
            session.key("menu", "x")
            input_test.option_category(session, "updates", step)
            session.wait(0.3)
            session.key("menu", "a")
            session.expect("options: page Updates")

        session.expect(f"version {old}", START_SECONDS)
        updates("picker-old")
        session.expect(f"options: update: Version {new} is out", 60)
        session.wait(1)
        session.shot("offered")
        session.key("menu", "a")
        session.expect("options: closed for the new version", UPDATE_SECONDS)
        session.expect(f"version {new}", START_SECONDS)
        updates("picker-new")
        session.wait(1)
        session.key("menu", "a")
        session.expect("the newest", 60)
        session.wait(1)
        session.shot("updated")
        session.key("menu", "down")
        session.key("menu", "a")
        session.expect("options: update_check = Off")
    after = _hashes(user, [user / name for name in before])
    if after != before:
        raise RuntimeError(f"the update changed the player's {[str(n) for n in before if after[n] != before[n]]}")
    if json.loads((user / "updates.json").read_text()) != {"automatic": False}:
        raise RuntimeError(f"{user / 'updates.json'} does not keep the choice")
    # On Windows the version that made way still held the lock when the new one tidied up: the next start removes it.
    left = [str(p) for p in program.parent.glob(".*.update") if system == "linux" or [each.name for each in p.iterdir()] != ["lock"]]
    if left:
        raise RuntimeError(f"the update left {left}")
    if system == "linux" and program.stat().st_mode & 0o777 != MODE:
        raise RuntimeError(f"{program} has another mode")
    return program


def _refuse_other(system: str, program: Path, made: Path) -> None:
    """Refuses an updated program whose files are not the package `made`'s."""
    if system == "linux":
        same = program.read_bytes() == made.read_bytes()
    else:
        with zipfile.ZipFile(made) as archive:
            same = all((program.parents[1] / name).read_bytes() == archive.read(name)
                       for name in archive.namelist() if not name.endswith("/"))
    if not same:
        raise RuntimeError(f"{program} is not {made}'s")


def _pair(cfg: Config, system: str, keep: bool) -> tuple[Path, Path]:
    """The older and the newer package, both taking the test key alone."""
    if shutil.which(os.environ.get("MINISIGN") or "minisign") is None:
        raise RuntimeError("minisign is missing: sudo dnf install minisign (Fedora), sudo apt install minisign (Debian/Ubuntu)")
    key = subprocess.run([*_tool(cfg), "key", str(_root(cfg) / "keys"), KEY], check=True, capture_output=True, text=True).stdout.strip()
    return _built(cfg, system, OLD, key, keep), _built(cfg, system, NEW, key, keep)


def by_hand(cfg: Config, system: str, keep: bool) -> Path:
    """Unpacks the older package beside a user folder of its own and serves the newer one until Enter; the app."""
    cfg.rom_folder()  # Asked before the builds: without the dumps' folder there is nothing to start.
    old, new = _pair(cfg, system, keep)
    out = cfg.repo / "scratch" / "input-test" / f"update-{system}"
    if out.exists():
        shutil.rmtree(out)
    place = out / FOLDER
    place.mkdir(parents=True)
    # ditto, as Finder unpacks: zipfile keeps neither links nor modes.
    subprocess.run(["ditto", "-x", "-k", str(old), str(place)], check=True)
    program = place / package_mac.folder(cfg).name
    user = out / "user"
    before = _player_files(cfg, user)
    with _served(cfg, system, new) as api:
        print(f"start env {config.APP_DATA_ENV}={shlex.quote(str(user))} {config.UPDATE_API_ENV}={api} "
              f"{shlex.quote(str(program / 'Contents' / 'MacOS' / PRODUCT))}, "
              f"update {OLD} to {NEW} from Options, System, Updates, close it, then press Enter here", flush=True)
        sys.stdin.readline()
    after = _hashes(user, [user / name for name in before])
    if after != before:
        raise RuntimeError(f"the update changed the player's {[str(n) for n in before if after[n] != before[n]]}")
    if (program / "Contents" / "MacOS" / PRODUCT).read_bytes() != (
            new.with_name(program.name) / "Contents" / "MacOS" / PRODUCT).read_bytes():
        raise RuntimeError(f"{program} is not version {NEW}")
    return program


def local(cfg: Config, system: str, keep: bool) -> Path:
    if system == "macos":
        return by_hand(cfg, system, keep)
    old, new = _pair(cfg, system, keep)
    with _served(cfg, system, new) as api:
        program = _update(cfg, system, old, (OLD, NEW), api)
    _refuse_other(system, program, new)
    return program


def live(cfg: Config, system: str, old: Path, version: str) -> Path:
    """Updates the downloaded package `old` to the public release `version`."""
    if system == "macos":
        raise SystemExit("on a Mac the update to the public release is tried by hand")
    return _update(cfg, system, old, ("", version), "")
