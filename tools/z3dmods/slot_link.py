"""The block a patch and the app share every frame (docs/plans/pc-controls-hud.md): the app's pad
owner writes the slots held this frame, the patch writes which pad table the game wants, what each
slot holds and when the game asks for the app's options. One layout, here: the patch gets a generated `slot_link.hpp`, and the app
the address of each field in the install's manifest (`"link"` in z3d-options.json)."""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path

SLOTS = 11
# The lawn's trail points (VideoCore::LawnTrailPoints in the core).
TRAIL = 16
# The words of a play the app carries over a boot besides its file (patch/<game>/kept_play.cpp).
KEPT_WORDS = 96
# The most answers a text has, and the letters kept of each.
ANSWERS = 4
ANSWER_LETTERS = 40
# The letters of a file's name (SaveContext.playerName).
NAME = 8


@dataclass(frozen=True)
class Field:
    name: str
    kind: str
    bytes: int
    count: int
    comment: str


FIELDS = (
    Field("held", "uint16_t", 2, 1, "app: the slots held now, bit n for slot n"),
    Field("mode", "uint8_t", 1, 1, "patch: the PadMode the game is in, written once at the end of an update: the app reads the block while the game runs"),
    Field("items", "uint8_t", 1, SLOTS, "patch: the item each slot holds, kSlotEmpty for none"),
    Field("songs", "uint8_t", 1, SLOTS, "patch: the song each slot plays plus one, 0 for none"),
    Field("lanes", "uint8_t", 1, SLOTS, "patch: the index in the game's button arrays of the item button a slot is on, 0 for none"),
    Field("beat", "uint8_t", 1, 1, "patch: one more every update, so a block nothing updates is seen"),
    Field("charge", "uint8_t", 1, SLOTS, "patch: how far a slot that must be held has been held, kSlotCharged when it plays"),
    Field("look", "int16_t", 2, 2, "app: the mouse's turn of the free camera not yet taken, right then down, in binary angles; the patch takes it and writes 0"),
    Field("draw_fraction", "float", 4, 1, "app: in an in-between's draw, how far it is from the newer tick's in ticks (t - 1); 0 in every real draw"),
    Field("options", "uint8_t", 1, 1, "patch: one more each time the game asks for the app's options in place of its own Options screen"),
    Field("device", "uint8_t", 1, 1, "app: the HostDevice the player last used, whose slots a screen that assigns them shows"),
    Field("pad_art", "uint8_t", 1, 1, "app: the PadArt of a pad's prompts"),
    Field("lawn_scene", "uint16_t", 2, 1, "patch: the scene whose lawn the marker draws, plus one; 0 for none"),
    Field("lawn_marker", "uint32_t", 4, 1, "patch: the GPU address of the lawn marker's positions; 0 before it is made"),
    Field("lawn_ticks", "float", 4, 1, "patch: at the marker's draw, the ticks played plus draw_fraction"),
    Field("lawn_eye", "float", 4, 3, "patch: View.eye at the marker's draw"),
    Field("lawn_at", "float", 4, 3, "patch: View.lookAt at the marker's draw"),
    Field("lawn_trail", "float", 4, 4 * TRAIL, "patch: at the marker's draw, the points the lawn bends from: x, y, z, how hard 0 to 1"),
    Field("ivy_marker", "uint32_t", 4, 1, "patch: the GPU address of the ivy marker's positions; 0 when there is none; its draws read the lawn's ticks, eye and at"),
    Field("slots_drawn", "uint8_t", 1, 1, "patch: 1 while the screen that assigns slots draws them itself, so the app draws none over it"),
    Field("screen_up", "uint8_t", 1, 1, "patch: 1 while a pause screen is up, which B closes: Escape closes it in place of opening the app's options"),
    Field("text_up", "uint8_t", 1, 1, "patch: 1 while a text box is up, which can lie anywhere on the screen: the app's HUD keeps only its counters"),
    Field("ocarina", "uint8_t", 1, 1, "patch: the OcarinaState, for the app's ocarina screen"),
    Field("ocarina_notes", "uint8_t", 1, 1, "patch: the notes that sound while the ocarina is out, bit n for note n, 0 to 4 low to high"),
    Field("song_put", "uint8_t", 1, 2, "app: a song to put on a slot: its row of the song table plus one, then the slot; the patch does it and writes 0"),
    Field("answers", "uint8_t", 1, 1, "patch: how many answers the text that is up waits for one of, 0 for none"),
    Field("answer_rows", "float", 4, 2, "patch: with answers, the middle of the first one's row on the top screen, from its top, and how much lower the next is"),
    Field("answer_on", "uint8_t", 1, 1, "patch: with answers, the one the game's cursor is on"),
    Field("answer_text", "uint16_t", 2, ANSWERS * ANSWER_LETTERS, "patch: with answers, the words of each in UTF-16, 0 after their end"),
    Field("answer", "uint8_t", 1, 1, "app: the answer the player tapped, plus one; the patch gives it and writes 0"),
    Field("ivy_table", "uint8_t", 1, 1, "patch: which of the scene's ivy tables the ivy marker draws: 0 none, 1 its ivy (romfs ivy/<scene>.bin), 2 its hanging stems alone (ivy/hang/<scene>.bin)"),
    Field("vine_style", "uint8_t", 1, 1, "patch: how the climbing vines are drawn, the player's choice (VineStyle, app/src/vine_host.hpp): 0 the card alone, 1 ivy"),
    Field("debug_state", "uint8_t", 1, 1, "patch: the DebugState of the last play update: whether the Debug menu's requests can be carried out now, or why not"),
    Field("debug_ask", "uint8_t", 1, 1, "app: the DebugAsk the Debug menu wants carried out; the patch does it in its next update if it can and writes 0"),
    Field("debug_value", "uint16_t", 2, 2, "app: the ask's values: a warp's entrance; a time's clock, then its day (0 keeps the day); a file's number, from 0"),
    Field("song_table", "uint32_t", 4, 1, "patch: the game's song table, SONG_ROW bytes a row: a count, then the notes, 0 to 4 low to high"),
    Field("learned_songs", "uint32_t", 4, 1, "patch: while the ocarina takes the player's notes, the table's rows that are learned songs, bit n for row n; 0 otherwise"),
    Field("grave_songs", "uint32_t", 4, 1, "patch: the rows whose song does what cannot be undone, so the app has to be surer of them"),
    Field("skippable", "uint8_t", 1, 1, "patch: 1 while Start skips what is on: a scripted cutscene, or a scene the game holds the player in"),
    Field("tap_skips", "uint8_t", 1, 1, "patch: 1 while a tap anywhere on the screen does what Start does: a mask's transformation"),
    Field("loading", "uint8_t", 1, 1, "patch: the AreaLoading: whether the next area loads, and whether the last picture stays up meanwhile"),
    Field("heard_song", "uint8_t", 1, 1, "app: the row, plus one, of the song it heard the player sing; the patch plays it and writes 0"),
    Field("view", "float", 4, 2, "app: how much the picture is to show of the plane around the top screen's 400x240, the window's shape: across and down"),
    Field("view_safe", "float", 4, 4, "app: what cutouts and system bars cover of the view, in its pixels: from the left, the top, the right and the foot"),
    Field("view_drawn", "float", 4, 2, "patch: the view the last picture was made with"),
    Field("stylus", "float", 4, 2, "app: where the stylus is, in the touch screen's pixels, also past its edges, where the game's own is kept inside"),
    Field("name_entry", "uint8_t", 1, 1, "patch: the NameEntry: what file select takes from a real keyboard for a new file's name"),
    Field("name_typed", "uint16_t", 2, 1, "app: a character typed for name_entry in UTF-16, Backspace, Enter and Escape among them; the patch takes it and writes 0"),
    Field("name_screen", "uint8_t", 1, 1, "app: 1 when it draws the keyboard for a new file's name, so the console's stays away"),
    Field("name_asked", "uint8_t", 1, 1, "patch: 1 while file select waits for a new file's name"),
    Field("name_answer", "uint8_t", 1, 1, "app: the NameAnswer; the patch takes it and writes 0"),
    Field("name", "uint16_t", 2, NAME, "app: with NameAnswer Given, the name in UTF-16, 0 after its end"),
    Field("kept_file", "uint32_t", 4, 1, "patch: where the played file's bytes go through (kept_play.cpp): a Keep leaves them there, a Return takes them from there; 0 before any play update"),
    Field("kept_size", "uint32_t", 4, 1, "patch: how many bytes a Keep left at kept_file; the app writes 0 before it asks, and 0 after says it could not be done yet"),
    Field("kept_place", "uint32_t", 4, KEPT_WORDS, "patch: with kept_file, what of the play the file does not hold, for the patch alone: the app only carries it"),
)
# Fields only OoT3D's patch uses, left out of the other manifests: the app offers Picture shape where it finds the shape's,
# says whose buttons a pad has where the patch draws its prompts by it,
# and types on the game's own keyboard for a new file's name where it finds that keyboard's.
OOT3D_FIELDS = ("pad_art", "view", "view_safe", "view_drawn", "stylus", "name_entry", "name_typed")
# And MM3D's: the app draws the keyboard for a new file's name where it finds these (the game asks the console's).
MM3D_FIELDS = ("tap_skips", "name_screen", "name_asked", "name_answer", "name")
# A row of either game's song table (OCARINA_SONG_BUTTONS_SIZE).
SONG_ROW = 9

