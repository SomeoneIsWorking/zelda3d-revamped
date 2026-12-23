"""The builds of the core under <dependencies>/azahar-core, one folder per revision and toolchain
(app.core_prefix): which of them something still uses, and the removal of the others."""

from __future__ import annotations

import re
import shutil
import subprocess
from pathlib import Path

from z3dmods.config import Config

STORE = "azahar-core"
APP_MODULE = Path("tools") / "z3dmods" / "app.py"
PINNED = re.compile(r'^AZAHAR_REVISION = "([0-9a-f]+)"$', re.MULTILINE)
# A build named by its revision; one made by hand under another name is its maker's.
BUILD = re.compile(r"([0-9a-f]{9})-.+")
CONFIGURED_WITH = re.compile(re.escape(STORE) + r"/([0-9a-f]{9})-")


def _git(cfg: Config, *args: str) -> str:
    return subprocess.run(["git", "-C", str(cfg.repo), *args], capture_output=True, text=True, check=True).stdout


def _pin(module: str, owner: str) -> str:
    found = PINNED.search(module)
    if found is None:
        raise RuntimeError(f"{owner}: no AZAHAR_REVISION in {APP_MODULE}")
    return found.group(1)


def used(cfg: Config) -> set[str]:
    """The revisions that a worktree of the repo pins or has a build tree configured with, and the
    last release's."""
    revisions = set()
    listed = _git(cfg, "worktree", "list", "--porcelain").splitlines()
    for worktree in (Path(line.removeprefix("worktree ")) for line in listed if line.startswith("worktree ")):
        module = worktree / APP_MODULE
        if module.exists():
            revisions.add(_pin(module.read_text(), str(worktree)))
        for cache in worktree.glob("build/*/CMakeCache.txt"):
            revisions.update(CONFIGURED_WITH.findall(cache.read_text(errors="replace")))
    release = _git(cfg, "describe", "--tags", "--abbrev=0").strip()
    revisions.add(_pin(_git(cfg, "show", f"{release}:{APP_MODULE}"), release))
    return revisions


def drop_superseded(cfg: Config) -> None:
    """Removes the builds of revisions nothing uses. A mirror without the repo's history cannot tell
    which those are, nor a runner's shallow checkout, which has no release tag; both keep all."""
    if not (cfg.repo / ".git").exists() or _git(cfg, "rev-parse", "--is-shallow-repository").strip() == "true":
        return
    keep = used(cfg)
    for build in sorted((cfg.dependencies / STORE).iterdir()):
        named = BUILD.fullmatch(build.name)
        if named is None or named.group(1) in keep:
            continue
        print(f"removing the superseded core {build}", flush=True)
        if build.is_symlink():
            build.unlink()
        else:
            shutil.rmtree(build)
