// Play_Update overridden (play_update.cpp): what runs once per play frame before the game's own.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// Whether a text box is up.
bool textUp(void *play);

// Plain play: no cutscene, scene change or text box, the HUD up.
bool inPlainPlay(void *play);
// Link's actor, or null while the scene has none.
const void *playerOf(const void *play);

// The Debug menu's requests: first, so a warp asks before the game's update (debug_tools.cpp).
void updateDebugTools(void *play);
// The play kept over a boot of the game (kept_play.cpp): where its file goes through said each
// update, and what a return owes once Link is `ready`; what the app asks for as an option that the
// game reads as it boots changes, to keep this play and, from the next boot's title, to go back.
void updateKeptPlay(void *play, bool ready);
void keepPlay(void *play);
void returnToPlay(void *play);
// A file of the card loaded and started, from the title (debug_tools.cpp).
void loadFile(void *play, int32_t file);
// Called at the start of Play_SaveAtStatue (hooks.s, slot_items.cpp).
void beforeSave();
void updateSlotItems(void *play);
// A text's answer the player tapped, given (text_answer.cpp).
void answerText(void *play);
// Plays a learned song list entry on the ocarina once play is back (slot_items.cpp).
void playSongFromMenu(uint32_t entry);
// The arrows on the buttons and in the slots changed for others, both inventory slots (arrows.cpp).
void changeSlotArrows(uint8_t from, uint8_t to);
void updateAutosave(void *play);
// The Song of Time was played: if it restarts the cycle, that is saved (autosave.cpp).
void songOfTimePlayed();
void updateNotebook(void *play);
// One of the game's system sounds, and the one before the title screen (sound.cpp).
void playSound(uint32_t sound);
void soundTitle();
// The game's options held at the player's (common_options.cpp).
void holdCommonOptions();
// The mouse's turn the camera did not take is dropped (mouse_camera.cpp).
void dropUntakenLook();
// The free camera while Link plays the ocarina, once the stick or the mouse asks for it.
void freeOcarinaView(void *play);
// The cutscene skip's press let go once no script has run for a while (cutscene_skip.cpp).
void updateCutsceneSkip();
// After a tick: whether the cutscene skip runs another in this frame.
bool cutsceneSkipTick();
// The scene skip's press goes on through a script it read its way to.
void joinCutsceneSkip();
// After a tick: whether the scene skip runs another in this frame.
bool sceneSkipTick(void *play, bool scriptSkipped);
// Whether Start skips what is on: a script, or a scene the game holds Link in.
bool sceneSkippable(void *play);
// Whether that tick stopped reading texts at a script.
bool sceneSkipReachedScript();
// Between two of a skip's ticks: what the frame runs besides Play_Update (scene_skip.cpp).
void betweenTicks(void *play);
// Waits for the objects asked for, as the game does between two frames, a second at most.
void waitForObjects(void *play);
// Whether the cutscene skip's button is down, with the skip on.
bool skipAsked(const void *play);

// A transformation mask's change of Link (form_change.cpp): under way; before a tick, `skips` with
// the skip's button; and after `ticks` of a frame, whether another is to run in it.
bool formChanging(const void *play);
void beforeFormChange(void *play, bool skips);
bool changeForm(void *play, uint32_t ticks);

// Around the game's update: the action button's word where the game has none (action_word.cpp).
void beforeActionWord(void *play);
void afterActionWord(void *play);

// Around the game's update: the way to the next area shortened, with the option (area_change.cpp).
void beforeAreaChange(void *play);
void afterAreaChange(void *play);

// After the game's update: the Great Fairy's Mask's hair (mask_hair.cpp).
void moveMaskHair(void *play);

// Around a tick after the Inverted Song of Time: false when the clock runs as usual
// (slow_time.cpp).
bool slowClock();
void restoreClock();

} // namespace z3dmods::mm3d
