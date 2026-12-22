// Climbing ladders, vines and ledges, and crawling: with each option, SkelAnime_Update steps the
// player's animation at twice its speed while such an action runs, and leaves it at that speed; the
// crawl between its way in and out also moves Link at twice his speed (decomp/oot3d
// docs/player.md, "Climbing" and "Crawling").
#include "../common/guest.hpp"
#include "game.hpp"
#include "options.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's SkelAnime_Update, from hooks.s.
int32_t skelAnimeGame(void *skelAnime, void *play);
// The game's Player_Action_Crawl, from hooks.s.
void crawlGame(void *player, void *play);

namespace {

inline constexpr float kFastScale = 2.0F;

// The animation whose speed this override doubled last, from what to what.
struct Doubled {
  void *anime;
  float from;
  float to;
};
constinit Doubled doubled{nullptr, 0.0F, 0.0F};

// Whether this is Link's animation in an action the options speed up. It moves him, so its speed is
// the climb's, or the crawl's way in or out.
bool isFast(const void *skelAnime, const void *play) {
  if (play == nullptr) {
    return false;
  }
  const uintptr_t player = playerOf(play);
  if (player == 0 || reinterpret_cast<uintptr_t>(skelAnime) != player + kPlayerSkelAnime) {
    return false;
  }
  const auto action = guest::read<uintptr_t>(reinterpret_cast<void *>(player), kPlayerActionFunc);
  if (action == kPlayerActionCrawl || action == kPlayerActionCrawlExit) {
    return options().fasterCrawl != 0;
  }
  return options().fasterClimb != 0 &&
         (action == kPlayerActionClimb || action == kPlayerActionClimbOntoTop ||
          action == kPlayerActionClimbOntoLedge);
}

} // namespace

// SkelAnime_Update overridden (hooks.s): the game's, the step doubled for a climb or crawl. The
// doubled speed stays on the animation: the climb actions act on exact frames through the game's
// on-frame test (N64 LinkAnimation_OnFrame), which looks back one step of playSpeed. Put back
// to the action's speed, that window was half the step taken and missed frames: the pull onto a
// ledge (0x4C87F0) clears stateFlags1's ledge bits (0x6000) on one frame only, and missing it
// left Link idle with 0x4000 set, so no chest offered its item and A read "Down" (reports
// 2026-12-14). The action's own speed is the doubled one halved, while it is still ours.
int32_t updateSkelAnime(void *skelAnime, void *play) {
  if (!isFast(skelAnime, play)) {
    // Every actor's animation comes through here; only Link's leaving the action ends ours.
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

// Player_Action_Crawl overridden (hooks.s): the game's, Link's speed doubled after it. On some
// ticks the action keeps the speed it finds, so it is handed its own back first.
void crawlPlayer(void *player, void *play) {
  if (options().fasterCrawl == 0) {
    crawlGame(player, play);
    return;
  }
  guest::write<float>(player, kPlayerXzSpeed,
                      guest::read<float>(player, kPlayerXzSpeed) / kFastScale);
  crawlGame(player, play);
  guest::write<float>(player, kPlayerXzSpeed,
                      guest::read<float>(player, kPlayerXzSpeed) * kFastScale);
}

} // namespace z3dmods::oot3d
