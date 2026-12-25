"""The z3d package for macOS (Apple silicon): `zelda3d-revamped.app`, whose Contents/Resources is the package
folder package.py describes, and the zip of it a release carries.

    Contents/MacOS/zelda3d-revamped  the app, built on this Mac against Homebrew's libraries
    Contents/Resources/lib/     the core, the Vulkan loader, MoltenVK and every Homebrew library they
                                and the app link, each named @rpath/<file> so the bundle needs no Homebrew
    Contents/Resources/vulkan/  MoltenVK's driver file, which the app hands the loader
                                (app/src/package_files.cpp offerVulkan)

The core and SDL open Vulkan as libvulkan.dylib, which dyld finds in lib/ on the app's run path. Everything is signed ad hoc.
"""

from __future__ import annotations

import plistlib
import re
import shutil
import subprocess
import tempfile
import tomllib
from pathlib import Path

from z3dmods import app, config, launcher_file, package, shortcut, sources
from z3dmods.config import Config

ZIP = f"{config.PRODUCT}-macos-arm64.zip"
# Where Homebrew installs on Apple silicon; a library linked from anywhere else is the system's.
HOMEBREW = "/opt/homebrew"
# The oldest macOS, as the README tells the player of it.
README_SYSTEM = re.compile(r"\*\*macOS (\d+) or later\*\*")
# MoltenVK's driver file for the loader, relative to Resources/vulkan/icd.d.
DRIVER = """{
    "file_format_version": "1.0.0",
    "ICD": {
        "library_path": "../../lib/libMoltenVK.dylib",
        "api_version": "1.4.0",
        "is_portability_driver": true
    }
}
"""


def _flags(cfg: Config) -> list[str]:
    # Homebrew keeps its OpenSSL off the default paths, beside the system's.
    return [*sources.package_flags(cfg), f"-DOPENSSL_ROOT_DIR={HOMEBREW}/opt/openssl@3"]


# The package's own core and app, built with sources.package_flags apart from the development build (app.HOST).
BUILDER = app.Builder(f"{app.TOOLCHAIN}-package", lambda cfg: cfg.repo / "build" / "package-app",
                      lambda _cfg, command: subprocess.run(command, check=True), _flags,
                      release=True)


def _run(*command: str) -> str:
    return subprocess.run(command, check=True, capture_output=True, text=True).stdout


def _linked(path: Path, origin: Path | None = None) -> list[tuple[str, Path]]:
    """The Homebrew libraries the Mach-O file `path` names, as it names them and where each is.
    A Homebrew library may name a sibling @rpath/<file> or @loader_path/<file> (libjxl names
    libjxl_cms so); that is the file beside `origin`, the Homebrew file `path` was copied from."""
    lines = _run("otool", "-L", str(path)).splitlines()[1:]
    names = [line.strip().split(" (")[0] for line in lines]
    found = []
    for name in names:
        if name.startswith(HOMEBREW):
            found.append((name, Path(name)))
        elif origin is not None and name.startswith(("@rpath/", "@loader_path/")):
            beside = origin.parent / name.split("/", 1)[1]
            if beside.exists() and beside.resolve() != origin.resolve():
                found.append((name, beside))
    return found


def _keg(library: str) -> Path | None:
    """The Homebrew keg a library path resolves into (Cellar/<formula>/<version>)."""
    match = re.match(r"(.*/Cellar/[^/]+/[^/]+)/", str(Path(library).resolve()))
    return Path(match.group(1)) if match else None


def _bundle_libraries(binary: Path, core: Path, out: Path, licenses: Path) -> None:
    """Copies `core`, MoltenVK and every Homebrew library they and `binary` need into `out`,
    renames each to @rpath/<file>, points every reference at that name, and copies each
    formula's licence files into `licenses`/homebrew/<formula>."""
    out.mkdir()
    moltenvk = Path(HOMEBREW) / "opt" / "molten-vk" / "lib" / "libMoltenVK.dylib"
    # The loader, not MoltenVK alone: the picker and the core ask for VK_KHR_portability_enumeration,
    # which only the loader has. The core and SDL (PackageFiles::OwnVulkan) open it as libvulkan.dylib, the one name it
    # has here: the updater unpacks no links.
    loader = Path(HOMEBREW) / "opt" / "vulkan-loader" / "lib" / "libvulkan.dylib"
    seeds = [core, moltenvk, loader]
    # Each library as the files that link it name it, and its copy in `out`.
    copied: dict[str, Path] = {}
    # Each copy in `out` and the file it was copied from.
    origins: dict[Path, Path | None] = {binary: None}
    for seed in seeds:
        copied[str(seed.resolve())] = out / seed.name
        shutil.copyfile(seed.resolve(), out / seed.name)
        origins[out / seed.name] = seed.resolve()
    kegs = {_keg(str(moltenvk)), _keg(str(loader))}
    pending = [binary, *copied.values()]
    while pending:
        path = pending.pop()
        for name, source in _linked(path, origins[path]):
            key = str(source.resolve())
            if key not in copied:
                copied[key] = out / source.name
                shutil.copyfile(source.resolve(), copied[key])
                origins[copied[key]] = source.resolve()
                pending.append(copied[key])
                kegs.add(_keg(str(source)))
    for path in [binary, *copied.values()]:
        path.chmod(0o755)
        if path != binary:
            _run("install_name_tool", "-id", f"@rpath/{path.name}", str(path))
        for name, source in _linked(path, origins[path]):
            named = f"@rpath/{copied[str(source.resolve())].name}"
            if name != named:
                _run("install_name_tool", "-change", name, named, str(path))
    for name in _run("otool", "-L", str(binary)).splitlines()[1:]:
        old = name.strip().split(" (")[0]
        if old.endswith(core.name) and not old.startswith("@rpath"):
            _run("install_name_tool", "-change", old, f"@rpath/{core.name}", str(binary))
    drivers = out.parent / "vulkan" / "icd.d"
    drivers.mkdir(parents=True)
    (drivers / "MoltenVK_icd.json").write_text(DRIVER)
    _run("install_name_tool", "-add_rpath", "@executable_path/../Resources/lib", str(binary))
    for path in copied.values():
        _run("install_name_tool", "-add_rpath", "@loader_path", str(path))
    for keg in sorted(k for k in kegs if k is not None):
        kept = licenses / "homebrew" / keg.parent.name
        kept.mkdir(parents=True, exist_ok=True)
        for file in package.license_files(keg):
            shutil.copyfile(file, kept / file.name)


