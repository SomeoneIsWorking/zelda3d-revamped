"""The z3d package installed on another machine (`ssh <host>`) for the player: Games/z3d in its home
folder is the package (package.py) with the player's data in `user/` inside it. The host's own
files serve it: the dumps in ROM/3DS of its home folder, the player's mod downloads in
`user/mods`; its picker sets each game up from them. What is in `user/` stays, and is copied
aside first. A menu and a Desktop entry open the title picker; openSU, which finds the
folder itself, names the game by the menu one.
"""

from __future__ import annotations

import json
import re
import shlex
import subprocess
import time
from pathlib import Path

from z3dmods import app, config, package, play, shortcut
from z3dmods.config import Config

FOLDER = "Games/z3d"
BACKUPS = "Games/z3d-backups"
ROMS = "ROM/3DS"
SAVES = app.COPIED
# What a backup leaves out of user/: the sets and the mod downloads, which setup makes again, and the cache of the
# setup before the app's own.
DERIVED = ("user/Azahar/load", "user/mods", "user/Azahar/shaders", "user/Azahar/log", "user/cache")
KEPT_BACKUPS = 5
FORMER_PROGRAM = "z3d"


def _ssh(host: str, command: str) -> str:
    return subprocess.run(["ssh", host, command], capture_output=True, text=True, check=True).stdout.strip()


def _rsync(sources: list[Path | str], host: str, target: Path, *flags: str) -> None:
    subprocess.run(["rsync", "-a", *flags, *map(str, sources), f"{host}:{shlex.quote(str(target))}"], check=True)


def _refuse_running(host: str, root: Path) -> None:
    """A copy the player has open is never replaced under them."""
    # The host's own shell names the program too, so each process's file is compared, not its words.
    running = _ssh(host, f"for exe in /proc/[0-9]*/exe; do [ \"$exe\" -ef {shlex.quote(str(root / config.PRODUCT))} ] "
                         "&& echo \"$exe\"; done; true")
    if running:
        raise RuntimeError(f"{host}: the installed app is running; install it once it is closed")


def install(cfg: Config, host: str) -> list[Path]:
    """Builds the package, copies it to `host` and returns the entries written there."""
    home = Path(_ssh(host, "echo $HOME"))
    root = home / FOLDER
    user = root / "user"
    built = package.build(cfg, package.folder(cfg))
    _refuse_running(host, root)
    backup = home / BACKUPS / f"user-{time.strftime('%Y%m%d-%H%M%S')}.tar"
    applications = home / ".local/share/applications"
    icons = home / ".local/share/icons/hicolor/scalable/apps"
    excluded = " ".join(f"--exclude={shlex.quote(name)}" for name in DERIVED)
    _ssh(host, f"mkdir -p {shlex.quote(str(user / 'Azahar'))} {shlex.quote(str(backup.parent))} "
               f"{shlex.quote(str(applications))} {shlex.quote(str(icons))} && "
               f"tar -C {shlex.quote(str(root))} {excluded} -cf {shlex.quote(str(backup))} user")
    # Only this tool's names, which sort by their time.
    backups = _ssh(host, f"ls {shlex.quote(str(backup.parent))}").split("\n")
    old = sorted(name for name in backups if re.fullmatch(r"user-\d{8}-\d{6}\.tar", name))[:-KEPT_BACKUPS]
    if old:
        _ssh(host, " ".join(["rm", "--", *(shlex.quote(str(backup.parent / name)) for name in old)]))
    _rsync([f"{built}/"], host, root, "--delete", "--exclude=/user")
    # openSU's games-folder scan starts the program named like its folder, and keeps the player's history by that path.
    _ssh(host, f"ln -s {shlex.quote(config.PRODUCT)} {shlex.quote(str(root / FORMER_PROGRAM))}")
    present = _ssh(host, f"ls {shlex.quote(str(user / 'Azahar'))} {shlex.quote(str(user))}").split()
    saves = cfg.app_data / "Azahar"
    for name in SAVES:
        if name not in present and (saves / name).exists():
            _rsync([saves / name], host, user / "Azahar")
    staging = cfg.repo / "build" / "host-install" / host
    staging.mkdir(parents=True, exist_ok=True)
    if config.FOLDERS not in present:
        folders = staging / config.FOLDERS
        folders.write_text(json.dumps({"roms": str(home / ROMS)}, indent=2) + "\n")
        _rsync([folders], host, user / folders.name)
    entry = staging / f"{play.DESKTOP_ID}.desktop"
    entry.write_text(shortcut.desktop_entry(shlex.quote(str(root / config.PRODUCT)), root))
    entry.chmod(0o755)
    _rsync([built / shortcut.ICON], host, icons / shortcut.ICON)
    # The entries from before the rename.
    _ssh(host, " ".join(["rm -f", *(shlex.quote(str(folder / old)) for folder in (applications, home / "Desktop")
                                    for old in shortcut.RETIRED)]))
    written = [applications / entry.name, home / "Desktop" / entry.name]
    for path in written:
        _rsync([entry], host, path)
    return [*written, backup]
