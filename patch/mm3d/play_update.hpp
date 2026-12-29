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
void updateSlotItems(void *play);
// Plays a learned song list entry on the ocarina once play is back (slot_items.cpp).
void playSongFromMenu(uint32_t entry);
void updateAutosave(void *play);
// The look button answers Tatl while she calls (tatl_call.cpp).
void updateTatlCall(void *play);
void updateNotebook(void *play);
// The game's options held at the player's (common_options.cpp).
void holdCommonOptions();
// The mouse's turn the camera did not take is dropped (mouse_camera.cpp).
void dropUntakenLook();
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

} // namespace z3dmods::mm3d
