"""Where a harness run's app runs and a set is built: this machine, or another over ssh (`--host`).

Each checkout (the main one or a worktree) gets its own mirror under agents/zelda3d-revamped/remote/<checkout
folder name> of the host's home folder, so checkouts working at once never run each other's build:
the app in bin/, the libraries it lacks in lib/, port-assets, the checkout's sources in src/ with
the mod downloads (one copy in agents/zelda3d-revamped/remote/downloads, linked into each), the
sets it installs from them in data/load, and the checkout's run folders at their paths relative to
the repo. The game's dump is the host's own ROM/3DS file of the same name, copied there when
missing. A set is installed there by this program run in src/, inside the host's distrobox where
local.json's build_boxes names one, with its data and settings in the mirror. The app talks the
harness protocol over ssh's stdin and stdout. The run folder comes back when the session ends and is
deleted there.

The host's queue may run several of our jobs at once, so the mirror has locks of its own, files in
scratch/locks here: an install waits for the runs that read the mirror and they for it, and two
runs with one folder go one after the other.
"""

from __future__ import annotations

import fcntl
import json
import shlex
import subprocess
from pathlib import Path
from typing import IO

from z3dmods import app, config
from z3dmods.config import Config
from z3dmods.install import GameSet

ROOT = f"agents/{config.PRODUCT}/remote"
# The mirrors from before the repository was renamed, and the main checkout's old folder name.
OLD_ROOT = "agents/z3d-mods/remote"
OLD_CHECKOUT = "z3d-mods"
# The mod downloads, the same for every checkout, sent once.
DOWNLOADS = "downloads"
# The mirror's checkout, and the data and settings folders its installs write in place of the player's.
SOURCES = "src"
DATA_HOME = "xdg-data"
CONFIG_HOME = "xdg-config"
APP_DATA = "app-data"
ROMS = "ROM/3DS"
# A shared host's queue for heavy work, where it has one: `turn.py <project> <command>`.
TURNS = "agents/turn.py"
LOCKS = Path("scratch") / "locks"
MIRROR_LOCK = "mirror"
# Libraries the host's system has: the ones ldd finds there are not copied.
SYSTEM_LIBRARIES = ("/lib64/", "/usr/lib64/", "/lib/", "/usr/lib/")


class LocalHost:
    def place(self, path: Path) -> Path:
        return path

    def prepare(self, cfg: Config, game: GameSet, user: Path, textures: bool | None) -> None:
        pass

    def start(self, args: list[str], env: dict[str, str], log: IO[bytes]) -> subprocess.Popen:
        return subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=log,
                                text=True, bufsize=1, env=env)

    def makedirs(self, path: Path) -> None:
        path.mkdir(parents=True, exist_ok=True)

    def push(self, path: Path) -> Path:
        return path

    def fetch(self, path: Path) -> None:
        pass

    def stop(self, process: subprocess.Popen) -> None:
        process.kill()

    def release(self) -> None:
        pass


