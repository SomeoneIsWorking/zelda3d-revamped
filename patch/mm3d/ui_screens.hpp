// The touch screen's screens (decomp docs/ui.md): the one up, and changing to another.
#pragma once

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d::screens {

// gUiScreens[index] (UI_SCREEN_*).
inline const uint8_t *at(uint32_t index) {
  return guest::read<const uint8_t *>(kUiScreens + index * sizeof(uint32_t));
}

inline const uint8_t *active() {
  return guest::read<const uint8_t *>(kUiScreenContext + kUiActiveScreen);
}

// The running game state: the play state in play, null between states.
inline uint8_t *gameState() {
  const uint8_t *owner = guest::read<const uint8_t *>(kUiScreenContext + kUiOwner);
  return owner == nullptr ? nullptr : guest::read<uint8_t *>(owner, kUiOwnerGameState);
}

// A change asked for in the menus' step, the context's from its next step on (pause_menu.cpp).
extern const uint8_t *heldChange;

inline bool changing() {
  return heldChange != nullptr ||
         guest::read<const uint8_t *>(kUiScreenContext + kUiNextScreen) != nullptr;
}

// Asks for gUiScreens[index]; the context changes to it at its next update.
inline void change(uint32_t index) {
  guest::write(reinterpret_cast<uint8_t *>(kUiScreenContext), kUiNextScreen, at(index));
}

} // namespace z3dmods::mm3d::screens