def _machos(bundle: Path) -> list[Path]:
    """Every Mach-O file of the bundle, the deepest first."""
    found = []
    for path in sorted(bundle.rglob("*"), key=lambda p: -len(p.parts)):
        if path.is_file() and not path.is_symlink():
            with path.open("rb") as file:
                if file.read(4) in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe"):
                    found.append(path)
    return found


def _outside(linked: list[str], libraries: Path) -> list[str]:
    """Of the names a file links, those that neither macOS nor `libraries`, the bundle's own, has."""
    return [name for name in linked
            if not name.startswith(("/usr/lib/", "/System/"))
            and not (name.startswith("@rpath/") and (libraries / name.removeprefix("@rpath/")).exists())]


def _built_for(load_commands: str) -> tuple[int, int]:
    """The oldest macOS a file runs on, from its `otool -l`."""
    major, minor = re.findall(r"^ *(?:minos|version) (\d+)\.(\d+)", load_commands, re.MULTILINE)[0]
    return int(major), int(minor)


def _state_system(bundle: Path, libraries: Path, readme: str) -> None:
    """Writes the oldest macOS the bundle runs on in its Info.plist: the newest that one of its files
    is built for. Refuses a bundle with a file that links a library from outside it, and a README
    that names another macOS."""
    needed = (0, 0)
    for path in _machos(bundle):
        names = [line.strip().split(" (")[0] for line in _run("otool", "-L", str(path)).splitlines() if line.startswith("\t")]
        outside = _outside(names, libraries)
        if outside:
            raise RuntimeError(f"{path} needs what is not in the app: {', '.join(outside)}")
        needed = max(needed, _built_for(_run("otool", "-l", str(path))))
    told = README_SYSTEM.search(readme)
    if told is None or int(told[1]) != needed[0] or needed[1] != 0:
        raise RuntimeError(f"the app needs macOS {needed[0]}.{needed[1]}, which README.md does not say")
    info = bundle / "Contents" / "Info.plist"
    info.write_bytes(plistlib.dumps({**plistlib.loads(info.read_bytes()), "LSMinimumSystemVersion": f"{needed[0]}.{needed[1]}"}))


def _sign(bundle: Path) -> None:
    """Ad-hoc signs every Mach-O file inside out, then the bundle: install_name_tool breaks the
    signature an arm64 binary must carry to load."""
    machos = [str(path) for path in _machos(bundle)]
    for chunk in range(0, len(machos), 200):
        _run("codesign", "--force", "--sign", "-", *machos[chunk:chunk + 200])
    _run("codesign", "--force", "--sign", "-", str(bundle))


def _version(cfg: Config) -> str:
    """The version the app says it is, which its Info.plist says too."""
    if cfg.test_release:
        return cfg.test_release.version
    return tomllib.loads((cfg.repo / "pyproject.toml").read_text())["project"]["version"]


def folder(cfg: Config) -> Path:
    return package.made_in(cfg) / f"{config.PRODUCT}.app"


def build(cfg: Config, bundle: Path) -> Path:
    """Builds `bundle` (the .app) from this checkout, replacing an earlier one, and the zip beside it."""
    resources = shortcut.mac_bundle(bundle, cfg.repo / "app" / "icon" / "z3d.svg", _version(cfg))
    program = bundle / "Contents" / "MacOS" / config.PRODUCT
    shutil.copy2(app.current_binary(cfg, BUILDER), program)
    package.check_updates(cfg, program)
    core = next(app.core_prefix(cfg, BUILDER).glob("lib*/libazahar_core*.dylib"))
    print("package: bundling libraries", flush=True)
    _bundle_libraries(program, core, resources / "lib", resources / "licenses")
    package.app_contents(cfg, resources)
    # What was renamed runs only once it is signed again, and the kit's keys are the app's own.
    _sign(bundle)
    print("package: the kit", flush=True)
    package.finish(cfg, resources, [str(program)])
    _state_system(bundle, resources / "lib", (cfg.repo / launcher_file.README).read_text())
    links = [str(path.relative_to(bundle)) for path in bundle.rglob("*") if path.is_symlink()]
    if links:
        raise RuntimeError(f"the updater unpacks no links, which would break the app's signature: {links}")
    print("package: signing", flush=True)
    _sign(bundle)
    archive = bundle.with_name(ZIP)
    archive.unlink(missing_ok=True)
    print(f"package: zipping {archive.name}", flush=True)
    # The app with the launcher's file beside it, both at the top of the zip.
    with tempfile.TemporaryDirectory(dir=bundle.parent) as staged:
        top = Path(staged)
        launcher_file.place(cfg, resources / "kit", top)
        _run("ditto", str(bundle), str(top / bundle.name))
        _run("ditto", "-c", "-k", "--sequesterRsrc", str(top), str(archive))
    return archive