class RemoteHost:
    def __init__(self, cfg: Config, name: str) -> None:
        self._cfg = cfg
        self._name = name
        self._home = Path(self._ssh("echo $HOME"))
        self._root = self._home / ROOT / cfg.repo.name
        self._downloads = self._home / ROOT / DOWNLOADS
        self._adopt_old_mirrors()
        self._pid: int | None = None
        self._locks: list[IO[bytes]] = []

    def _lock(self, name: str, how: int) -> None:
        """Waits for the lock and holds it until release() or this process ends."""
        folder = self._cfg.repo / LOCKS
        folder.mkdir(parents=True, exist_ok=True)
        file = (folder / f"{self._name}-{name}").open("ab")
        self._locks.append(file)
        try:
            fcntl.flock(file, how | fcntl.LOCK_NB)
        except BlockingIOError:
            print(f"{self._name}: waiting for another of our jobs ({name})", flush=True)
            fcntl.flock(file, how)

    def release(self) -> None:
        while self._locks:
            self._locks.pop().close()

    def _ssh(self, command: str) -> str:
        done = subprocess.run(["ssh", "-o", "BatchMode=yes", self._name, command], capture_output=True, text=True,
                              check=False)
        if done.returncode != 0:
            raise RuntimeError(f"{self._name}: {command}: {done.stderr.strip()}")
        return done.stdout.strip()

    def _adopt_old_mirrors(self) -> None:
        """Moves the mirrors made under the repository's old name to the new root, once, so the
        mod downloads and the installed sets are not sent and made again."""
        old, new = self._home / OLD_ROOT, self._home / ROOT
        old_main, main = new / OLD_CHECKOUT, new / config.PRODUCT
        q = shlex.quote
        self._ssh(f"if [ -d {q(str(old))} ] && [ ! -e {q(str(new))} ]; then "
                  f"mkdir -p {q(str(new.parent))} && mv {q(str(old))} {q(str(new))}; fi; "
                  f"if [ -d {q(str(old_main))} ] && [ ! -e {q(str(main))} ]; then mv {q(str(old_main))} {q(str(main))}; fi")

    def _send(self, source: Path, target: Path, *flags: str) -> None:
        """A folder's contents become the target's."""
        self._ssh(f"mkdir -p {shlex.quote(str(target.parent))}")
        sent = f"{source}/" if source.is_dir() else str(source)
        subprocess.run(["rsync", "-a", *flags, sent, f"{self._name}:{shlex.quote(str(target))}"], check=True)

    def place(self, path: Path) -> Path:
        cfg = self._cfg
        if path == cfg.app_binary:
            return self._root / "bin" / config.APP_FILE
        if path in cfg.roms.values():
            return self._home / ROMS / path.name
        if path.is_relative_to(cfg.port_assets):
            return self._root / "port-assets" / path.relative_to(cfg.port_assets)
        if path.is_relative_to(cfg.azahar_data):
            return self._root / "data" / path.relative_to(cfg.azahar_data)
        if path.is_relative_to(cfg.repo):
            return self._root / path.relative_to(cfg.repo)
        raise ValueError(f"{path} has no place on {self._name}")

    def prepare(self, cfg: Config, game: GameSet, user: Path, textures: bool | None) -> None:
        """Mirrors what the app reads; rsync sends only what changed since the last run."""
        self._lock(user.name, fcntl.LOCK_EX)
        self._lock(MIRROR_LOCK, fcntl.LOCK_SH)
        binary = app.binary(cfg)
        self._send(binary, self.place(binary))
        self._libraries(binary)
        self._send(cfg.port_assets, self.place(cfg.port_assets), "--delete", "--exclude=.git")
        load = cfg.azahar_data / "load"
        mods = self.place(load / "mods" / game.title_id)
        if self._ssh(f"test -d {shlex.quote(str(mods))} && echo yes || true") != "yes":
            raise RuntimeError(f"{self._name} has no {game.title_id} set: install it there first "
                               f"(z3dmods install <game> --host {self._name})")
        self._send_rom(cfg.rom(game.title_id))
        # The user folder as seeded here, its load/ a link to the mirror's.
        target = self.place(user)
        self._send(user, target, "--delete", "--exclude=/Azahar/load")
        self._ssh(f"ln -sfn {shlex.quote(str(self.place(load)))} {shlex.quote(str(target / 'Azahar' / 'load'))}")

    def _send_rom(self, rom: Path) -> None:
        if self._ssh(f"test -f {shlex.quote(str(self.place(rom)))} && echo yes || true") != "yes":
            self._send(rom, self.place(rom))

    def install(self, cfg: Config, games: list[str]) -> None:
        """Builds and installs the sets there from this checkout as it is, uncommitted changes too."""
        self._lock(MIRROR_LOCK, fcntl.LOCK_EX)
        sources = self._root / SOURCES
        # env-assets is a link in a worktree, which the .gitignore's folder rule does not match.
        self._send(cfg.repo, sources, "--delete", "--exclude=/env-assets", "--filter=:- .gitignore")
        self._send(cfg.mod_sources, self._downloads, "--delete")
        self._ssh(f"mkdir -p {shlex.quote(str(sources / 'env-assets'))} && "
                  f"ln -sfn {shlex.quote(str(self._downloads))} {shlex.quote(str(sources / 'env-assets' / 'downloads'))}")
        self._send(cfg.port_assets, self.place(cfg.port_assets), "--delete", "--exclude=.git")
        # The install asks the app for its keys.
        binary = app.binary(cfg)
        self._send(binary, self.place(binary))
        self._libraries(binary)
        roms = {}
        for title_id, rom in cfg.roms.items():
            self._send_rom(rom)
            roms[title_id] = str(self.place(rom))
        local = json.dumps({"roms": roms})
        self._ssh(f"printf %s {shlex.quote(local)} > {shlex.quote(str(sources / 'env-assets' / 'local.json'))}")
        data = self._root / DATA_HOME
        self._ssh(f"mkdir -p {shlex.quote(str(data))} {shlex.quote(str(self.place(cfg.azahar_data)))} && "
                  f"ln -sfn {shlex.quote(str(self.place(cfg.azahar_data)))} {shlex.quote(str(data / 'azahar-emu'))}")
        variables = {"XDG_DATA_HOME": str(data), "XDG_CONFIG_HOME": str(self._root / CONFIG_HOME),
                     config.APP_DATA_ENV: str(self._root / APP_DATA),
                     "PORT_ASSETS_DIR": str(self.place(cfg.port_assets)),
                     config.APP_BINARY_ENV: str(self.place(binary)), "LD_LIBRARY_PATH": str(self._root / "lib")}
        command = ["env", *(f"{key}={value}" for key, value in variables.items()),
                   "uv", "run", "--frozen", "z3dmods", "install", *games]
        box = cfg.build_boxes.get(self._name)
        if box is not None:
            command = ["distrobox", "enter", box, "--", *command]
        turns = self._home / TURNS
        if self._ssh(f"test -f {shlex.quote(str(turns))} && echo yes || true") == "yes":
            command = ["python3", str(turns), config.PRODUCT, "nice", *command]
        script = f"cd {shlex.quote(str(sources))} && {shlex.join(command)}"
        subprocess.run(["ssh", "-T", "-o", "BatchMode=yes", self._name, script], check=True)

    def _libraries(self, binary: Path) -> None:
        """Copies the app's libraries that the host lacks or that come from a build prefix here."""
        found = {}
        for line in subprocess.run(["ldd", str(binary)], capture_output=True, text=True, check=True).stdout.splitlines():
            name, _, rest = line.strip().partition(" => ")
            if rest.startswith("/"):
                found[name] = Path(rest.split(" (")[0])
        lib = self._root / "lib"
        remote = self.place(binary)
        missing = self._ssh(f"LD_LIBRARY_PATH={shlex.quote(str(lib))} ldd {shlex.quote(str(remote))} "
                            "| awk '/not found/ {print $1}'").split()
        wanted = {name for name, path in found.items() if not str(path).startswith(SYSTEM_LIBRARIES)}
        wanted |= set(missing)
        unknown = wanted - found.keys()
        if unknown:
            raise RuntimeError(f"{self._name} lacks {sorted(unknown)}, which ldd does not find here either")
        for name in sorted(wanted):
            self._send(found[name].resolve(), lib / name)

    def start(self, args: list[str], env: dict[str, str], log: IO[bytes]) -> subprocess.Popen:
        session = self._session_env()
        variables = " ".join(shlex.quote(f"{key}={value}") for key, value in
                             {**session, "LD_LIBRARY_PATH": str(self._root / "lib")}.items())
        # The shell says its PID and becomes the app.
        command = f"echo $$ && exec env {variables} {shlex.join(args)}"
        process = subprocess.Popen(["ssh", "-T", "-o", "BatchMode=yes", self._name, command],
                                   stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=log, text=True, bufsize=1)
        assert process.stdout
        pid = process.stdout.readline().strip()
        if not pid.isdigit():
            raise RuntimeError(f"{self._name}: the app did not start ({pid!r})")
        self._pid = int(pid)
        return process

    def _session_env(self) -> dict[str, str]:
        shown = self._ssh("systemctl --user show-environment")
        found = dict(line.split("=", 1) for line in shown.splitlines() if "=" in line)
        session = {key: found[key] for key in config.SESSION_KEYS if key in found}
        if "DISPLAY" in session or "WAYLAND_DISPLAY" in session:
            return session
        # A gamescope session tells systemd of no display: its first X server takes the hidden window.
        sockets = self._ssh("ls /tmp/.X11-unix").split()
        if not sockets:
            raise RuntimeError(f"{self._name} has no display for the app's window")
        return {**session, "DISPLAY": f":{min(int(name.removeprefix('X')) for name in sockets)}"}

    def makedirs(self, path: Path) -> None:
        self._ssh(f"mkdir -p {shlex.quote(str(self.place(path)))}")

    def push(self, path: Path) -> Path:
        """A file of this machine's, such as a bug report's state, put in the mirror's scratch."""
        target = self._root / "scratch" / "pushed" / path.name
        self._send(path, target)
        return target

    def fetch(self, path: Path) -> None:
        path.mkdir(parents=True, exist_ok=True)
        remote = shlex.quote(str(self.place(path)))
        subprocess.run(["rsync", "-a", f"{self._name}:{remote}/", f"{path}/"], check=True)
        # The run lives here now; the host's copy would only fill its disk.
        self._ssh(f"rm -rf {remote}")

    def stop(self, process: subprocess.Popen) -> None:
        if self._pid is not None:
            subprocess.run(["ssh", self._name, f"kill {self._pid}"], check=False)
        process.kill()


def host(cfg: Config, name: str | None) -> LocalHost | RemoteHost:
    return RemoteHost(cfg, name) if name else LocalHost()
