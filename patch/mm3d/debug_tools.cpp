// The options menu's Debug requests (app/src/debug_tools.hpp), carried out in the game's play
// update: each update says in the link block whether they can be now (plain play, inPlainPlay:
// a loaded file, no cutscene, scene change or text box, the HUD up; the main touch screen up and
// Link up and not held by a door or a chest), and does the one the app asked for if so. A warp
// asks for the game's own scene change to the entrance, as a door does; a time sets the day and
// clock and enters the scene again the same way; a refill fills the hearts, magic and wallet to
// what the file holds.
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"
#include "ui_screens.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

namespace {

// A single magic meter's worth (SaveData.magic).
inline constexpr uint8_t kMagicMeter = 0x30;
// SaveData.time from which the night lasts, and until which it lasts.
inline constexpr uint16_t kClockTimeDusk = 0xC000;

uint8_t *save() {
  return reinterpret_cast<uint8_t *>(kCommonData + kCommonSave);
}

DebugState stateOf(void *play) {
  if (guest::read<int32_t>(kCommonData + kGameMode) != kGameModeNormal) {
    return DebugState::NotInPlay;
  }
  if (guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0) {
    return DebugState::Cutscene;
  }
  if (guest::read<int8_t>(play, kPlayTransitionTrigger) != 0 ||
      guest::read<uint8_t>(play, kPlayTransitionMode) != 0) {
    return DebugState::SceneChange;
  }
  const void *actor = playerOf(play);
  if (actor == nullptr || guest::read<uint16_t>(save(), kSaveHealth) == 0) {
    return DebugState::Down;
  }
  const auto flags = guest::read<uint32_t>(actor, kPlayerStateFlags1);
  if ((flags & kPlayerStateDead) != 0) {
    return DebugState::Down;
  }
  if (!inPlainPlay(play) || screens::active() != screens::at(kUiScreenMain) ||
      (flags & kPlayerStateInCutscene) != 0 || guest::read<uint8_t>(actor, kPlayerCsAction) != 0) {
    return DebugState::Busy;
  }
  return DebugState::Ready;
}

void warp(void *play, uint16_t entrance) {
  guest::write<int16_t>(play, kPlayNextEntrance, static_cast<int16_t>(entrance));
  guest::write<int8_t>(play, kPlayTransitionTrigger, kTransitionStart);
}

// The wallet's capacity at the file's level, from the game's table.
uint16_t walletCapacity() {
  const uint32_t mask = guest::read<uint32_t>(kUpgradeMasks + sizeof(uint32_t) * kUpgradeWallet);
  const uint8_t shift = guest::read<uint8_t>(kUpgradeShifts + kUpgradeWallet);
  const uint32_t level = (guest::read<uint32_t>(save(), kSaveUpgrades) & mask) >> shift;
  return guest::read<uint16_t>(kUpgradeCapacities +
                               sizeof(uint16_t) * (kUpgradeWallet * kUpgradeLevels + level));
}

void refill() {
  guest::write<uint16_t>(save(), kSaveHealth, guest::read<uint16_t>(save(), kSaveHealthCapacity));
  if (guest::read<uint8_t>(save(), kSaveMagicAcquired) != 0) {
    const bool twice = guest::read<uint8_t>(save(), kSaveDoubleMagicAcquired) != 0;
    guest::write<uint8_t>(save(), kSaveMagic, twice ? 2 * kMagicMeter : kMagicMeter);
  }
  guest::write<uint16_t>(save(), kSaveRupees, walletCapacity());
}

void setTime(void *play, uint16_t clock, uint16_t day) {
  if (day != 0) {
    guest::write<int32_t>(save(), kSaveDay, day);
  }
  guest::write<uint16_t>(save(), kSaveTime, clock);
  guest::write<uint8_t>(save(), kSaveIsNight, clock >= kClockTimeDusk || clock < kClockTimeDawn);
  warp(play, static_cast<uint16_t>(guest::read<uint32_t>(kCommonData + kCommonEntrance)));
}

} // namespace

// File select's own load, from the title. It takes file select's game state, of which it reads the
// file's number and the save buffer (here play's own) and writes what follows this state.
void loadFile(void *play, int32_t file) {
  alignas(8) uint8_t state[kFileSelectStateFileNum + sizeof(uint32_t)];
  guest::write<int16_t>(state, kFileSelectStateFileNum, static_cast<int16_t>(file));
  guest::write<uint32_t>(state, kFileSelectStateWriter + kSaveWriterBuffer,
                         guest::read<uint32_t>(play, kPlaySaveWriter + kSaveWriterBuffer));
  guest::function<void (*)(void *)>(kFileSelectLoadGame)(state);
  // File select starts the reading of ZL, ZR and the C-stick; without it Select is a second Start.
  guest::function<int32_t (*)()>(kExtraPadStart)();
  guest::write<uint32_t>(play, kPlayNextInit, guest::read<uint32_t>(state, kPlayNextInit));
  guest::write<uint32_t>(play, kPlayNextSize, guest::read<uint32_t>(state, kPlayNextSize));
  guest::write<uint8_t>(play, kPlayRunning, 0);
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
    if (guest::read<int32_t>(kCommonData + kGameMode) == kGameModeTitle) {
      loadFile(play, link.debug_value[0]);
    }
    return;
  }
  if (ask == DebugAsk::Return) {
    if (guest::read<int32_t>(kCommonData + kGameMode) == kGameModeTitle) {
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
  case DebugAsk::Time:
    setTime(play, link.debug_value[0], link.debug_value[1]);
    break;
  case DebugAsk::Keep:
    keepPlay(play);
    break;
  case DebugAsk::File:
  case DebugAsk::Return:
  case DebugAsk::None:
    break;
  }
}

} // namespace z3dmods::mm3d
