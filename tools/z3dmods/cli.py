"""Maintainer commands for zelda3d-revamped."""

from __future__ import annotations

import argparse
import dataclasses
import json
import shutil
import signal
import sys
from collections.abc import Callable
from pathlib import Path

from z3dmods import (
    achievement_test,
    app,
    azahar,
    config,
    ctr,
    games,
    harness,
    harness_host,
    host_install,
    input_test,
    install,
    kit,
    launcher_file,
    pack_check,
    package,
    package_android,
    package_mac,
    package_windows,
    play,
    shortcut,
    sources,
    steps,
    system_config,
    trial,
    update_test,
)
from z3dmods.game_set import GameSet


def rominfo(args: argparse.Namespace) -> None:
    for image in args.images:
        ncch = ctr.open_cci(image)
        ex = ncch.exheader
        code = ncch.code()
        print(f"{image.name}")
        print(f"  program id   {ncch.program_id:016X}  product {ncch.product_code}")
        print(f"  exheader     title {ex.title} remaster v{ex.remaster_version} "
              f"compressed {ex.compressed_code}")
        for name, seg in (("text", ex.text), ("rodata", ex.rodata), ("data", ex.data)):
            print(f"  {name:<12} 0x{seg.address:08X} size 0x{seg.size:X} pages {seg.pages}")
        print(f"  bss          0x{ex.bss_size:X}")
        print(f"  code.bin     size 0x{len(code):X} sha256 {ctr.sha256(code)}")
        print(f"  exheader     sha256 {ctr.sha256(ex.raw[:0x400])}")


def install_set(args: argparse.Namespace) -> None:
    cfg = config.load()
    with kit.held(cfg):
        kit.write(cfg, kit.folder(cfg))
        if args.host:
            harness_host.RemoteHost(cfg, args.host).install(cfg, args.games)
            return
        for name in args.games:
            print(f"{name}: installed into {install.install(cfg, name)}")


def _with_card(card: Path | None) -> Callable[[Path], None] | None:
    """What puts a kept card's files (sdmc/, a test's saves) over a run's own copy of the player's."""
    return None if card is None else lambda user: shutil.copytree(card, user / "Azahar" / "sdmc", dirs_exist_ok=True)


def run_steps(args: argparse.Namespace) -> None:
    cfg = config.load()
    game = GameSet.named(cfg.repo, args.game)
    out = cfg.repo / "scratch" / "runs" / args.name
    if args.harness:
        # A run shows the checkout as it is: the app is brought up to date first (an unchanged one
        # costs a ninja no-op), never an older build left in place, here or sent to a host.
        app.current_binary(cfg, app.HOST)
        with harness.HarnessSession(cfg, game, args.game, out / "harness.log", args.textures,
                                    args.dump_textures, args.resolution, args.option, args.language,
                                    args.host, _with_card(args.card)) as session:
            steps.run(session, args.steps, out, games.layout(cfg.repo, args.game))
            print(f"{session.frames()} frames")
        return
    settings = json.loads(args.settings) if args.settings else None
    with azahar.Session(cfg, cfg.rom(game.title_id), out / "gamescope.log", settings) as session:
        steps.run(session, args.steps, out, games.layout(cfg.repo, args.game))
    for name, lines in session.config_changes.items():
        print(f"restored {name}: Azahar changed {len(lines)} lines")


def play_game(args: argparse.Namespace) -> None:
    cfg = config.load()
    raise SystemExit(play.play(cfg, args.game))


def input_check(args: argparse.Namespace) -> None:
    print(input_test.run(config.load(), args.scenario))


def achievement_list(args: argparse.Namespace) -> None:
    text = json.dumps(launcher_file.achievements(config.REPO), indent=2, ensure_ascii=False) + "\n"
    args.out.write_text(text, encoding="utf-8")
    print(args.out)


def achievement_check(args: argparse.Namespace) -> None:
    print(achievement_test.run(config.load(), args.game))


def try_app(args: argparse.Namespace) -> None:
    print(trial.run(config.load(), args.program, args.words, args.data, args.seconds, args.out))


def check_pack(args: argparse.Namespace) -> None:
    cfg = config.load()
    game = GameSet.named(cfg.repo, args.game)
    checked = pack_check.run(args.dump, cfg.textures_dir(game.title_id), args.out, args.worst)
    for item in checked:
        if item.off:
            moves = sorted({(dx, dy) for _, _, dx, dy in item.off})
            print(f"{item.share:5.0%} {len(item.off):3d}/{item.blocks:<3d} {item.pack.relative_to(cfg.textures_dir(game.title_id))} {moves}")
    print(f"{len(checked)} textures checked, overlays of the worst {args.worst} in {args.out}")


