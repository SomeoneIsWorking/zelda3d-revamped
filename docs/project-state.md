# Project state

## Comparison baseline

The games on a 3DS or stock Azahar: 30 fps, two screens, touch menus, 3DS buttons, flat painted
stairs, unskippable cutscenes and chest openings.

## Current focus

S001 to S007, the user's active list, 2026-12-05 (Fedora): the active issues they
named from memory. The rest is not active until the user raises it.

S016 and S017, 2026-12-17 (Fedora): the user asked for the Windows and macOS packages on a
release; only the Linux AppImage was published. 2026-12-18: v0.8.5 carries the Windows zip; v0.8.6
carries Linux, Windows and macOS under the new names; Android is left (S018). The user asked the same day
that the rename to zelda3d-revamped reach every name the player sees, the saves folder `z3d` kept.

S018, 2026-12-22 (Fedora): the user asked for the touch UI and Android, tested on the tablet.

## Capability inventory

| ID | Capability or outcome | State | Record |
|---|---|---|---|
| S001 | Redesigned single-screen UI (the one in progress) | verified: MM3D's notebook UI; both games' single-screen pause menus, the only ones offered since 2026-12-22 (plans/0094; the games' own stay behind a hidden option), tabs drawn by the game with mouse clicks, ammo in words, the moved item and equip flight, A on Songs plays through the slot holding the song (2026-12-08) | docs/plans/single-screen-menu-mockups.md, docs/plans/mm3d-notebook-quest-ui.md, docs/plans/mm3d-single-screen.md, docs/plans/oot3d-single-screen.md |
| S002 | Interpolation missing in some scenes (crawlspace and every camera the draw runs blended; Dodongo's Cavern's distortion, the Fire Temple's torch lights and the Water Temple's ripples and bubbles, Hyrule Field's lawn presses and MM3D's soft sprites blended 2026-12-09; every listed scene scanned, Snowhead's plume and MM3D's countdown digits left; gaps in the plan's last entry) | partial | docs/plans/replay-interpolation.md, docs/issues/oot3d-crawl-camera-not-interpolated.md |
| S003 | 3D vines | partial: the Deku Tree's climbing walls in the player's choice (options menu "Climbing vines": the card with its joins fixed, or by default ivy grown over the card with its painting hidden; the relief and the designed bark vines removed 2026-12-10), drawn by the host GPU, switched live (2026-12-08); every other climbable vine wall in OoT3D (Dodongo's Cavern, Jabu-Jabu, the Forest Temple, Kokiri Forest, Gerudo's Fortress, Hyrule Castle) in the same choices, and the Deku Tree's hanging stems hanging in 3D in all of them (2026-12-09); MM3D's one climbable vine (Road to the Southern Swamp) is still a card: MM3D has no marker or lawn machinery yet | docs/plans/3d-vegetation.md, docs/issues/deku-vines.md |
| S004 | More skips, such as the chest opening | partial: Start scene skip verified for chests (both games, MM3D's item camera ending as watching), doors (an MM3D door between rooms, OoT3D's small-key door and Forest Temple boss door), switches' looks (both games; Ikana Castle's runs into a scripted cutscene, a second Start) and MM3D's mask transformation (loads now finish inside the skip), 2026-12-08; actor looks not shown yet | docs/plans/scene-skip.md |
| S005 | More misaligned chest textures to fix | verified: OoT3D's treasure chest, small and big, on the game's layout, and open, the rims round the lid and body drawn as pale wood where the pack drew stone (Deku Tree big chest at scale 9, 2026-12-08); the boss key chest and MM3D's gold and boss chests are not in the packs, MM3D's brown chest already fits; left: the pack's own art (the latch's lower plate, the end caps' arch) | docs/issues/chest-textures.md |
| S006 | Faster climbing, pushing and crawling mods | verified: block push, ladder climb (2026-12-08) and crawl (0091, 2026-12-22) twice as fast, each an option; the castle crates too (0087); vine wall and ledge pull-up not shown | docs/plans/oot3d-faster-push-climb.md |
| S007 | Lawn bending underfoot too strong (it read as a tank rolling over the grass); the first fix overshot to no visible bend | verified: separate footprints, run lb-final against lb-base2 | docs/issues/0001-lawn-bend-too-strong.md |
| S008 | Both games in one app, title picker, setup from the player's files | verified | README, docs/plans/title-stage.md, docs/plans/setup-in-app.md; the title screen is the setup, a game without a dump a turning box with question marks (0152, inputtest `title-setup`) |
| S009 | 60 fps replay interpolation (G002) | partial | S002, docs/plans/replay-interpolation.md |
| S010 | Press-Start cutscene skip, both games | partial: skips work, the fixes for scenes ending without Start (0082), actors left behind (0071), a softlock (0072) and joined scenes (0088) seen 2026-12-22; what is left is in the plan | docs/plans/cutscene-skip.md |
| S011 | Stepped stairs | partial: verified but for seven OoT3D flights added 2026-12-22, not yet seen in the game (0078) | docs/plans/oot3d-stairs.md |
| S012 | PC controls, Xbox and PlayStation glyphs, mouse camera and aim, free camera | partial: both sticks and the mouse aim evenly, the left button shoots and the right takes up and leaves the aim (0163), the aiming arm no longer flickers in fast turns, not yet seen on the Mac (issue 0099); the gyro toggles are left | docs/plans/pc-controls-hud.md, docs/plans/xbox-glyphs.md, docs/plans/0137-playstation-button-pictures.md (not yet seen with a real PlayStation pad), docs/plans/pad-features.md (gyro toggles left) |
| S013 | Quick Text and autosave | verified | docs/plans/oot3d-qol.md, docs/plans/mm3d-qol.md |
| S014 | 3D grass (host lawn, sway, bending) | verified | S007, docs/plans/3d-vegetation.md |
| S015 | High-resolution HUD | partial | docs/plans/hires-hud.md (MM3D's uncovered sheets) |
| S016 | Linux and macOS releases | partial: both on v0.20.3, whose AppImage sets up both games and plays a saved Majora game on the PC (0188); v0.15.1's games ran from its trial AppImage on the Ally with no more than 5 late pictures in 10 s (0139); v0.14.1's AppImage passed `first-run-appimage` there; v0.14.0's passed the AppImage catalog's test (0117), and v0.13.0 updated itself to that from the public page (0107); v0.11.1's macOS app sets up and plays both games on a Mac, and v0.12.1's starts there to the picker and finds itself the newest (Updates page, macOS 26.7.3); the macOS zip is built by the workflow's `macos` job on a hosted runner (macos-26); the macOS app updates itself from v0.14.1 on, seen between two test versions (0123); not tried there: sound, a real gamepad, the first-open approval (2026-12-24) | docs/releases, docs/plans/packed-app.md |
| S017 | Windows release | partial: on v0.20.3, built by the workflow; v0.15.1's trial zip sets up and starts both games under Wine as a user named Łukasz, v0.14.1's also went back to the picker between them, and v0.13.0 updated itself to v0.14.0 from the public page there (0107) (2026-12-25). Not run on a real Windows PC | docs/plans/all-platforms.md |
| S018 | Android, played by touch | partial: both games start and play by touch on a phone; Majora's Mask 3D stutters there (0139); going on after Android ended the app shown on the PC and the Ally in both games, not on Android yet (0169) | docs/plans/0092-android-and-touch.md, docs/issues/0172-the-touch-buttons-are-all-over-the-place.md |
| S019 | Real shadows | missing | docs/plans/real-shadows.md |
| S020 | Smooth ground where faces join | missing | docs/plans/smooth-ground.md |
| S021 | Patches as function overrides | partial | docs/plans/overrides-not-patches.md, docs/plans/single-screen-overrides.md |
| S022 | A debug menu (asked after the user asked how to debug warp) | verified: the options' Debug category in both games: Warp to 57 OoT3D and 52 MM3D places checked against the game's entrance tables, refused outside plain play with the reason; Refill; Time; one saved state a game (input tests debug, debug-mm3d, 2026-12-08); child/adult not offered | docs/app.md "Debug" |
| S023 | OoT3D: a save resumes where Link stood (option "Resume at the saved place", on) | verified: Kokiri Forest and the Deku Tree's room 5 after Quit and a restart, option off gives the game's restart, boss rooms fall back (harness, 2026-12-15) | docs/plans/oot3d-resume-where-saved.md |
| S024 | Achievements for both games, told on the screen, to openSU and to RecompLauncher | partial: 45 and 47, each seen false, true, loaded and told (`achievementtest`), one under the real openSU (2026-12-24); none earned by playing to it, RecompLauncher itself untested by the maintainer's decision | docs/plans/0109-achievements.md |
| S025 | Fast-forward in both games: 2x, 3x or 4x, switched by a key, the pad or a touch button | partial: seen in OoT3D at 2x by all three (2027-01-01); its sound not yet heard | docs/plans/0192-fast-forward.md |
