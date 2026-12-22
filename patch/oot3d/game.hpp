// OoT3D USA guest layout (code.bin md5 20c7ec62...): addresses and offsets come from decomp/oot3d.
#pragma once

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

inline constexpr int32_t kGameModeNormal = 0;
inline constexpr int32_t kGameModeFileSelect = 2;
inline constexpr int32_t kFileNumDebug = 0xFEDC;

// sceneLoadFlag: 20 asks for an outgoing scene transition; -20 is the incoming fade, 0 none.
inline constexpr int8_t kTransitionStart = 20;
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

// The touch screen's width and the top screen's, in pixels. While a
// menu is widened the touch screen's projection spans x -kWideMargin to 320 + kWideMargin
// (top_touch_screen.cpp).
inline constexpr float kTouchWidth = 320.0F;
inline constexpr float kTopWidth = 400.0F;
inline constexpr float kWideMargin = (kTopWidth - kTouchWidth) / 2;

// The One Screen 891b60e's Presentation_FadePrimitive: the game's fade primitive, its lane-6 fills
// kept for the top screen's pass.
inline constexpr uintptr_t kBaseFadePrimitive = 0x616B9C;

// TEXT_STATE_CHOICE
inline constexpr int32_t kMessageStateChoice = 4;

// The player actor, the first of its category's list.
inline uintptr_t playerOf(const void *play) {
  return guest::read<uintptr_t>(play, kPlayActorCtx + kActorCtxLists +
                                          kActorCatPlayer * kActorListEntrySize + kActorListHead);
}

} // namespace z3dmods::oot3d