def run_update_test(args: argparse.Namespace) -> None:
    cfg = dataclasses.replace(config.load(), jobs=args.jobs)
    if args.live:
        if args.old is None:
            raise SystemExit("--live needs --old")
        print(update_test.live(cfg, args.system, args.old, args.live))
    else:
        print(update_test.local(cfg, args.system, args.keep))


def build_package(args: argparse.Namespace) -> None:
    if args.test_key and not args.test_version:
        raise SystemExit("--test-key needs --test-version")
    test = config.TestRelease(args.test_version, args.test_key) if args.test_version else None
    cfg = dataclasses.replace(config.load(), jobs=args.jobs, test_release=test)
    if sys.platform == "darwin":
        print(package_mac.build(cfg, args.out or package_mac.folder(cfg)))
        return
    if args.windows:
        print(package_windows.build(cfg, args.out or package_windows.folder(cfg)))
        return
    if args.android:
        print(package_android.build(cfg, args.out or package_android.folder(cfg), args.debuggable, args.unsigned))
        return
    built = package.build(cfg, args.out or package.folder(cfg))
    print(built)
    print(package.appimage(cfg, built))


def write_kit(args: argparse.Namespace) -> None:
    print(kit.write(config.load(), args.out))


def fetch_sources(_args: argparse.Namespace) -> None:
    for made in sources.fetch():
        print(made)


def install_shortcuts(args: argparse.Namespace) -> None:
    cfg = config.load()
    paths = host_install.install(cfg, args.host) if args.host else shortcut.install(cfg)
    for path in paths:
        print(path)


def _told_to_stop(number: int, _frame: object) -> None:
    raise SystemExit(128 + number)


