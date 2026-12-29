// ZL with the bow out goes on to the next arrows Link has: plain, fire, ice, light. The button's
// item changes with them, so the kind is kept for the next time and in the save, and an arrow on
// the string is put back for one of the new kind, with the magic it took.
#include "arrows.hpp"

#include "../common/guest.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

using KillFn = void (*)(void *actor);
using NockFn = int32_t (*)(void *player, void *play);

inline constexpr uintptr_t kSave = kCommonData + kCommonSave;
inline constexpr int32_t kKinds = kItemActionBowLight - kItemActionBow + 1;

bool owned(int32_t kind) {
  const auto item = static_cast<uint8_t>(kItemArrowsFirst + kind);
  return guest::read<uint8_t>(kSave + kSaveItems + item) == item;
}

// The magic the arrow on the string took, given back.
void giveMagicBack() {
  const auto state = guest::read<int16_t>(kCommonData + kCommonMagicState);
  if (state <= kMagicStateIdle || state >= kMagicStateConsumeLens) {
    return;
  }
  if (state >= kMagicStateTaken) {
    const auto cost = guest::read<int16_t>(kCommonData + kCommonMagicCost);
    guest::write<uint8_t>(kSave + kSaveMagic,
                          static_cast<uint8_t>(guest::read<uint8_t>(kSave + kSaveMagic) + cost));
  }
  guest::write<int16_t>(kCommonData + kCommonMagicState, kMagicStateIdle);
}

} // namespace

bool nextArrows(void *play) {
  auto *player = const_cast<void *>(playerOf(play));
  if (player == nullptr) {
    return false;
  }
  const int32_t held = guest::read<int8_t>(player, kPlayerHeldItemAction);
  if (held < kItemActionBow || held > kItemActionBowLight ||
      guest::read<int8_t>(play, kPlayShotsLeft) != 0 ||
      (guest::read<uint32_t>(player, kPlayerStateFlags1) & kPlayerState1Riding) != 0) {
    return false;
  }
  const int32_t kind = held - kItemActionBow;
  int32_t next = kind;
  do {
    next = (next + 1) % kKinds;
  } while (next != kind && !owned(next));
  if (next == kind) {
    return true;
  }
  changeSlotArrows(static_cast<uint8_t>(kItemArrowsFirst + kind),
                   static_cast<uint8_t>(kItemArrowsFirst + next));
  const auto action = static_cast<int8_t>(kItemActionBow + next);
  if (guest::read<int8_t>(player, kPlayerItemAction) == held) {
    guest::write<int8_t>(player, kPlayerItemAction, action);
  }
  guest::write<int8_t>(player, kPlayerHeldItemAction, action);
  playSound(kSfxChoiceMoved);
  auto *arrow = guest::read<void *>(player, kPlayerHeldActor);
  if (arrow != nullptr && guest::read<int16_t>(arrow, 0) == kActorEnArrow) {
    guest::write<void *>(player, kPlayerHeldActor, nullptr);
    guest::function<KillFn>(kActorKill)(arrow);
    if (kind != 0) {
      giveMagicBack();
    }
    guest::function<NockFn>(kPlayerNockArrow)(player, play);
  }
  return true;
}

} // namespace z3dmods::mm3d
