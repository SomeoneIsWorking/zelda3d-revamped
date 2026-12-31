"""The z3d package for Linux: one folder that plays and sets games up with nothing else installed
but the desktop's own libraries (docs/plans/packed-app.md).

    zelda3d-revamped    the app, which finds the rest beside itself (app/src/package_files.hpp)
    AppRun, zelda3d-revamped.desktop, zelda3d-revamped.svg, .DirIcon, usr/share/metainfo/
                        what makes the folder an AppDir; `appimage` packs it into one file
    lib/                every library the app links but the C and C++ runtimes, built in a container
                        of an older distribution (build_container.py)
    kit/                what the app's own setup takes from us (kit.py)
    assets/, fonts/     port-assets' glyphs and key typeface, the menus' fonts
    recomplauncher.json what RecompLauncher reads (launcher_file.py), at the AppImage's root too
    SOURCE.txt          the commit of every checkout the build was made from (the GPL's source)
    licenses/           the licence of everything in it that is not ours

Nothing third-party that is not ours to give is in it: no game data, no mod. The player's data
is `user/` inside the folder when that exists, else their data folder; an AppImage is read-only,
so it always uses the data folder.
"""

from __future__ import annotations

import hashlib
import os
import re
import shutil
import subprocess
from pathlib import Path

from z3dmods import (
    app,
    build_container,
    config,
    glyphs,
    kit,
    launcher_file,
    play,
    shortcut,
    sources,
)
from z3dmods.config import Config

# The libraries the app takes from the desktop: the C and C++ runtimes, which a package cannot
# stand in for. Every other one it links comes along (the font, text and image libraries with
# what they need). Vulkan is not linked: the core opens the desktop's loader.
DESKTOP_LIBRARIES = ("linux-vdso", "ld-linux", "libc.", "libm.", "libgcc_s", "libstdc++")
# What software catalogs read of the app (AppStream).
# The AppStream file: named by the app's id, as its validator asks, and with the older of the two endings, the
# one the AppImage catalog looks for.
METAINFO = Path("packaging") / "io.github.someoneisworking.zelda3d_revamped.appdata.xml"
APPIMAGE = f"{config.PRODUCT}-x86_64.AppImage"
SOURCE = """z3d links Azahar's core (GPL-2.0-or-later), so this build as a whole is under the GPL
(licenses/azahar/license.txt). The project's files are MIT (LICENSE). The build's source, each at the commit
this build was made from:
  https://github.com/SomeoneIsWorking/zelda3d-revamped at {revision}
{sources}
azahar is the core, with its submodules; lucent, setup-ui, bug-report, self-update, game-suspend, RmlUi and RecompAchievements are
built into the app;
port-assets is assets/ and what kit/prebuilt/glyphs/ is drawn from.
lib/ holds SDL3, SDL3_ttf and SDL3_image built from the release tarballs that
packaging/Containerfile names, and Ubuntu 22.04's own builds of the rest (apt source <package>).
"""
LICENSES = """The licences of what this package holds that is not ours.

azahar/             the core, lib/libazahar_core.so: license.txt (GPL-2.0), and under externals/
                    the libraries its source tree carries, of which the core builds in a part
lucent/, setup-ui/, bug-report/, self-update/, game-suspend/, RmlUi/
                    built into the app; self-update/monocypher.md is its signature library's
RecompAchievements/ built into the app: RecompLauncher's own licence, which lets an open-source game use it
                    under the game's; rcheevos.txt and cjson.txt (MIT) are what it carries
SDL3/, SDL3_ttf/, SDL3_image/
                    lib/libSDL3*.so
ubuntu/<package>    the other libraries in lib/, each Ubuntu 22.04 package's copyright file
appimage-runtime    the AppImage's own first bytes: github.com/AppImage/type2-runtime
                    (MIT), release {runtime}
assets/LICENSE      port-assets' glyphs (MIT), which kit/prebuilt/glyphs/ is drawn from
assets/fonts/OFL.txt
                    port-assets' Noto Sans key lettering, also in kit/assets/fonts (SIL Open Font
                    License 1.1)
fonts/OFL.txt       Open Sans, the picker's font (SIL Open Font License 1.1)
kit/sets/fonts/*-OFL.txt
                    Arimo and Jost, the games' text fonts, one weight of each also in fonts/ for
                    the options (SIL Open Font License 1.1)
"""
# A public minisign key: 42 bytes in base64, beginning with the algorithm's "Ed".
UPDATE_KEY = re.compile(r"RW[A-Za-z0-9+/]{54}")
# What only a package's app says it is (AppUpdate::build).
RELEASE_BUILD = b"z3d release package"
UPDATE_KEY_BYTES = re.compile(UPDATE_KEY.pattern.encode())
# How a licence file is named in a source tree.
LICENSE_NAMES = ("license", "licence", "copying", "copyright", "notice")


