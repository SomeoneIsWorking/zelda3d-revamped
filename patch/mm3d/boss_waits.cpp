// Boss fights that could wait forever for something that never comes, or keep a scene's camera and
// Link held for good: Twinmold's intro, Gyorg's first stun, and his second phase.
#include "../common/guest.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's own, from hooks.s.
void waitTwinmoldObjectsGame(void *worm, void *play);
void playTwinmoldIntroGame(void *handler, void *play);
void checkGyorgHitsGame(void *gyorg, void *play);
void stunGyorgGame(void *gyorg, void *play);
void updateGyorgGame(void *gyorg, void *play);

namespace {

using GetSlotFn = int32_t (*)(void *objects, int32_t object);
using ActorPlayFn = void (*)(void *actor, void *play);
using StopCutsceneFn = void (*)(void *play, void *context);
using SetCsActionFn = int32_t (*)(void *play, void *actor, int32_t action);
using CurrentSceneFn = int32_t (*)();
using RoamFn = void (*)(void *gyorg, void *play, int32_t fromStart, int32_t path);
// The game passes floats in VFP registers; the patch is built softfp.
// NOLINTNEXTLINE(modernize-use-using): only a typedef takes the calling convention.
typedef float (*SandHeightFn)(void *play, const void *position) __attribute__((pcs("aapcs-vfp")));

inline constexpr uint32_t kVecY = 4;
inline constexpr uint32_t kLandingTicks = 60; // two seconds
inline constexpr uint32_t kStrayTicks = 10;
inline constexpr uint32_t kWaitTicks = 150;
inline constexpr uint32_t kLeapTicks = 300;
inline constexpr float kLandingHeight = 5.0F;
inline constexpr int16_t kStunLeft = 10;

constinit uint32_t landingTicks = 0;

bool gyorgIn(void *gyorg, uintptr_t action) {
  return guest::read<uint32_t>(gyorg, kBoss03Action) == action;
}

bool sceneCamera(void *gyorg) {
  return guest::read<int16_t>(gyorg, kBoss03SceneCamera) != 0;
}

// Ends what Gyorg's scenes begin, as each does at its end.
void endScene(void *gyorg, void *play) {
  if (sceneCamera(gyorg)) {
    guest::function<ActorPlayFn>(kBoss03EndCamera)(gyorg, play);
    guest::write<int16_t>(gyorg, kBoss03SceneCamera, 0);
  }
  guest::function<StopCutsceneFn>(kCutsceneStop)(play,
                                                 static_cast<uint8_t *>(play) + kPlayCutscene);
  guest::function<SetCsActionFn>(kPlayerSetCsAction)(play, gyorg, kPlayerCsActionEnd);
}

// How long Gyorg has been in each state he should not stay in.
class GyorgWatch {
public:
  void tick(void *gyorg, void *play) {
    stray(gyorg, play);
    waiting(gyorg, play);
    leaping(gyorg, play);
  }

private:
  // A scene's camera on in an action that has no scene: the scene was cut off.
  void stray(void *gyorg, void *play) {
    const bool scene = gyorgIn(gyorg, kBoss03Intro) || gyorgIn(gyorg, kBoss03StunnedAtSurface) ||
                       gyorgIn(gyorg, kBoss03SecondPhaseScene) ||
                       gyorgIn(gyorg, kBoss03MineScene) || gyorgIn(gyorg, kBoss03PlayerSwallowed) ||
                       gyorgIn(gyorg, kBoss03Death);
    strayTicks_ = !scene && sceneCamera(gyorg) ? strayTicks_ + 1 : 0;
    if (strayTicks_ > kStrayTicks) {
      endScene(gyorg, play);
      strayTicks_ = 0;
    }
  }

