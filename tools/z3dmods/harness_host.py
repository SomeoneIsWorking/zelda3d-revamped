"""Where a harness run's app runs: this machine, or another over ssh (`--host`).

A remote host gets a mirror under agents/z3d-mods/remote of its home folder: the app in bin/, the
libraries it lacks in lib/, port-assets, the installed sets in data/load, and the checkout's run
folders at their paths relative to the repo. The game's dump is the host's own ROM/3DS file of the
same name, copied there when missing. The app talks the harness protocol over ssh's stdin and
stdout; one run at a time holds the host's agents/.heavy.lock. The run folder comes back when the
session ends.
"""

from __future__ import annotations

import shlex
import subprocess
from pathlib import Path
from typing import IO

from z3dmods import app, config
from z3dmods.config import Config
from z3dmods.install import GameSet

ROOT = "agents/z3d-mods/remote"
LOCK = "agents/.heavy.lock"
ROMS = "ROM/3DS"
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


class RemoteHost:
    def __init__(self, cfg: Config, name: str) -> None:
        self._cfg = cfg
        self._name = name
        self._home = Path(self._ssh("echo $HOME"))
        self._root = self._home / ROOT
        self._pid: int | None = None

    def _ssh(self, command: str) -> str:
        done = subprocess.run(["ssh", "-o", "BatchMode=yes", self._name, command], capture_output=True, text=True,
                              check=False)
        if done.returncode != 0:
            raise RuntimeError(f"{self._name}: {command}: {done.stderr.strip()}")
        return done.stdout.strip()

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
        binary = app.binary(cfg)
        self._send(binary, self.place(binary))
        self._libraries(binary)
        self._send(cfg.port_assets, self.place(cfg.port_assets), "--delete", "--exclude=.git")
        load = cfg.azahar_data / "load"
        kinds = ("mods", "textures") if app.uses_textures(game, textures) else ("mods",)
        for kind in kinds:
            source = load / kind / game.title_id
            self._send(source, self.place(source), "-L", "--delete")
        rom = cfg.rom(game.title_id)
        if self._ssh(f"test -f {shlex.quote(str(self.place(rom)))} && echo yes || true") != "yes":
            self._send(rom, self.place(rom))
        # The user folder as seeded here, its load/ a link to the mirror's.
        target = self.place(user)
        self._send(user, target, "--delete", "--exclude=/Azahar/load")
        self._ssh(f"ln -sfn {shlex.quote(str(self.place(load)))} {shlex.quote(str(target / 'Azahar' / 'load'))}")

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
        # The shell takes the lock, says its PID and becomes the app.
        command = (f"exec 9>{shlex.quote(str(self._home / LOCK))} && flock 9 && echo $$ && "
                   f"exec env {variables} {shlex.join(args)}")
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
        return {key: found[key] for key in config.SESSION_KEYS if key in found}

    def makedirs(self, path: Path) -> None:
        self._ssh(f"mkdir -p {shlex.quote(str(self.place(path)))}")

    def push(self, path: Path) -> Path:
        """A file of this machine's, such as a bug report's state, put in the mirror's scratch."""
        target = self._root / "scratch" / "pushed" / path.name
        self._send(path, target)
        return target

    def fetch(self, path: Path) -> None:
        path.mkdir(parents=True, exist_ok=True)
        subprocess.run(["rsync", "-a", f"{self._name}:{shlex.quote(str(self.place(path)))}/", f"{path}/"], check=True)

    def stop(self, process: subprocess.Popen) -> None:
        if self._pid is not None:
            subprocess.run(["ssh", self._name, f"kill {self._pid}"], check=False)
        process.kill()


def host(cfg: Config, name: str | None) -> LocalHost | RemoteHost:
    return RemoteHost(cfg, name) if name else LocalHost()