# The package that owns each file: dpkg knows some of /usr/lib's by the /lib they were installed to.
OWNERS = 'for file; do real=$(readlink -f "$file"); dpkg -S "$real" 2>/dev/null || dpkg -S "${real#/usr}" || exit 1; done'


def _run(*command: str) -> str:
    return subprocess.run(command, check=True, capture_output=True, text=True).stdout


def _libraries(cfg: Config, binary: Path, core: Path, out: Path, licenses: Path) -> None:
    """The libraries `binary` links in the build container, copied out of it into `out`, and
    their licences into `licenses`: the ones built into the image as they installed theirs,
    the distribution's by the package that owns the file."""
    out.mkdir()
    (licenses / "ubuntu").mkdir(parents=True)
    shutil.copyfile(core, out / core.name)
    # The app's run path names the package's lib/, where the core is not yet: it is asked by itself.
    needed = "".join(build_container.output(cfg, ["ldd", str(file)]) for file in (binary, core))
    found = {}
    for line in needed.splitlines():
        name, _, rest = line.strip().partition(" => ")
        if not name.startswith((*DESKTOP_LIBRARIES, core.stem)):
            if rest.startswith("/"):
                found[name] = rest.split()[0]
            elif "not found" in rest:
                raise RuntimeError(f"{binary.name} links {name}, which the build image lacks")
    linked = sorted(found.values())
    build_container.run(cfg, ["cp", "-L", *linked, str(out)])
    build_container.run(cfg, ["cp", "-r", "/usr/local/share/licenses/.", str(licenses)])
    packaged = [path for path in linked if not path.startswith("/usr/local/")]
    owners = build_container.output(cfg, ["sh", "-c", OWNERS, "sh", *packaged])
    for owner in sorted({line.split(":")[0] for line in owners.splitlines()}):
        build_container.run(cfg, ["cp", f"/usr/share/doc/{owner}/copyright", str(licenses / "ubuntu" / owner)])


def license_files(folder: Path) -> list[Path]:
    return sorted(p for p in folder.iterdir() if p.is_file() and p.name.lower().startswith(LICENSE_NAMES)
                  and p.suffix.lower() in ("", ".txt", ".md", ".gplv2", ".gplv3"))


def _licenses(cfg: Config, out: Path) -> None:
    """The licences of the sources the build was made from, and the package's list of them."""
    for source in sources.SOURCES:
        folder = source.folder(cfg)
        if folder == cfg.port_assets:
            continue
        (out / source.name).mkdir(parents=True)
        for file in license_files(folder):
            shutil.copyfile(file, out / source.name / file.name)
    shutil.copyfile(sources.folder(cfg, "self-update") / "third_party" / "monocypher" / "LICENCE.md",
                    out / "self-update" / "monocypher.md")
    carried = sources.folder(cfg, "RecompAchievements") / "sdk" / "third_party"
    for name in ("rcheevos", "cjson"):
        shutil.copyfile(carried / name / "LICENSE", out / "RecompAchievements" / f"{name}.txt")
    externals = app.azahar_source(cfg) / "externals"
    for folder in sorted(p for pattern in ("*", "*/*") for p in externals.glob(pattern) if p.is_dir()):
        for file in license_files(folder):
            kept = out / "azahar" / "externals" / folder.relative_to(externals) / file.name
            kept.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(file, kept)
    (out / "README.txt").write_text(LICENSES.format(runtime=sources.RUNTIME_RELEASE))


