// Climbing ladders, vines and ledges: with the option, SkelAnime_Update steps the player's
// animation at twice its speed while a climb action runs (decomp/oot3d docs/player.md, "Climbing").
#include "../common/guest.hpp"
#include "game.hpp"
#include "options.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's SkelAnime_Update, from hooks.s.
int32_t skelAnimeGame(void *skelAnime, void *play);

namespace {

inline constexpr float kFastScale = 2.0F;

// The climb animation moves Link, so its speed is the climb's.
bool isClimb(const void *skelAnime, const void *play) {
  if (play == nullptr) {
    return false;
  }
  const uintptr_t player = playerOf(play);
  if (player == 0 || reinterpret_cast<uintptr_t>(skelAnime) != player + kPlayerSkelAnime) {
    return false;
  }
  const auto action = guest::read<uintptr_t>(reinterpret_cast<void *>(player), kPlayerActionFunc);
  return action == kPlayerActionClimb || action == kPlayerActionClimbOntoTop ||
         action == kPlayerActionClimbOntoLedge;
}

} // namespace

// SkelAnime_Update overridden (hooks.s): the game's, the step scaled for a climb and the
// action's own speed kept for its next frame.
int32_t updateSkelAnime(void *skelAnime, void *play) {
  if (options().fasterClimb == 0 || !isClimb(skelAnime, play)) {
    return skelAnimeGame(skelAnime, play);
  }
  const float speed = guest::read<float>(skelAnime, kSkelAnimePlaySpeed);
  guest::write<float>(skelAnime, kSkelAnimePlaySpeed, speed * kFastScale);
  const int32_t ended = skelAnimeGame(skelAnime, play);
  guest::write<float>(skelAnime, kSkelAnimePlaySpeed, speed);
  return ended;
}

} // namespace z3dmods::oot3d
