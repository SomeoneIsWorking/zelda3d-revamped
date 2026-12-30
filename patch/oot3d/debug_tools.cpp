// The options menu's Debug requests (app/src/debug_tools.hpp), carried out in the game's play
// update: each update says in the link block whether they can be now (plain play: a loaded file,
// no cutscene, scene change, text box or screen over the HUD, Link up and not held by a door or a
// chest), and does the one the app asked for if so. A warp asks for the game's own scene change to
// the entrance, as a door does; a time sets the clock and enters the scene again the same way; a
// refill fills the hearts, magic and wallet to what the file holds.
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

// TEXT_STATE_NONE

// SaveContext.dayTime from which the night lasts, and until which it lasts (the N64's
// CLOCK_TIME(18, 0) and CLOCK_TIME(6, 30)): nightFlag picks the scene's night setup as it loads.
inline constexpr uint16_t kClockTimeDusk = 0xC000;
inline constexpr uint16_t kClockTimeMorning = 0x4555;

DebugState stateOf(void *play) {
  if (guest::read<int32_t>(kSaveContext + kSaveGameMode) != kGameModeNormal) {
    return DebugState::NotInPlay;
  }
  if (guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0) {
    return DebugState::Cutscene;
  }
  if (guest::read<int8_t>(play, kPlayTransitionTrigger) != 0 ||
      guest::read<uint8_t>(play, kPlayTransitionMode) != 0) {
    return DebugState::SceneChange;
  }
  const uintptr_t player = playerOf(play);
  if (player == 0 || guest::read<int16_t>(kSaveContext + kSaveHealth) <= 0) {
    return DebugState::Down;
  }
  const auto *actor = reinterpret_cast<const void *>(player);
  if ((guest::read<uint32_t>(actor, kPlayerStateFlags1) & kPlayerStateDead) != 0) {
    return DebugState::Down;
  }
  const uint32_t hud = guest::read<uint32_t>(kHud + kHudState);
  if ((hud != kHudStateGameplay && hud != kHudStateView) || textUp() ||
      (guest::read<uint32_t>(actor, kPlayerStateFlags1) & kPlayerStateInCutscene) != 0 ||
      guest::read<uint8_t>(actor, kPlayerCsMode) != 0) {
    return DebugState::Busy;
  }
  return DebugState::Ready;
}

void warp(void *play, uint16_t entrance) {
  guest::write<int16_t>(play, kPlayNextEntrance, static_cast<int16_t>(entrance));
  guest::write<int8_t>(play, kPlayTransitionTrigger, kTransitionStart);
}

// CUR_CAPACITY(UPG_WALLET): the wallet's level in the file's upgrades, its capacity in the game's
// table.
uint16_t walletCapacity() {
  const uint32_t mask = guest::read<uint32_t>(kUpgradeMasks + sizeof(uint32_t) * kUpgradeWallet);
  const uint8_t shift = guest::read<uint8_t>(kUpgradeShifts + kUpgradeWallet);
  const uint32_t level =
      (guest::read<uint32_t>(kSaveContext + kSaveInventory + kInventoryUpgrades) & mask) >> shift;
  return guest::read<uint16_t>(kUpgradeCapacities +
                               sizeof(uint16_t) * (kUpgradeWallet * kUpgradeLevels + level));
}

void refill() {
  guest::write<int16_t>(
      reinterpret_cast<void *>(kSaveContext), kSaveHealth,
      static_cast<int16_t>(guest::read<uint16_t>(kSaveContext + kSaveHealthCapacity)));
  guest::write<int8_t>(
      reinterpret_cast<void *>(kSaveContext), kSaveMagic,
      static_cast<int8_t>(guest::read<uint16_t>(kSaveContext + kSaveMagicMeterSize)));
  guest::write<int16_t>(reinterpret_cast<void *>(kSaveContext), kSaveRupees,
                        static_cast<int16_t>(walletCapacity()));
}

// File select's own load, from the title: the three files read as it opens, then the one started.
// An empty slot changes nothing.
void loadFile(void *play, int32_t file) {
  guest::function<void (*)()>(kFileSelectReadSlots)();
  startSlot(play, file);
}

} // namespace

void startSlot(void *play, int32_t file) {
  guest::function<void (*)(void *, int32_t)>(kFileSelectLoadSlot)(play, file);
  // A play state's end gives Link the age it started with, and that age's equipment: the title's is
  // an adult. File select is no play state.
  guest::write<uint8_t>(play, kPlayLinkAgeOnLoad,
                        static_cast<uint8_t>(guest::read<int32_t>(kSaveContext + kSaveLinkAge)));
}

void updateDebugTools(void *play) {
  volatile SlotLink &link = slotLink();
  const DebugState state = stateOf(play);
  link.debug_state = static_cast<uint8_t>(state);
  updateKeptPlay(play, state == DebugState::Ready);
  const auto ask = static_cast<DebugAsk>(link.debug_ask);
  if (ask == DebugAsk::None) {
    return;
  }
  // The menu refuses an ask outside plain play; one that finds the game out of it anyway (its
  // play update held since the state was written) is dropped, not kept for later.
  link.debug_ask = static_cast<uint8_t>(DebugAsk::None);
  if (ask == DebugAsk::File) {
    if (guest::read<int32_t>(kSaveContext + kSaveGameMode) == kGameModeTitle) {
      loadFile(play, link.debug_value[0]);
    }
    return;
  }
  if (ask == DebugAsk::Return) {
    if (guest::read<int32_t>(kSaveContext + kSaveGameMode) == kGameModeTitle) {
      returnToPlay(play);
    }
    return;
  }
  if (state != DebugState::Ready) {
    return;
  }
  switch (ask) {
  case DebugAsk::Warp:
    warp(play, link.debug_value[0]);
    break;
  case DebugAsk::Refill:
    refill();
    break;
  case DebugAsk::Time: {
    const uint16_t clock = link.debug_value[0];
    auto *save = reinterpret_cast<void *>(kSaveContext);
    guest::write<uint16_t>(save, kSaveDayTime, clock);
    // The sky and the scene's lights follow skyboxTime, which a scene entered again keeps.
    guest::write<uint16_t>(save, kSaveSkyboxTime, clock);
    guest::write<int32_t>(save, kSaveNightFlag,
                          clock >= kClockTimeDusk || clock <= kClockTimeMorning);
    warp(play, static_cast<uint16_t>(guest::read<int32_t>(kSaveContext + kSaveEntranceIndex)));
    break;
  }
  case DebugAsk::Keep:
    keepPlay(play);
    break;
  case DebugAsk::File:
  case DebugAsk::Return:
  case DebugAsk::None:
    break;
  }
}

// Until the next play state's first update: a loaded file is between two scenes.
void leaveDebugTools() {
  const bool loaded = guest::read<int32_t>(kSaveContext + kSaveGameMode) == kGameModeNormal;
  slotLink().debug_state =
      static_cast<uint8_t>(loaded ? DebugState::SceneChange : DebugState::NotInPlay);
}

} // namespace z3dmods::oot3d
