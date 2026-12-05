// Start in a chest's opening (docs/plans/oot3d-chest-skip.md): the game's own ticks run inside
// the frame until the item's text is up, so the rest of the opening is never drawn.
#include "game.hpp"
#include "options.hpp"
#include "play_update.hpp"

#include "../common/guest.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

using MessageStateFn = int32_t (*)();

// TEXT_STATE_NONE
inline constexpr int32_t kMessageStateNone = 0;
// A bound on one skip, well past the slow opening's length.
inline constexpr uint32_t kMaxTicks = 600;

uintptr_t actorList(const void *play, uint32_t category) {
  return guest::read<uintptr_t>(play, kPlayActorCtx + kActorCtxLists +
                                          category * kActorListEntrySize + kActorListHead);
}

bool gettingItem(const void *play) {
  const auto player = actorList(play, kActorCatPlayer);
  return player != 0 && (guest::read<uint32_t>(reinterpret_cast<const void *>(player),
                                               kPlayerStateFlags1) &
                         kPlayerStateGettingItem) != 0;
}

// A chest the player has just opened: the player's code sets its step on that tick.
bool chestJustOpened(const void *play) {
  for (auto chest = actorList(play, kActorCatChest); chest != 0;
       chest = guest::read<uintptr_t>(chest + kActorNext)) {
    const auto step = guest::read<int16_t>(reinterpret_cast<const void *>(chest), kEnBoxOpenStep);
    if (step == kEnBoxOpenSlow || step == kEnBoxOpenKick) {
      return true;
    }
  }
  return false;
}

bool textUp() {
  return guest::function<MessageStateFn>(kMessageGetState)() != kMessageStateNone;
}

class ChestSkip {
public:
  bool tick(void *play) {
    observe(play);
    if (!armed_) {
      ticks_ = 0;
      return false;
    }
    if (ticks_ == 0 && !requested(play)) {
      return false;
    }
    if (ticks_ == kMaxTicks || guest::read<int8_t>(play, kPlayTransitionTrigger) != 0) {
      ticks_ = 0;
      return false;
    }
    ticks_++;
    // The frame's presses were the first tick's; the extra ticks see none.
    guest::write<uint32_t>(play, kPlayInputPressed, 0);
    return true;
  }

private:
  // Armed from the tick a chest's opening starts until its item's text shows.
  void observe(const void *play) {
    const bool getting = gettingItem(play);
    if (getting && !getting_) {
      armed_ = chestJustOpened(play);
    }
    if (!getting || textUp()) {
      armed_ = false;
    }
    getting_ = getting;
  }

  static bool requested(const void *play) {
    if (options().chestSkip == 0 ||
        guest::read<int32_t>(kSaveContext + kSaveGameMode) != kGameModeNormal) {
      return false;
    }
    return (guest::read<uint32_t>(play, kPlayInputPressed) & kButtonStart) != 0;
  }

  bool getting_ = false;
  bool armed_ = false;
  uint32_t ticks_ = 0;
};

constinit ChestSkip skip;

} // namespace

bool chestSkipTick(void *play) {
  return skip.tick(play);
}

} // namespace z3dmods::oot3d