def _glibc(binary: Path) -> tuple[int, ...]:
    """The newest glibc version whose symbols the ELF file `binary` needs."""
    versions = set(re.findall(r"GLIBC_(\d+(?:\.\d+)+)", _run("objdump", "-T", str(binary))))
    return max((tuple(map(int, version.split("."))) for version in versions), default=(0,))


def _check_floor(out: Path) -> None:
    """Refuses a package holding a program or library that needs a newer glibc than the build
    container's, which is the oldest desktop the package says it runs on."""
    newer = []
    for path in sorted(p for p in out.rglob("*") if p.is_file() and not p.is_symlink()):
        with path.open("rb") as file:
            if file.read(4) != b"\x7fELF":
                continue
        needs = _glibc(path)
        if needs > build_container.GLIBC_FLOOR:
            newer.append(f"{path.relative_to(out)} (glibc {'.'.join(map(str, needs))})")
    if newer:
        floor = ".".join(map(str, build_container.GLIBC_FLOOR))
        raise RuntimeError(f"these need a glibc newer than {floor}: {', '.join(newer)}")


def check_private(cfg: Config, out: Path) -> None:
    """Refuses a package that names this machine: a file holding the home folder's path, the
    dump folder's or a download's. A GitHub runner's home folder names no one, so there it is left out."""
    home = [] if os.environ.get("GITHUB_ACTIONS") == "true" else [str(Path.home()).encode()]
    private = [*home, *(str(rom.parent).encode() for rom in cfg.roms.values()), str(cfg.mod_sources).encode()]
    found = []
    for path in sorted(p for p in out.rglob("*") if p.is_file() and not p.is_symlink()):
        if any(word in path.read_bytes() for word in private):
            found.append(str(path.relative_to(out)))
    if found:
        raise RuntimeError(f"these name this machine's folders: {', '.join(found)}")


def _runtime(cfg: Config) -> Path:
    runtime = sources.runtime(cfg)
    if not runtime.exists():
        raise RuntimeError(f"the AppImage runtime is missing: uv run --frozen z3dmods sources fetches {runtime}")
    if hashlib.sha256(runtime.read_bytes()).hexdigest() != sources.RUNTIME_SHA256:
        raise RuntimeError(f"{runtime} is not release {sources.RUNTIME_RELEASE}'s runtime")
    return runtime


def appimage(cfg: Config, built: Path) -> Path:
    """The package folder `built` as one file beside it: the AppImage runtime with the folder
    appended as a squashfs image, which the runtime mounts and whose AppRun it starts."""
    if shutil.which("mksquashfs") is None:
        raise RuntimeError("mksquashfs is missing: sudo dnf install squashfs-tools (Fedora), "
                           "sudo apt install squashfs-tools (Debian/Ubuntu)")
    image = built.with_name(APPIMAGE)
    squashed = built.with_name(APPIMAGE + ".squashfs")
    squashed.unlink(missing_ok=True)
    _run("mksquashfs", str(built), str(squashed), "-root-owned", "-noappend", "-comp", "zstd", "-quiet", "-no-progress")
    with image.open("wb") as out, squashed.open("rb") as body:
        out.write(_runtime(cfg).read_bytes())
        shutil.copyfileobj(body, out)
    squashed.unlink()
    image.chmod(0o755)
    return image


def made_in(cfg: Config) -> Path:
    """The folder `z3dmods package` makes its packages in; one to try an update with is made apart."""
    if cfg.test_release:
        return cfg.repo / "build" / "package-test" / cfg.test_release.version
    return cfg.repo / "build" / "package"


def folder(cfg: Config) -> Path:
    return made_in(cfg) / config.PRODUCT


