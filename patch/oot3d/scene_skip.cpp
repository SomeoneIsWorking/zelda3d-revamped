// OoT3D's layout for the Start scene skip (docs/plans/scene-skip.md).
#include "game.hpp"
#include "options.hpp"
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "../common/scene_skip.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

using MessageStateFn = int32_t (*)();
using CameraFn = void (*)(int16_t *out, void *camera);
using CameraFinishFn = void (*)(void *camera);
using ViewApplyFn = void (*)(void *view);

struct Game {
  static bool enabled() {
    return options().cutsceneSkip != 0;
  }

  static bool startDown(const void *play) {
    return guest::read<int32_t>(kSaveContext + kSaveGameMode) == kGameModeNormal &&
           (guest::read<uint32_t>(play, kPlayInputHeld) & kButtonsSkip) != 0;
  }

  // Player_InBlockingCsMode's cutscene terms: what holds the player in a chest's opening, a
  // door and an actor's or a switch's camera look.
  static bool held(const void *play) {
    const auto player =
        guest::read<uintptr_t>(play, kPlayActorCtx + kActorCtxLists +
                                         kActorCatPlayer * kActorListEntrySize + kActorListHead);
    if (player == 0) {
      return false;
    }
    const auto *actor = reinterpret_cast<const void *>(player);
    const auto flags = guest::read<uint32_t>(actor, kPlayerStateFlags1);
    if ((flags & kPlayerStateDead) != 0) {
      return false;
    }
    return (flags & kPlayerStateInCutscene) != 0 || guest::read<uint8_t>(actor, kPlayerCsMode) != 0;
  }

  static bool scripted(const void *play) {
    return guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0;
  }

  static bool leaving(const void *play) {
    return guest::read<int8_t>(play, kPlayTransitionTrigger) != 0;
  }

  static int32_t textState(const void * /*play*/) {
    return guest::function<MessageStateFn>(kMessageGetState)();
  }

  static void pressAdvance(void *play) {
    guest::write<uint32_t>(play, kPlayInputPressed, kButtonA);
  }
};

constinit SceneSkip<Game> skip;

void *activeCamera(const void *play) {
  return reinterpret_cast<void *>(guest::read<uintptr_t>(
      play, kPlayCameras + guest::read<int16_t>(play, kPlayActiveCamera) * sizeof(uint32_t)));
}

} // namespace

bool sceneSkipTick(void *play, bool scriptSkipped) {
  return skip.tick(play, scriptSkipped);
}

bool sceneSkippable(void *play) {
  return SceneSkip<Game>::skippable(play);
}

bool sceneSkipReachedScript() {
  return skip.reachedScript();
}

// What Gameplay_Draw does to the game's state after a tick, for a tick no frame draws:
// - its second update of the active camera (0x2E2DDC): a camera function that leaves its work to
//   the draw (a switch's or an actor's look, the crawlspace) sets View.updateCamera in
//   Play_Update; the draw runs the camera, applies the view and clears the byte;
// - Camera_Finish on the active camera (its tail call, 0x2E2E50): when a look's timer has run
//   out it hands the view back and frees the player (csMode 7, IN_CUTSCENE cleared).
// The frame's presses were its first tick's; the next sees none.
void betweenTicks(void *play) {
  guest::write<uint32_t>(play, kPlayInputPressed, 0);
  auto *view = static_cast<uint8_t *>(play) + kPlayView;
  if (guest::read<int8_t>(view, kViewUpdateCamera) != 0) {
    int16_t out[3];
    guest::function<CameraFn>(kCameraUpdate)(out, activeCamera(play));
    guest::function<ViewApplyFn>(kViewApply)(view);
    guest::write<int8_t>(view, kViewUpdateCamera, 0);
  }
  guest::function<CameraFinishFn>(kCameraFinish)(activeCamera(play));
  skip.beforeTick(play);
}

} // namespace z3dmods::oot3d
