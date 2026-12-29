---
id: 0136
title: "Playing in German and Italian, from a European dump"
status: planned
created: 2026-12-29
---

# Playing in German and Italian, from a European dump

On hold, 2026-12-29: no European copy is at hand to build or test it with, and none is downloaded. It can go on when
somebody who owns one can dump it here.

Players ask for the European languages (RecompLauncher report 238022). The USA dumps hold English, French and Spanish,
which the Language option chooses; German and Italian texts are only in the European dumps. This is a study: nothing is
built, and when it is built is the user's to say.

## What the USA dumps say
Read from the code and files of the two USA dumps we support. The addresses are theirs.

| | OoT3D | MM3D |
|---|---|---|
| The code knows the European languages | Yes: `message/eu/eu.qm`, `menu/03_EU_GERMAN`, `menu/08_EU_ITALIAN`, `misc/eu/<language>` | Yes: `message/eu/eug.gmsg`, `eui.gmsg` and the rest, languages `EU_German`, `EU_Italian` |
| How it picks one | 0x419EB8: the USA region gives language 1, 5 or 7, every other region 1. German is 3 and Italian 8 | 0x135444: a table by region; the European one gives German 5 and Italian 8 |
| Pictures of words in the USA files | `menu/` has them for German and Italian; `misc/eu` is missing | `menu/daytelop` and `menu/savedata_maintainer` have them; `layout/EU_*` is missing |
| Texts in the USA files | None | None |
| Font | `message/us/ltn16.qbf` has all of Latin-1, so every letter of both languages; the European one has its own path | `message/ltn16.gzf`, one for all of them |

## Way 1: the European files over the USA code
The player gives the USA dump and a European one; the setup takes the missing folders out of the second and adds them
to the set, as it adds its own files.
- OoT3D: a guest patch at the language's choice (0x419EB8) returns 3 or 8. MM3D: the core reports the European region
  (its `region_value` setting), or the same kind of patch at 0x135444. A patch is the narrower change: the region is also read
  elsewhere, which would have to be looked through first.
- The setup accepts European dumps as a source of language files only, and checks them by hash.
- Our own texts need both languages: `sets/text/` (the edits of the games' texts), `patch/<game>/menu_text.toml` and the A
  button's words cut from the pictures (`words` in the game's tables). The edits name messages by number, so the European numbers are to be compared with the
  USA's before anything else.
- The Language option offers the two only where the set has them.
- Everything else (patches, mods, saves, achievements) stays as it is, the code being the USA one.

## Way 2: the European code
A second game to support for each title: its own addresses for every hook and symbol of `patch/`, its own decomp build, layout maps,
debug places, achievement addresses and set, and every test run twice. It would let a player who has only a European dump
play, which way 1 does not.

## Which
Way 1 for the languages: the USA code already has the paths, so the work is the setup's and the translations'. Way 2 only
if playing from a European dump alone is wanted, which is another request.

## Not known yet
No European dump was at hand, so these are open, in the order they decide the work:
1. Whether the European message files have the USA's numbers and control codes, and fit the memory the USA code gives them.
2. Whether the European pictures have the USA's layouts: our wide menus and the prompts' sheet cut them by place.
3. Whether other code asks for the region and would mix the two (the title logo, the hint films, the save's notice).
