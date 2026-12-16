// Z-target switching on the right stick: while Z-targeting holds an actor, a flick of the C-stick
// left or right picks the targetable actor nearest the held one on that side of the screen, and
// the game's own switch takes it. The pick goes into TargetContext.nextTargetActor and L is
// pressed for that tick, so Player_UpdateCommon switches as it does on a second press of L: the
// lock sound, Navi and the camera follow (decomp/oot3d docs/player.md "Z-targeting"). The free
// camera hands the stick back while Z-targeting, so the stick does nothing else then.
#include "../common/cstick.hpp"
#include "../common/guest.hpp"
#include "game.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's Player_UpdateCommon, from hooks.s.
void playerCommonGame(void *player, void *play, void *pad);

namespace {

struct Vec3 {
  float x;
  float y;
  float z;
};

// FUN_00368CC0: a world position projected through the view, and its 1 / w.
using ProjectFn = void (*)(void *play, const void *position, Vec3 *projected, float *inverseW);
// FUN_003723C0 (N64 BgCheck_CameraLineTest1): true when the line hits a polygon.
using LineTestFn = int32_t (*)(void *collision, const void *from, const void *to, Vec3 *hit,
                               void **polygon, int32_t walls, int32_t floors, int32_t ceilings,
                               int32_t oneSided, int32_t *bgId);
// FUN_0035FE90 (N64 SurfaceType_IsIgnoredByProjectiles).
using IgnoredFn = int32_t (*)(void *collision, void *polygon, int32_t bgId);

// The C-stick's reach is about 156: a flick is well past half of it, sideways, and the next one
// needs the stick back near its middle first.
inline constexpr int32_t kFlick = 90;
inline constexpr int32_t kRest = 40;
inline constexpr uint32_t kActorTargetable = 1U;
inline constexpr int32_t kTargetModes = 10;
// Target_FindTargetableActorInCategory's screen: x from -39 to 440 of the top screen's 400, about
// 1.2 of the half width each side; y as wide.
inline constexpr float kScreenEdge = 1.2F;
// A pick has to be this far across from the held actor, so one beside it is not taken twice.
inline constexpr float kSideMargin = 0.02F;

inline uint32_t pressedOffset() {
  return kPlayInputPressed - kPlayInputHeld;
}

class TargetSwitch {
public:
  // True when this tick's L is the switch to a pick, which is in nextTargetActor.
  bool step(void *player, void *play) {
    StickPosition stick;
    if (!cstick_.read(&stick)) {
      return false;
    }
    const int32_t x = stick.x;
    const int32_t y = stick.y;
    if (x * x + y * y < kRest * kRest) {
      armed_ = true;
      return false;
    }
    const int32_t across = x < 0 ? -x : x;
    const int32_t upDown = y < 0 ? -y : y;
    if (!armed_ || across < kFlick || across <= upDown) {
      return false;
    }
    armed_ = false;
    const auto focus = guest::read<uintptr_t>(player, kPlayerFocusActor);
    if (focus == 0) {
      return false;
    }
    const uintptr_t pick = pickTarget(player, play, focus, x > 0);
    if (pick == 0) {
      return false;
    }
    const uint32_t target = kPlayActorCtx + kActorCtxTargetCtx;
    // The switch takes the next actor while the arrow is on the held one.
    guest::write<uintptr_t>(play, target + kTargetArrowActor, focus);
    guest::write<uintptr_t>(play, target + kTargetNextActor, pick);
    return true;
  }

private:
  // The targetable actor on the `right` side of the held one, nearest across the screen, as
  // Target_FindTargetableActorInCategory would take it: in range, on screen and in sight.
  static uintptr_t pickTarget(void *player, void *play, uintptr_t focus, bool right) {
    Vec3 projected{};
    float inverseW = 0.0F;
    const auto project = guest::function<ProjectFn>(kActorProjectPos);
    project(play, reinterpret_cast<void *>(focus + kActorFocus), &projected, &inverseW);
    const float heldX = projected.x * inverseW;
    const auto self = reinterpret_cast<uintptr_t>(player);
    uintptr_t best = 0;
    float bestAcross = 0.0F;
    for (uint32_t category = 0; category < kActorCatMax; ++category) {
      for (auto actor = guest::read<uintptr_t>(play, kPlayActorCtx + kActorCtxLists +
                                                         category * kActorListEntrySize +
                                                         kActorListHead);
           actor != 0; actor = guest::read<uintptr_t>(actor + kActorNext)) {
        if (actor == self || actor == focus || !targetable(actor)) {
          continue;
        }
        project(play, reinterpret_cast<void *>(actor + kActorFocus), &projected, &inverseW);
        const float screenX = projected.x * inverseW;
        const float screenY = projected.y * inverseW;
        if (projected.z <= 0.0F || screenX <= -kScreenEdge || screenX >= kScreenEdge ||
            screenY <= -kScreenEdge || screenY >= kScreenEdge) {
          continue;
        }
        const float across = right ? screenX - heldX : heldX - screenX;
        if (across < kSideMargin || (best != 0 && across >= bestAcross) ||
            !inSight(play, self, actor)) {
          continue;
        }
        best = actor;
        bestAcross = across;
      }
    }
    return best;
  }

  static bool targetable(uintptr_t actor) {
    if (guest::read<uintptr_t>(actor + kActorUpdateFunc) == 0 ||
        (guest::read<uint32_t>(actor + kActorFlags) & kActorTargetable) == 0) {
      return false;
    }
    const int8_t mode = guest::read<int8_t>(actor + kActorTargetMode);
    if (mode < 0 || mode >= kTargetModes) {
      return false;
    }
    const float rangeSq =
        guest::read<float>(kTargetRanges + static_cast<uint32_t>(mode) * kTargetRangeSize + kTargetRangeSq);
    return guest::read<float>(actor + kActorDistToPlayerSq) < rangeSq;
  }

  // The line from Link's focus to the actor's is clear, or crosses only what projectiles pass.
  static bool inSight(void *play, uintptr_t self, uintptr_t actor) {
    void *collision = reinterpret_cast<uint8_t *>(play) + kPlayColCtx;
    Vec3 hit{};
    void *polygon = nullptr;
    int32_t bgId = 0;
    if (guest::function<LineTestFn>(kBgCheckCameraLineTest)(
            collision, reinterpret_cast<void *>(self + kActorFocus),
            reinterpret_cast<void *>(actor + kActorFocus), &hit, &polygon, 1, 1, 1, 1, &bgId) == 0) {
      return true;
    }
    return guest::function<IgnoredFn>(kSurfaceIgnoredByProjectiles)(collision, polygon, bgId) != 0;
  }

  CStick cstick_;
  bool armed_ = false;
};

constinit TargetSwitch targetSwitch;

} // namespace

// Player_UpdateCommon overridden (hooks.s): a flick's switch puts L in the tick's pressed word
// for the game's Z-target step, then takes it out again.
void updatePlayerCommon(void *player, void *play, void *pad) {
  if (!targetSwitch.step(player, play)) {
    playerCommonGame(player, play, pad);
    return;
  }
  const uint32_t pressed = guest::read<uint32_t>(pad, pressedOffset());
  guest::write<uint32_t>(pad, pressedOffset(), pressed | kButtonL);
  playerCommonGame(player, play, pad);
  guest::write<uint32_t>(pad, pressedOffset(), pressed);
}

} // namespace z3dmods::oot3d
