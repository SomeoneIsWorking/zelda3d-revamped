"""A set's base mod downloaded from where its authors publish it, when the player's mods folder
has no copy: setting a game up then needs only the player's dump. A set names the download
under `base.download`: `files` (path in the mod -> URL, each fetched as is) or `archive` (a URL,
its SHA-256 and the `folder` inside it that is the mod). The download lands in
<app data>/downloads/<title id>, and the set's hashes are checked on it as on a player's copy
(source_check.find_files).
"""

from __future__ import annotations

import hashlib
import shutil
import urllib.request
from pathlib import Path

from z3dmods import sevenzip, source_check

TIMEOUT = 60
FOLDER = "downloads"
PARTIAL = ".partial"


def _get(url: str) -> bytes:
    request = urllib.request.Request(url, headers={"User-Agent": "z3d-setup"})
    with urllib.request.urlopen(request, timeout=TIMEOUT) as response:
        return response.read()


def _fetch(download: dict, target: Path) -> None:
    if "files" in download:
        for path, url in download["files"].items():
            (target / path).parent.mkdir(parents=True, exist_ok=True)
            (target / path).write_bytes(_get(url))
        return
    data = _get(download["archive"])
    if hashlib.sha256(data).hexdigest() != download["sha256"]:
        raise source_check.Refused(f"The download of {download['archive']} is not the one this setup was made for")
    archive = target.with_name(target.name + ".7z")
    archive.write_bytes(data)
    try:
        unpacked = target.with_name(target.name + ".unpacked")
        sevenzip.extract(archive, unpacked)
        shutil.move(unpacked / download["folder"], target)
        shutil.rmtree(unpacked)
    finally:
        archive.unlink()


def base(app_data: Path, title_id: str, base_mod: dict) -> Path:
    """The folder of the set's base mod as downloaded, fetched now unless an earlier download is
    whole. Refused, for the player, when it cannot be had."""
    target = app_data / FOLDER / title_id
    try:
        return source_check.find_files(target, base_mod["name"], base_mod["from"], base_mod["code_patch"],
                                       base_mod["sha256"])
    except source_check.Refused:
        pass
    print(f"Downloading {base_mod['name'].split(' (')[0]}")
    partial = target.with_name(target.name + PARTIAL)
    shutil.rmtree(partial, ignore_errors=True)
    partial.mkdir(parents=True)
    try:
        _fetch(base_mod["download"], partial)
    except OSError as error:
        shutil.rmtree(partial, ignore_errors=True)
        raise source_check.Refused("\n".join([f"{base_mod['name']} could not be downloaded", str(error),
                                              f"Get it from {base_mod['from']}",
                                              "and unpack it into your mods folder"])) from error
    shutil.rmtree(target, ignore_errors=True)
    partial.rename(target)
    return source_check.find_files(target, base_mod["name"], base_mod["from"], base_mod["code_patch"],
                                   base_mod["sha256"])
