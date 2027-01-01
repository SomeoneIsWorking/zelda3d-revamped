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
using CutsceneManagerUpdateFn = int32_t (*)(void *play);
using CutsceneManagerClearWaitingFn = void (*)();
using ObjectFn = int32_t (*)(void *objectCtx);
using SleepThreadFn = void (*)(int64_t nanoseconds);

// The longest the skip waits for an object between two ticks.
constexpr int kLoadWaitSteps = 1000;
constexpr int64_t kLoadWaitStep = 1000000; // 1 ms

struct Game {
  static bool enabled() {
    return options().cutsceneSkip != 0;
  }

  static bool startDown(const void *play) {
    return guest::read<int32_t>(kCommonData + kGameMode) == kGameModeNormal &&
           (guest::read<uint32_t>(play, kPlayInputHeld) & kButtonsSkip) != 0;
  }

  // Play_InCsMode's player terms, as Player_Update reads them: what holds the player in a
  // chest's opening, a door and an actor's or a switch's camera look.
  static bool held(const void *play) {
    const void *actor = playerOf(play);
    if (actor == nullptr) {
      return false;
    }
    const auto flags = guest::read<uint32_t>(actor, kPlayerStateFlags1);
    if ((flags & kPlayerStateDead) != 0) {
      return false;
    }
    return (flags & kPlayerStateInCutscene) != 0 ||
           guest::read<uint8_t>(actor, kPlayerCsAction) != 0;
  }

  static bool scripted(const void *play) {
    return guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0;
  }

  static bool leaving(const void *play) {
    return guest::read<int8_t>(play, kPlayTransitionTrigger) != 0;
  }

  static int32_t textState(void *play) {
    return guest::function<MessageStateFn>(kMessageGetState)(static_cast<uint8_t *>(play) +
                                                             kPlayMessageContext);
  }

  static void pressAdvance(void *play) {
    guest::write<uint32_t>(play, kPlayInputPressed, kButtonA);
  }
};

constinit SceneSkip<Game> skip;

// An object of the play state is still loading: its entry's id is negative until
// Object_UpdateEntries sees its file read done. The game's Object_AllLoaded (0x177B9C) counts
// only some objects and passes over a transformation's form.
bool objectLoading(const uint8_t *objects) {
  const uint8_t count = guest::read<uint8_t>(objects, kObjectCount);
  for (uint32_t i = 0; i < count; i++) {
    if (guest::read<int16_t>(objects, kObjectSlots + i * kObjectEntrySize + kObjectEntryId) < 0) {
      return true;
    }
  }
  return false;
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

// What Play_Main runs after Play_Update, for a tick no frame draws:
// - Play_Draw's second update of the active camera (0x15F5A8): a camera function that leaves its
//   work to the draw sets PlayState.viewUpdateCamera in Play_Update; the draw runs the camera,
//   applies the view and clears the byte;
// - CutsceneManager_Update and CutsceneManager_ClearWaiting (0x14F814, after the draw): an actor's
//   queued camera scene starts only there (a chest's item-get camera, which Link turns to face);
// - the wait a frame gives the file thread: an object asked for in a tick (a transformation's
//   form) loads only while the game thread sleeps, as it does between frames. The skip sleeps until
//   no object is loading, as Play_Main waits for the scene's objects (0x14F6C8), for at most a
//   second; without it a mask transformation waited out the skip's 600 ticks for Deku Link.
// The frame's presses were its first tick's; the next sees none.
void betweenTicks(void *play) {
  guest::write<uint32_t>(play, kPlayInputPressed, 0);
  guest::write<uint32_t>(play, kPlayInputPressed2, 0);
  if (guest::read<int8_t>(play, kPlayViewUpdateCamera) != 0 &&
      guest::read<uint8_t>(kPlayDrawCameraHold) == 0) {
    const auto camera = guest::read<uintptr_t>(
        play, kPlayCameras + guest::read<int16_t>(play, kPlayActiveCamera) * sizeof(uint32_t));
    int16_t out[3];
    guest::function<CameraFn>(kCameraUpdate)(out, reinterpret_cast<void *>(camera));
    guest::function<ViewApplyFn>(kViewApply)(static_cast<uint8_t *>(play) + kPlayView);
    guest::write<int8_t>(play, kPlayViewUpdateCamera, 0);
  }
  guest::function<CutsceneManagerUpdateFn>(kCutsceneManagerUpdate)(play);
  guest::function<CutsceneManagerClearWaitingFn>(kCutsceneManagerClearWaiting)();
  waitForObjects(play);
  skip.beforeTick(play);
}

void waitForObjects(void *play) {
  auto *objects = static_cast<uint8_t *>(play) + kPlayObjectCtx;
  for (int step = 0; step < kLoadWaitSteps && objectLoading(objects); step++) {
    guest::function<SleepThreadFn>(kSvcSleepThread)(kLoadWaitStep);
    guest::function<ObjectFn>(kObjectUpdateEntries)(objects);
  }
}

bool skipAsked(const void *play) {
  return Game::enabled() && Game::startDown(play);
}

} // namespace z3dmods::mm3d