# PadMode, in the app's order (app/src/pad_input.hpp).
MODES = ("ByName", "Play", "Assign", "Menu")
# HostDevice, in the app's order (app/src/pad_input.hpp).
DEVICES = ("Pad", "Keyboard", "Touch")
# PadArt, in the app's order (app/src/button_icons.hpp).
PAD_ARTS = ("Xbox", "PlayStation")
# DebugState and DebugAsk, in the app's order (app/src/debug_tools.hpp). NotInPlay is 0, what the
# block holds before any play update.
DEBUG_STATES = ("NotInPlay", "Ready", "Cutscene", "SceneChange", "Busy", "Down")
# NameEntry, in the app's order (app/src/typed_name.hpp): nothing, letters, or a question's answer.
NAME_ENTRIES = ("None", "Letters", "Answer")
# NameAnswer, in the app's order (app/src/asked_name.hpp).
NAME_ANSWERS = ("None", "Given", "Cancelled")
# OcarinaState, in the app's order (app/src/slot_link.hpp): put away; the player plays freely; the
# player plays what is asked for; somebody else plays.
OCARINA_STATES = ("Away", "Free", "Asked", "Heard")
DEBUG_ASKS = ("None", "Warp", "Refill", "Time", "File", "Keep", "Return")


def _offsets() -> dict[str, int]:
    offsets, at = {}, 0
    for field in FIELDS:
        at = (at + field.bytes - 1) // field.bytes * field.bytes
        offsets[field.name] = at
        at += field.bytes * field.count
    return offsets


