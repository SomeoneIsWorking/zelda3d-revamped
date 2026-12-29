// Zora Link swims fast on A alone and without magic, as in the N64 game. The game asks A and R for
// it and magic to go on, and R is also the barrier's button: for the length of its own two
// functions it is told R is down and there is magic, and the barrier it raises then stays only
// when the player holds R and has magic to spend. ZL changes A to his slow swim and back, and ZR
// held swims slowly.
#include "../common/guest.hpp"
#include "pad_commands.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Player_TryFastSwim and Player_ActionFastSwim, from hooks.s.
int32_t tryFastSwimGame(void *play, void *player, int32_t needPress);
void fastSwimGame(void *player, void *play);

namespace {

inline constexpr uintptr_t kMagicByte = kCommonData + kCommonSave + kSaveMagic;

constinit bool slowSwim = false;

class LentSwim {
public:
  explicit LentSwim(void *player)
      : player_(player), input_(guest::read<void *>(player, kPlayerPad)) {
    held_ = guest::read<uint32_t>(input_, kPadHeld);
    lent_ = guest::read<uint8_t>(player, kPlayerForm) == kPlayerFormZora &&
            (held_ & kButtonA) != 0 && !slowSwim && !padHoldsZr();
    if (!lent_) {
      return;
    }
    noMagic_ = guest::read<uint8_t>(kMagicByte) == 0;
    guest::write<uint32_t>(input_, kPadHeld, held_ | kButtonR);
    if (noMagic_) {
      guest::write<uint8_t>(kMagicByte, 1);
    }
  }
  LentSwim(const LentSwim &) = delete;
  LentSwim &operator=(const LentSwim &) = delete;
  ~LentSwim() {
    if (!lent_) {
      return;
    }
    guest::write<uint32_t>(input_, kPadHeld, held_);
    if (noMagic_) {
      guest::write<uint8_t>(kMagicByte, 0);
    }
    if (noMagic_ || (held_ & kButtonR) == 0) {
      const auto flags = guest::read<uint32_t>(player_, kPlayerStateFlags1);
      guest::write<uint32_t>(player_, kPlayerStateFlags1, flags & ~kPlayerBarrier);
    }
  }

private:
  void *player_;
  void *input_;
  uint32_t held_ = 0;
  bool lent_ = false;
  bool noMagic_ = false;
};

} // namespace

bool changeSwim(void *play) {
  const void *player = playerOf(play);
  if (player == nullptr || guest::read<uint8_t>(player, kPlayerForm) != kPlayerFormZora ||
      (guest::read<uint32_t>(player, kPlayerStateFlags1) & kPlayerState1Swimming) == 0) {
    return false;
  }
  slowSwim = !slowSwim;
  playSound(kSfxChoiceMoved);
  return true;
}

// Player_TryFastSwim, overridden (hooks.s).
int32_t tryFastSwim(void *play, void *player, int32_t needPress) {
  const LentSwim lent(player);
  return tryFastSwimGame(play, player, needPress);
}

// Player_ActionFastSwim, overridden (hooks.s).
void fastSwim(void *player, void *play) {
  const LentSwim lent(player);
  fastSwimGame(player, play);
}

} // namespace z3dmods::mm3d
