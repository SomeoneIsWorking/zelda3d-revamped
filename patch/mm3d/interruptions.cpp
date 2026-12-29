// What calls for Link by itself here and does not in the N64 game: a Bomber with something to tell
// runs up to him wherever he is in Clock Town, and the Sheikah stone with something new shines and
// calls through the scenes at the Clock Tower.
#include "../common/guest.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's own, from hooks.s.
void idleBomberStepGame(void *bomber, void *play);
uint32_t pickBomberHintGame(void *bomber, const void *hint);
void updateHintStoneGame(void *stone, void *play);

namespace {

constinit const void *idleBomber = nullptr; // whose step runs
constinit const void *idleHint = nullptr;

// A scene, a text or an actor that holds Link.
bool heldScene(void *play) {
  const void *link = playerOf(play);
  return guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0 || textUp(play) ||
         (link != nullptr && guest::read<uint8_t>(link, kPlayerCsAction) != 0);
}

} // namespace

// EnBombers_Idle, overridden (hooks.s): without a hint he walks about and does not run after Link.
void idleBomberStep(void *bomber, void *play) {
  idleBomber = bomber;
  idleHint = guest::read<const void *>(bomber, kEnBombersHint);
  guest::write<const void *>(bomber, kEnBombersHint, nullptr);
  idleBomberStepGame(bomber, play);
  if (guest::read<const void *>(bomber, kEnBombersHint) == nullptr) {
    guest::write<const void *>(bomber, kEnBombersHint, idleHint);
  }
  idleBomber = nullptr;
}

// EnBombers_PickHint, overridden (hooks.s): but he has it to tell when Link talks to him.
uint32_t pickBomberHint(void *bomber, const void *hint) {
  return pickBomberHintGame(bomber, bomber == idleBomber ? idleHint : hint);
}

// HintStone_Update, overridden (hooks.s): in a scene its news waits.
void updateHintStone(void *stone, void *play) {
  const auto news = guest::read<uint8_t>(stone, kHintStoneNews);
  if (news != kHintStoneNew || !heldScene(play)) {
    updateHintStoneGame(stone, play);
    return;
  }
  guest::write<uint8_t>(stone, kHintStoneNews, kHintStoneSeen);
  updateHintStoneGame(stone, play);
  guest::write<uint8_t>(stone, kHintStoneNews, news);
}

} // namespace z3dmods::mm3d
