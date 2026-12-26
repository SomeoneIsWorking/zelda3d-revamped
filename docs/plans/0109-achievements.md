---
id: 0109
title: "Achievements for both games"
status: in-progress
created: 2026-12-24
---

# Achievements for both games

Asked 2026-12-24 on GitHub (issue 3): achievement sets for both games in RecompLauncher, as a reason to play them
again. The maintainer likes the idea.

## What was found

- RecompLauncher's own system is [RecompAchievements](https://github.com/elripalda/RecompAchievements): a small C99
  library the game links. The game sends named events, the launcher shows, keeps and syncs. Started without the launcher
  it does nothing. It is young (list format 1), so it is pinned by revision.
- Its licence is its own text. Section 2 lets an open-source game use the library under the game's own licence, which
  this one is. Section 3 keeps launchers out without written permission: nothing of theirs (library, list format,
  channel) may reach openSU. So the master list and its file are this project's own, and theirs is written from it.
- RetroAchievements knows the 3DS as an inactive system and has no set for either game; its Nintendo 64 sets belong to
  other ROMs and other memory. It is left out, and none of its texts or pictures are used.
- openSU reads a list of the game's own: the path is in `OPENSU_ACHIEVEMENTS_FILE`, the file is
  `{"achievements": [{id, title, text, secret, picture, lockedPicture, unlocked}]}`, written whole (a file beside it,
  then renamed) at the start and at each unlock. `unlocked` is seconds since 1970, 0 when unknown, and left out while
  locked. openSU tells one unlocked while it runs itself, so the app then shows no notice.

## Design

- **One list a game, as data:** `patch/<game>/achievements.toml`. Each has an id that never changes
  (`oot3d.first-medallion`), title, text, points (5, 10, 25 or 50), kind (story, win, missable, bonus), `secret`, and a
  condition on the game's own save and state in the decomp's names, as `hud.toml` names what the HUD reads. The kit
  carries it as JSON.
- **One watcher in the app** (`Achievements`): once a frame in play it reads the conditions. One is earned when it turns
  from false to true in play. What is already true in a loaded save is marked as had earlier, with no time and no
  notice. A loaded state starts the watch over.
- **Kept by the app**, in `<user>/achievements/<game>.json`, for all save files together: id, time, and whether it was
  casual. Casual is anything after the Debug menu was used or a state loaded, until the app is started again.
- **Readers of the one list:** the RecompLauncher library (events by id, `rl_ach_event_earlier` for the ones had
  earlier, `rl_ach_casual`, `rl_ach_save_loaded`), openSU's file, and the app's own notice when neither is there.
- `z3dmods achievements` checks each condition's names, ids and points and writes RecompLauncher's list file.
- Everything can be earned offline and alone. Every text is written new.

## The sets

About 40 a game, in these groups: the story's steps and its end; the collections (hearts, songs, masks, equipment,
Gold Skulltulas, stray fairies); the side stories (the trading sequence, Anju and Kafei, the Bombers' Notebook); and a few
for skill marked bonus, so they do not stand in the way of mastering. Master Quest shares Ocarina of Time 3D's.

## Steps

1. The list's format and its check, with five achievements a game; the watcher and the app's own file. Proof: each of
   the five earned in the harness by doing it, none by loading a finished save.
2. openSU's file and the app's own notice. Proof: earned in a game openSU started, told once.
3. RecompLauncher's library, pinned in `sources.py`, and the list written for it. Proof: its own test launcher shows
   the unlocks. Putting the list on its website needs the maintainer's account there.
4. The full sets, each condition seen false and true.
5. A page in the options that shows the list, in the menu's look.

## Progress

- **Step 1 done, 2026-12-24.** Five a game, `Achievements` and `z3dmods achievementtest <game>`, which passed in both:
  each earned when its condition was written true in play and not while false; the game's own save of that file loaded
  in a second run with nothing earned gave every one as had earlier; one after Refill was casual. The conditions are
  written into the game's memory, not earned by playing to them. A loaded state is counted by the same counter as
  Refill, and was not run.
- MM3D's file select has the play state and the game mode of play, and loads the file a frame before its screen goes:
  every achievement in the file would have been earned by loading it. `playing` asks for another screen too.
- **Step 2 done but for a run under openSU, 2026-12-24.** The app's own notice with the game's art, and openSU's file:
  the same test starts its second run as openSU would and checks the file at the start, after the load (all had
  earlier) and after one is earned, and that no notice is drawn then.
- **Step 3 done but for its website, 2026-12-24.** The library is pinned and linked, and told of each one earned, had
  earlier, a file loaded and casual play. The achievement test listens in RecompLauncher's place and heard each once
  and nothing twice; RecompLauncher itself was not run. `z3dmods achievements` writes its list, 92 for both games.
- **Step 4 done, 2026-12-24.** 45 for Ocarina of Time 3D (670 points), 47 for Majora's Mask 3D (680), every one seen
  false, true, loaded and told. The endings' are earned by the game's own ending scene, started as the last boss
  starts it. With every condition written true, the menus' pages show the items the conditions name.
- **Step 5 done, 2026-12-24.** The page is in the options' System category (`inputtest achievements` on the picker for
  both games, `achievements-mm3d` over a game). It showed six whose icon the games keep wholly transparent (the songs'
  among them): they have other art now, and the achievement test asks that a picture shows something.
- **openSU reads the file, 2026-12-24.** Its session ran a hidden openSU with both games' files, written by the achievement
  test, as one list of 92: every picture on the first screen showed, and one unlocked while its stand-in for the game ran
  was told over it. This app itself was not the game it started.
- RecompLauncher itself is untested, by the maintainer's decision of 2026-12-24: it is not downloaded or run. The test
  against its channel stays.
- **Under the real openSU, 2026-12-24:** a hidden openSU started this app with Ocarina of Time 3D, one was earned (its condition
  written into memory), and openSU told it once with its picture; its page then had 1 of 45. The app drew no notice.
- Released in v0.13.0, 2026-12-24.
- **RecompLauncher's answer, passed on by the maintainer 2026-12-26:** nothing has to change on their side. A list of
  events may be for any console they know, the 3DS included; it has to name `"source": "events"` and `"console": "3ds"`,
  and give each achievement the event the app sends. A refusal after that goes to them with its message and the file.
  The list had no `console`: `z3dmods achievements` writes it now. The achievement test also asks that the events heard
  are exactly the list's, the endings' included.
- The list goes in by hand: the developer hub (recomplauncher.com/dev, signed in), the app's entry, Achievements: the
  whole file in "List (JSON)", then "Check and save"; "Live" shows it to players. Its check runs on their server only.
- The list is on RecompLauncher's website since 2026-12-26: its check took all 92 with no complaint, and it is live
  for testers, as the site puts it, at the maintainer's word. Its team looks at each list as well. v0.13.0 and later send its events.
  None has been earned by playing to it.