def generate(out: Path) -> Path:
    """The patch's view: `slotLink()` is the block; link.ld gives `.link` its own section."""
    lines = ["// Generated by tools/z3dmods/slot_link.py; do not edit.", "#pragma once", "",
             "#include <stddef.h>", "#include <stdint.h>", "", "namespace z3dmods {", "",
             f"inline constexpr uint32_t kSlotCount = {SLOTS};",
             f"inline constexpr int32_t kAnswersMost = {ANSWERS};",
             f"inline constexpr int32_t kAnswerLetters = {ANSWER_LETTERS};",
             "inline constexpr uint8_t kSlotEmpty = 0xFF;",
             "inline constexpr uint8_t kSlotCharged = 0xFF;", "",
             "enum class PadMode : uint8_t { " + ", ".join(MODES) + " };",
             "enum class HostDevice : uint8_t { " + ", ".join(DEVICES) + " };",
             "enum class PadArt : uint8_t { " + ", ".join(PAD_ARTS) + " };",
             "enum class DebugState : uint8_t { " + ", ".join(DEBUG_STATES) + " };",
             "enum class NameEntry : uint8_t { " + ", ".join(NAME_ENTRIES) + " };",
             "enum class NameAnswer : uint8_t { " + ", ".join(NAME_ANSWERS) + " };",
             "enum class OcarinaState : uint8_t { " + ", ".join(OCARINA_STATES) + " };",
             "enum class DebugAsk : uint8_t { " + ", ".join(DEBUG_ASKS) + " };", "", "struct SlotLink {"]
    for field in FIELDS:
        array = f"[{field.count}]" if field.count > 1 else ""
        lines.append(f"  {field.kind} {field.name}{array}; // {field.comment}")
    lines += ["};"]
    lines += [f"static_assert(offsetof(SlotLink, {name}) == {offset});" for name, offset in _offsets().items()]
    lines += ["", '[[gnu::section(".link"), gnu::used]] inline constinit volatile SlotLink slotLinkBlock{};', "",
              "inline volatile SlotLink &slotLink() {", "  return slotLinkBlock;", "}", "",
              "} // namespace z3dmods", ""]
    out.mkdir(parents=True, exist_ok=True)
    header = out / "slot_link.hpp"
    header.write_text("\n".join(lines))
    return header


def manifest(address: int) -> dict[str, int]:
    """Each field's guest address, and how many slots there are."""
    return {name: address + offset for name, offset in _offsets().items()} | {"slots": SLOTS, "trail": TRAIL, "song_row": SONG_ROW, "kept_words": KEPT_WORDS, "answers_most": ANSWERS, "answer_letters": ANSWER_LETTERS}