  // A scene that waits for another to end, whose owner never ends it.
  void waiting(void *gyorg, void *play) {
    const bool first =
        (gyorgIn(gyorg, kBoss03SecondPhaseScene) &&
         guest::read<int16_t>(gyorg, kBoss03SceneState) == 0) ||
        (gyorgIn(gyorg, kBoss03MineScene) && guest::read<uint8_t>(gyorg, kBoss03SceneStep) == 0);
    const bool other = guest::function<CurrentSceneFn>(kCutsceneManagerGetCurrent)() != -1 ||
                       guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0;
    waitTicks_ = first && other && !sceneCamera(gyorg) ? waitTicks_ + 1 : 0;
    if (waitTicks_ > kWaitTicks) {
      endScene(gyorg, play);
      waitTicks_ = 0;
    }
  }

  // The leap back into the water ends only under its surface, which the platform keeps him from.
  void leaping(void *gyorg, void *play) {
    leapTicks_ = gyorgIn(gyorg, kBoss03LeapBack) ? leapTicks_ + 1 : 0;
    if (leapTicks_ > kLeapTicks) {
      guest::function<RoamFn>(kBoss03StartRoaming)(gyorg, play, 1, -1);
      leapTicks_ = 0;
    }
  }

  uint32_t strayTicks_ = 0;
  uint32_t waitTicks_ = 0;
  uint32_t leapTicks_ = 0;
};

constinit GyorgWatch gyorgWatch;

} // namespace

// Boss02_WaitObjects, overridden (hooks.s): a worm looks its model's object up once and waits for
// it with Link held; one not on the list yet then is looked up again.
void waitTwinmoldObjects(void *worm, void *play) {
  if (guest::read<int32_t>(worm, kBoss02ObjectSlot) < 0) {
    const int32_t object = guest::read<const void *>(play, kPlayTwinmoldRed) == worm
                               ? kObjectTwinmoldRed
                               : kObjectTwinmoldBlue;
    const int32_t slot = guest::function<GetSlotFn>(kObjectGetSlot)(
        static_cast<uint8_t *>(play) + kPlayObjectCtx, object);
    if (slot < 0) {
      return;
    }
    guest::write<int32_t>(worm, kBoss02ObjectSlot, slot);
  }
  waitTwinmoldObjectsGame(worm, play);
}

// Boss02_IntroScene, overridden (hooks.s): it starts once Link is down on the sand by its height,
// which where he stands can stay above.
void playTwinmoldIntro(void *handler, void *play) {
  auto *link = const_cast<void *>(playerOf(play));
  if (guest::read<int16_t>(handler, kBoss02IntroState) != kBoss02IntroWaitLanding ||
      link == nullptr) {
    landingTicks = 0;
  } else {
    const float height = guest::function<SandHeightFn>(kBoss02SandHeight)(
                             play, static_cast<uint8_t *>(link) + kActorWorld) +
                         kLandingHeight * guest::read<float>(play, kPlayTwinmoldScale);
    const bool above = guest::read<float>(link, kActorWorld + kVecY) > height;
    landingTicks = above ? landingTicks + 1 : landingTicks;
    if (above && landingTicks > kLandingTicks &&
        (guest::read<uint16_t>(link, kActorBgcheckFlags) & kBgcheckOnGround) != 0) {
      guest::write<float>(link, kActorWorld + kVecY, height);
    }
  }
  playTwinmoldIntroGame(handler, play);
}

// Boss03_CheckHits, overridden (hooks.s): the first stun opens a scene, and a hit in it moved Gyorg
// on with the scene never closed.
void checkGyorgHits(void *gyorg, void *play) {
  if (gyorgIn(gyorg, kBoss03StunnedAtSurface) && sceneCamera(gyorg)) {
    return;
  }
  checkGyorgHitsGame(gyorg, play);
}

// Boss03_StunnedAtSurface, overridden (hooks.s): nor does the stun end while the scene runs.
void stunGyorg(void *gyorg, void *play) {
  if (sceneCamera(gyorg) && guest::read<int16_t>(gyorg, kBoss03StunTimer) < kStunLeft) {
    guest::write<int16_t>(gyorg, kBoss03StunTimer, kStunLeft);
  }
  stunGyorgGame(gyorg, play);
}

// Boss03_Update, overridden (hooks.s).
void updateGyorg(void *gyorg, void *play) {
  updateGyorgGame(gyorg, play);
  gyorgWatch.tick(gyorg, play);
}

} // namespace z3dmods::mm3d
