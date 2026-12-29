"""The desktop shortcut for this machine (never committed): the z3d app's title picker, launched
through `z3dmods play` on the newest build (app.binary builds only when none exists)."""

from __future__ import annotations

import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from z3dmods import config, glyphs, play
from z3dmods.config import Config

# The product's name as the player sees it in menus and launchers.
DISPLAY_NAME = "Zelda3D: Revamped"
# Per-game entries from before the picker, and the picker's from before the rename.
RETIRED = ("z3d-oot3d.desktop", "z3d-mm3d.desktop", "z3d.desktop")
# The app icon's file, beside the desktop entry that names it.
ICON = f"{config.PRODUCT}.svg"


def folders() -> list[Path]:
    return [Path.home() / ".local/share/applications", Path.home() / "Desktop"]


def exec_line(cfg: Config) -> str:
    return " ".join(f'"{part}"' for part in (*cfg.tool_command, "play"))


# openSU's keys: the games the app holds, each by the name `--title` starts it by, as <system>/<its
# libretro-thumbnails name>, the cover the entry shows, and the word that tells the app from other versions of them.
OPENSU_GAMES = {"oot3d": "3ds/Legend of Zelda, The - Ocarina of Time 3D (USA) (En,Fr,Es)",
                "mm3d": "3ds/Legend of Zelda, The - Majora's Mask 3D (USA) (En,Fr,Es) (Rev 1)"}
OPENSU = {"X-OpenSU-Label": "Revamped", "X-OpenSU-BoxArt": OPENSU_GAMES["oot3d"],
          "X-OpenSU-Games": "".join(f"{slug}:{game};" for slug, game in OPENSU_GAMES.items())}


def desktop_entry(exec_: str, folder: Path | None = None) -> str:
    """The entry that opens the title picker; `folder` is its working directory."""
    return (f"[Desktop Entry]\nType=Application\nName={DISPLAY_NAME}\n"
            "Comment=Ocarina of Time 3D and Majora's Mask 3D\n"
            f"Exec={exec_}\n" + (f"Path={folder}\n" if folder else "") +
            f"Icon={config.PRODUCT}\nTerminal=false\nCategories=Game;\n"
            + "".join(f"{key}={value}\n" for key, value in OPENSU.items()))


# macOS: the packaged app (package_mac), installed for every account. The launcher that ran the
# checkout lived in the player's own Applications folder; an install removes it.
MAC_APP = Path("/Applications") / f"{config.PRODUCT}.app"
# The checkout's launcher, and the packaged app under its name from before the rename.
RETIRED_MAC_APPS = (Path.home() / "Applications" / "z3d.app", Path("/Applications") / "z3d.app")
MAC_BUNDLE_ID = "io.github.someoneisworking.z3d"


def _mac_icon(svg: Path, icns: Path) -> None:
    """The app icon from the SVG: librsvg draws each size, iconutil packs them."""
    with tempfile.TemporaryDirectory() as scratch:
        iconset = Path(scratch) / "z3d.iconset"
        iconset.mkdir()
        for size in (16, 32, 128, 256, 512):
            for scale in (1, 2):
                name = f"icon_{size}x{size}{'@2x' if scale == 2 else ''}.png"
                glyphs.draw(svg, iconset / name, size * scale)
        subprocess.run(["iconutil", "-c", "icns", str(iconset), "-o", str(icns)], check=True)


def mac_bundle(bundle: Path, svg: Path, version: str) -> Path:
    """A macOS app at `bundle` whose executable the caller puts at Contents/MacOS/<PRODUCT>; returns its
    Contents/Resources, which the caller fills."""
    contents = bundle / "Contents"
    if bundle.exists():
        shutil.rmtree(bundle)
    (contents / "MacOS").mkdir(parents=True)
    (contents / "Resources").mkdir()
    _mac_icon(svg, contents / "Resources" / f"{config.PRODUCT}.icns")
    (contents / "Info.plist").write_text(
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">\n'
        '<plist version="1.0"><dict>\n'
        f"<key>CFBundleName</key><string>{DISPLAY_NAME}</string>\n"
        f"<key>CFBundleDisplayName</key><string>{DISPLAY_NAME}</string>\n"
        f"<key>CFBundleIdentifier</key><string>{MAC_BUNDLE_ID}</string>\n"
        f"<key>CFBundleExecutable</key><string>{config.PRODUCT}</string>\n"
        f"<key>CFBundleIconFile</key><string>{config.PRODUCT}</string>\n"
        "<key>CFBundlePackageType</key><string>APPL</string>\n"
        f"<key>CFBundleShortVersionString</key><string>{version}</string>\n"
        f"<key>CFBundleVersion</key><string>{version}</string>\n"
        "<key>LSApplicationCategoryType</key><string>public.app-category.games</string>\n"
        "<key>NSHighResolutionCapable</key><true/>\n"
        "<key>NSMicrophoneUsageDescription</key><string>To hear the ocarina's songs when you hum or whistle them, "
        "if you turn that on.</string>\n"
        + "".join(f"<key>{key}</key><string>{value}</string>\n" for key, value in OPENSU.items()) +
        "</dict></plist>\n")
    return contents / "Resources"


def _mac_install(cfg: Config) -> list[Path]:
    """Builds the self-contained app bundle from this checkout and puts it in /Applications."""
    from z3dmods import package_mac  # package_mac builds its bundle with mac_bundle above.

    built = package_mac.folder(cfg)
    package_mac.build(cfg, built)
    if MAC_APP.exists():
        shutil.rmtree(MAC_APP)
    subprocess.run(["ditto", str(built), str(MAC_APP)], check=True)
    for retired in RETIRED_MAC_APPS:
        if retired.exists():
            shutil.rmtree(retired)
    return [MAC_APP]


def install(cfg: Config) -> list[Path]:
    if sys.platform == "darwin":
        return _mac_install(cfg)
    icons = Path.home() / ".local/share/icons/hicolor/scalable/apps"
    icons.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(cfg.repo / "app" / "icon" / "z3d.svg", icons / ICON)
    entry = desktop_entry(exec_line(cfg))
    written = []
    folders()[0].mkdir(parents=True, exist_ok=True)
    for folder in folders():
        if not folder.is_dir():
            continue
        for old in RETIRED:
            (folder / old).unlink(missing_ok=True)
        path = folder / f"{play.DESKTOP_ID}.desktop"
        path.write_text(entry)
        path.chmod(0o755)
        written.append(path)
    return written


def desktop_exec(path: Path) -> str:
    """The Exec line of an installed entry, as the desktop runs it."""
    for line in path.read_text().splitlines():
        if line.startswith("Exec="):
            return line.removeprefix("Exec=")
    raise RuntimeError(f"{path} has no Exec line")
