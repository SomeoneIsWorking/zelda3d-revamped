// MM3D's layout for the Start scene skip (docs/plans/scene-skip.md).
#include "game.hpp"
#include "options.hpp"
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "../common/scene_skip.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

namespace {

using MessageStateFn = int32_t (*)(void *messages);
using CameraFn = void (*)(int16_t *out, void *camera);
using ViewApplyFn = void (*)(void *view);

struct Game {
  static bool enabled() {
    return options().cutsceneSkip != 0;
  }

  static bool startDown(const void *play) {
    return guest::read<int32_t>(kCommonData + kGameMode) == kGameModeNormal &&
           (guest::read<uint32_t>(play, kPlayInputHeld) & kButtonStart) != 0;
  }

  // Play_InCsMode's player terms, as Player_Update reads them: what holds the player in a
  // chest's opening, a door and an actor's or a switch's camera look.
  static bool held(const void *play) {
    const auto player = guest::read<uintptr_t>(play, kPlayActorCtx + kActorCtxLists +
                                                         kActorCatPlayer * kActorListEntrySize +
                                                         kActorListHead);
    if (player == 0) {
      return false;
    }
    const auto *actor = reinterpret_cast<const void *>(player);
    const auto flags = guest::read<uint32_t>(actor, kPlayerStateFlags1);
    if ((flags & kPlayerStateDead) != 0) {
      return false;
    }
    return (flags & kPlayerStateInCutscene) != 0 || guest::read<uint8_t>(actor, kPlayerCsAction) != 0;
  }

  static bool stopped(void *play) {
    return guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0 ||
           guest::read<int8_t>(play, kPlayTransitionTrigger) != 0 ||
           guest::function<MessageStateFn>(kMessageGetState)(static_cast<uint8_t *>(play) +
                                                             kPlayMessageContext) != kMessageStateNone;
  }

  static void dropPresses(void *play) {
    guest::write<uint32_t>(play, kPlayInputPressed, 0);
    guest::write<uint32_t>(play, kPlayInputPressed2, 0);
  }
};

constinit SceneSkip<Game> skip;

} // namespace

bool sceneSkipTick(void *play) {
  return skip.tick(play);
}

// What Play_Draw does to the game's state after a tick, for a tick no frame draws: its second
// update of the active camera (0x15F5A8). A camera function that leaves its work to the draw sets
// PlayState.viewUpdateCamera in Play_Update; the draw runs the camera, applies the view and
// clears the byte.
void sceneSkipCamera(void *play) {
  if (guest::read<int8_t>(play, kPlayViewUpdateCamera) == 0 ||
      guest::read<uint8_t>(kPlayDrawCameraHold) != 0) {
    return;
  }
  const auto camera = guest::read<uintptr_t>(
      play, kPlayCameras + guest::read<int16_t>(play, kPlayActiveCamera) * sizeof(uint32_t));
  int16_t out[3];
  guest::function<CameraFn>(kCameraUpdate)(out, reinterpret_cast<void *>(camera));
  guest::function<ViewApplyFn>(kViewApply)(static_cast<uint8_t *>(play) + kPlayView);
  guest::write<int8_t>(play, kPlayViewUpdateCamera, 0);
}

} // namespace z3dmods::mm3d
