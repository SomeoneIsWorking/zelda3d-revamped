// OoT3D USA guest layout (code.bin md5 20c7ec62...): addresses and offsets come from decomp/oot3d.
#pragma once

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

inline constexpr int32_t kGameModeNormal = 0;
inline constexpr int32_t kGameModeTitle = 1;
inline constexpr int32_t kGameModeFileSelect = 2;
inline constexpr int32_t kGameModeBossGallery = 4;
inline constexpr int32_t kFileNumDebug = 0xFEDC;

// sceneLoadFlag: 20 asks for an outgoing scene transition; -20 is the incoming fade, 0 none.
inline constexpr int8_t kTransitionStart = 20;
inline constexpr uint32_t kButtonSelect = 1U << 2;
inline constexpr uint32_t kButtonStart = 1U << 3;
// What skips a cutscene or a held scene: Start, and the D-pad's Up, which the app's pad presses
// for its Menu button and the keyboard for Tab in play (Verb::ItemScreen, app/src/pad_input.cpp
// kGames). The patch tells the app it is in play whenever no menu is up (gHud.state
// HUD_STATE_GAMEPLAY, slot_items.cpp), which holds in every cutscene, so a pad's Start never
// reaches the game as Start there.
inline constexpr uint32_t kButtonsSkip = kButtonStart | kButtonUp;

inline constexpr uint8_t kCsStateSetup = 1;
inline constexpr uint8_t kCsStateRunning = 2;

// R_UPDATE_RATE is SREG(30): the frame-rate divisor.
inline constexpr uint32_t kUpdateRate = kGameInfoData + sizeof(int16_t) * (kRegsPerGroup + 30);

// The touch screen's size and the top screen's width, in pixels. A page that takes the whole
// picture has the touch screen in its middle: the canvas spans x -kWideMargin to
// 320 + kWideMargin, and the view (common/view.hpp) goes on past it (one_screen.cpp).
inline constexpr float kTouchWidth = 320.0F;
inline constexpr float kTouchHeight = 240.0F;
inline constexpr float kTopWidth = 400.0F;
inline constexpr float kWideMargin = (kTopWidth - kTouchWidth) / 2;

// TEXT_STATE_CHOICE
inline constexpr int32_t kMessageStateChoice = 4;

// The buttons the play state has held and pressed this tick, each word through `change`.
template <typename Change> void changePlayInput(void *play, Change change) {
  constexpr uint32_t kFields[] = {kPlayInputHeld, kPlayInputPressed};
  for (const uint32_t field : kFields) {
    guest::write<uint32_t>(play, field, change(guest::read<uint32_t>(play, field)));
  }
}

// The player actor, the first of its category's list.
inline uintptr_t playerOf(const void *play) {
  return guest::read<uintptr_t>(play, kPlayActorCtx + kActorCtxLists +
                                          kActorCatPlayer * kActorListEntrySize + kActorListHead);
}

} // namespace z3dmods::oot3d
