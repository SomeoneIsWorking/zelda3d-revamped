// Climbing ladders, vines and ledges: with the option, SkelAnime_Update steps the player's
// animation at twice its speed while a climb action runs, and leaves it at that speed
// (decomp/oot3d docs/player.md, "Climbing").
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

// The animation whose speed this override doubled last, from what to what.
struct Doubled {
  void *anime;
  float from;
  float to;
};
constinit Doubled doubled{nullptr, 0.0F, 0.0F};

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

// SkelAnime_Update overridden (hooks.s): the game's, the step doubled for a climb. The doubled
// speed stays on the animation: the climb actions act on exact frames through the game's
// on-frame test (N64 LinkAnimation_OnFrame), which looks back one step of playSpeed. Put back
// to the action's speed, that window was half the step taken and missed frames: the pull onto a
// ledge (0x4C87F0) clears stateFlags1's ledge bits (0x6000) on one frame only, and missing it
// left Link idle with 0x4000 set, so no chest offered its item and A read "Down" (reports
// 2026-12-14). The action's own speed is the doubled one halved, while it is still ours.
int32_t updateSkelAnime(void *skelAnime, void *play) {
  if (options().fasterClimb == 0 || !isClimb(skelAnime, play)) {
    // Every actor's animation comes through here; only Link's leaving the climb ends ours.
    if (doubled.anime == skelAnime) {
      doubled.anime = nullptr;
    }
    return skelAnimeGame(skelAnime, play);
  }
  float speed = guest::read<float>(skelAnime, kSkelAnimePlaySpeed);
  if (doubled.anime == skelAnime && speed == doubled.to) {
    speed = doubled.from;
  }
  doubled = {skelAnime, speed, speed * kFastScale};
  guest::write<float>(skelAnime, kSkelAnimePlaySpeed, doubled.to);
  return skelAnimeGame(skelAnime, play);
}

} // namespace z3dmods::oot3d