def check_updates(cfg: Config, program: Path) -> None:
    """Refuses a package's program that was built as a developer's, which installs no update, or takes updates
    signed with other keys than it is to: the public ones app/CMakeLists.txt names, or a test's own alone."""
    if RELEASE_BUILD not in program.read_bytes():
        raise RuntimeError(f"{program} is a developer build, which cannot update itself")
    kept = UPDATE_KEY.findall((cfg.repo / "app" / "CMakeLists.txt").read_text())
    test = cfg.test_release
    wanted = [test.key] if test and test.key else kept
    held = {key.decode() for key in UPDATE_KEY_BYTES.findall(program.read_bytes())}
    if len(kept) != 2 or held != set(wanted):
        raise RuntimeError(f"{program} takes updates signed with {sorted(held)}, not {sorted(wanted)}")


def app_contents(cfg: Config, out: Path) -> None:
    """What the app reads on every platform beside the kit, written into `out`: port-assets' drawings
    and fonts, the menus' fonts, the sources and our licences."""
    for part in ("sets", "fonts"):
        shutil.copytree(cfg.port_assets / part, out / "assets" / part)
    shutil.copyfile(cfg.port_assets / "LICENSE", out / "assets" / "LICENSE")
    (out / "fonts").mkdir()
    fonts = (cfg.repo / app.UI_FONT).parent
    for font in fonts.glob("*.ttf"):
        shutil.copyfile(font, out / "fonts" / font.name)
    shutil.copyfile(fonts / "OpenSans-OFL.txt", out / "fonts" / "OFL.txt")
    shutil.copyfile(cfg.repo / "app" / "icon" / "z3d.svg", out / shortcut.ICON)
    shutil.copyfile(cfg.repo / "LICENSE", out / "LICENSE")
    built_from = "\n".join(f"  {source.url} at {sources.built_from(source.folder(cfg))}" for source in sources.SOURCES)
    (out / "SOURCE.txt").write_text(SOURCE.format(revision=sources.built_from(cfg.repo), sources=built_from))
    _licenses(cfg, out / "licenses")


def finish(cfg: Config, out: Path, program: list[str]) -> None:
    """Writes the kit for the package's app, which `program` starts here on the package's own
    libraries, and refuses a package naming this machine."""
    environment = {key: value for key, value in os.environ.items() if key != "LD_LIBRARY_PATH"}
    keys = subprocess.run([*program, "--keys"], check=True, capture_output=True, text=True, env=environment).stdout
    kit.write(cfg, out / "kit", keys)
    check_private(cfg, out)


def build(cfg: Config, out: Path) -> Path:
    """Builds the Linux package folder `out` from this checkout, replacing an earlier one."""
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    program = out / config.PRODUCT
    shutil.copy2(app.current_binary(cfg, build_container.BUILDER), program)
    check_updates(cfg, program)
    core = next(app.core_prefix(cfg, build_container.BUILDER).glob("lib*/libazahar_core.so"))
    _libraries(cfg, program, core, out / "lib", out / "licenses")
    # What makes the folder an AppDir: its entry point, desktop entry and icon, and the icon as the
    # picture file managers and AppImage catalogs read.
    (out / "AppRun").symlink_to(program.name)
    glyphs.draw(cfg.repo / "app" / "icon" / "z3d.svg", out / ".DirIcon", 256)
    metainfo = out / "usr" / "share" / "metainfo"
    metainfo.mkdir(parents=True)
    shutil.copy2(cfg.repo / METAINFO, metainfo)
    # An AppImage's entry lies at its top; the AppStream validator looks in the usual folder.
    applications = out / "usr" / "share" / "applications"
    applications.mkdir()
    for folder in (out, applications):
        (folder / f"{play.DESKTOP_ID}.desktop").write_text(shortcut.desktop_entry(program.name))
    app_contents(cfg, out)
    _check_floor(out)
    finish(cfg, out, [str(program)])
    launcher_file.place(cfg, out / "kit", out)
    return out
