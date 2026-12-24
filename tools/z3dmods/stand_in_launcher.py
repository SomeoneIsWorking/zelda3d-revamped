"""A stand-in for RecompLauncher in the tests: the other end of its achievements channel (docs/SPEC.md in
RecompAchievements), which keeps every line the app sends."""

from __future__ import annotations

import json
import socket
import threading
from pathlib import Path
from typing import Self

# The variable the launcher starts a game with: where it listens.
SESSION = "RL_SESSION"


class StandInLauncher:
    def __init__(self, path: Path) -> None:
        self.path = path
        self._lines: list[dict] = []
        self._socket = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)

    def __enter__(self) -> Self:
        self.path.unlink(missing_ok=True)
        self._socket.bind(str(self.path))
        self._socket.listen(1)
        threading.Thread(target=self._listen, daemon=True).start()
        return self

    def __exit__(self, *exc: object) -> None:
        self._socket.close()
        self.path.unlink(missing_ok=True)

    def _listen(self) -> None:
        try:
            connection, _ = self._socket.accept()
        except OSError:
            return
        with connection, connection.makefile("r", encoding="utf-8") as lines:
            for line in lines:
                self._lines.append(json.loads(line))

    def said(self, kind: str) -> list[dict]:
        return [line for line in list(self._lines) if line.get("t") == kind]

    def events(self, earlier: bool) -> list[str]:
        return [line["name"] for line in self.said("event") if line.get("earlier", False) == earlier]
