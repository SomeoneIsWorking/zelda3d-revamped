// MM3D guest layout of Project Restoration v110 code (the 1.0 layout), baked over USA Rev 1:
// addresses and offsets come from decomp/mm3d.
#pragma once

#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// CommonData.setup: 1 on the title screen (whose demo is a play-state cutscene), 0 in play.
inline constexpr int32_t kGameModeNormal = 0;

// transitionTrigger: 20 asks for an outgoing scene transition (the interpreter's end check).
inline constexpr int8_t kTransitionStart = 20;

inline constexpr uint8_t kCsStateSetup = 1;
inline constexpr uint8_t kCsStateRunning = 2;

// What skips a cutscene or a scene: Start, or Select, which is what the app makes of a pad's
// Start in play (pad_input.cpp kGames: the Items screen). The patch tells the app it is in play
// in every cutscene, so a pad's Start never reaches the game as Start there.
inline constexpr uint32_t kButtonsSkip = kButtonStart | kButtonSelect;

// Message_GetState() with no text box up, and while a choice waits for the player
inline constexpr int32_t kMessageStateNone = 0;
inline constexpr int32_t kMessageStateChoice = 4;

} // namespace z3dmods::mm3d