def main() -> None:
    # A timeout or a full machine ends a command so: what it started is ended with it.
    signal.signal(signal.SIGTERM, _told_to_stop)
    parser = argparse.ArgumentParser(prog="z3dmods")
    commands = parser.add_subparsers(required=True)
    info = commands.add_parser("rominfo", help="print title, revision and code hashes of a .3ds")
    info.add_argument("images", nargs="+", type=Path)
    info.set_defaults(run=rominfo)
    inst = commands.add_parser("install", help="make a game's mod set with the app's setup, from a kit written now, into Azahar")
    inst.add_argument("games", nargs="+", choices=["oot3d", "mm3d"])
    inst.add_argument("--host", help="make it on this ssh host instead, "
                      "for run --harness --host there")
    inst.set_defaults(run=install_set)
    run = commands.add_parser("run", help="run the player's Azahar headless through scripted steps")
    run.add_argument("game", choices=["oot3d", "mm3d"])
    run.add_argument("name", help="run folder under scratch/runs/")
    run.add_argument("steps", nargs="+")
    run.add_argument("--settings", help="global Azahar settings for this run only, as JSON")
    run.add_argument("--harness", action="store_true",
                     help="run on the z3d app's harness (frame-exact, savestates) instead of the player's Azahar")
    run.add_argument("--textures", action=argparse.BooleanOptionalAction, default=None,
                     help="harness only: custom textures on or off for this run (default: the set's)")
    run.add_argument("--dump-textures", action="store_true",
                     help="harness only: every texture the game uploads, as PNG under scratch/harness/<game>/Azahar/dump/textures/")
    run.add_argument("--option", action="append", metavar="ID=VALUE",
                     help="harness only: a game option set before boot (repeatable), e.g. stair_steps=0")
    run.add_argument("--card", type=Path,
                     help="harness only: a folder of card files (sdmc/) laid over the run's copy, as a test's saves")
    run.add_argument("--language", choices=sorted(system_config.LANGUAGES),
                     help="harness only: the system language the game boots in (default: the player's)")
    run.add_argument("--resolution", type=int, default=harness.RESOLUTION,
                     help="harness only: render scale, 1 is the 3DS's 400x240")
    run.add_argument("--host", help="harness only: run the app on this ssh host, on the sets installed there "
                     "(install --host); the run folder comes back here")
    run.set_defaults(run=run_steps)
    played = commands.add_parser("play", help="the z3d app's title picker, or one game directly, with the installed mods")
    played.add_argument("game", nargs="?", choices=["oot3d", "mm3d"])
    played.set_defaults(run=play_game)
    packed = commands.add_parser("package", help="build the z3d package: on Linux its folder and the AppImage of it, on macOS zelda3d-revamped.app and its zip; --windows cross-builds the Windows one, --android the APK")
    packed.add_argument("--out", type=Path, help="the folder to make; build/package/z3d without it")
    packed.add_argument("--jobs", type=int, default=0, help="parallel build jobs; ninja's own count without it")
    packed.add_argument("--windows", action="store_true",
                        help="the Windows package instead, cross-built here: build/package/windows/z3d and its zip")
    packed.add_argument("--test-version", help="a package to try an update with, made in build/package-test/<version>: the version it says it is")
    packed.add_argument("--test-key", help="with it, the one public key whose updates it takes; the real ones without it")
    packed.add_argument("--android", action="store_true",
                        help="the Android package instead: build/package/android/zelda3d-revamped-arm64.apk")
    packed.add_argument("--debuggable", action="store_true",
                        help="with --android: a package for tests over adb, zelda3d-revamped-arm64-testing.apk")
    packed.add_argument("--unsigned", action="store_true",
                        help="with --android: left for android-port's android_signing.py, where the key is")
    packed.set_defaults(run=build_package)
    updated = commands.add_parser("updatetest", help="a package updated to a newer one from the app's own options, in a headless Gamescope")
    updated.add_argument("system", choices=sorted(update_test.PACKAGES))
    updated.add_argument("--keep", action="store_true", help="the two test packages as an earlier run built them")
    updated.add_argument("--jobs", type=int, default=0, help="parallel build jobs; ninja's own count without it")
    updated.add_argument("--live", metavar="VERSION", help="update --old to this version, public now, instead of one test package to another")
    updated.add_argument("--old", type=Path, help="with --live: a downloaded package of an earlier release, or one made with --test-version alone")
    updated.set_defaults(run=run_update_test)
    kitted = commands.add_parser("kit", help="write the folder the app's own setup (app/setup/) reads: the sets, tables, built patches, names and glyphs")
    kitted.add_argument("--out", type=Path, default=config.REPO / "build" / "kit", help="the folder to make (default: build/kit)")
    kitted.set_defaults(run=write_kit)
    fetched = commands.add_parser("sources", help="clone the checkouts a package is built from that this machine lacks, each at its pinned revision")
    fetched.set_defaults(run=fetch_sources)
    probe = commands.add_parser("inputtest", help="the windowed app in a headless Gamescope, driven by real key and mouse events and the app's test pad")
    probe.add_argument("scenario", choices=sorted(input_test.SCENARIOS))
    probe.set_defaults(run=input_check)
    told = commands.add_parser("achievements", help="check both games' achievements and write them as RecompLauncher's website takes them")
    told.add_argument("out", type=Path, help="the JSON file to write")
    told.set_defaults(run=achievement_list)
    earned = commands.add_parser("achievementtest", help="every achievement of a game earned in the harness by its condition turning true, and none by loading that file")
    earned.add_argument("game", choices=sorted(games.TITLES))
    earned.set_defaults(run=achievement_check)
    tried = commands.add_parser("trial", help="a packaged or installed app for a while in a headless Gamescope, silent, on a copy of its data")
    tried.add_argument("program", type=Path, help="the app's own program, such as <package>/zelda3d-revamped")
    tried.add_argument("words", nargs="*", help="its arguments, after --: -- --play oot3d")
    tried.add_argument("--data", type=Path, help="the user folder to copy for the run; an empty one without it")
    tried.add_argument("--seconds", type=float, default=60.0, help="how long it runs (default: 60)")
    tried.add_argument("--out", type=Path, default=config.REPO / "scratch" / "trial", help="the run's folder (default: scratch/trial)")
    tried.set_defaults(run=try_app)
    checks = commands.add_parser("packcheck", help="list the installed texture pack's images that sit off the game's layout of a run's dumped textures, worst first, with edge overlays")
    checks.add_argument("game", choices=["oot3d", "mm3d"])
    checks.add_argument("dump", type=Path, help="a texture dump: scratch/harness/<game>/Azahar/dump/textures after a run with --dump-textures --no-textures")
    checks.add_argument("--out", type=Path, default=Path("scratch/packcheck"), help="where the overlays go (default: scratch/packcheck)")
    checks.add_argument("--worst", type=int, default=12, help="how many overlays to write (default: 12)")
    checks.set_defaults(run=check_pack)
    links = commands.add_parser("shortcut", help="add the desktop shortcut that opens the app's title picker")
    links.add_argument("--host", help="install the app, the sets and its saves on this ssh host instead, in Games/z3d of its home folder")
    links.set_defaults(run=install_shortcuts)
    args = parser.parse_args()
    args.run(args)
