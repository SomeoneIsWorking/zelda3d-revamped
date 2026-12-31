// The ways between areas, shortened (docs/plans/0176-area-changes.md): OoT3D's layout for the
// shared part, and the music's fade out, which the game waits for however short the picture's is.
#include "../common/area_change.hpp"
#include "game.hpp"
#include "options.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

// Ticks the music takes to fade out, the game's and ours, about as long as the shortened fill.
inline constexpr int32_t kMusicFade = 21;
inline constexpr int32_t kFasterMusicFade = 8;
// The game's music players that play a scene's.
inline constexpr int32_t kSceneMusicPlayers[] = {0, 1, 3};
// The ambience the game's fade leaves a part of on.
inline constexpr uint8_t kPartlyKeptAmbience = 10;

typedef void (*FadeAmbienceFn)(int32_t ticks, int32_t keepPart, int32_t then, float volume)
    __attribute__((pcs("aapcs-vfp")));

struct Game {
  static constexpr uint32_t kTransition = kPlayTransition;
  static constexpr uint32_t kTransitionMode = kPlayTransitionMode;
  static constexpr uint32_t kUpdate = kTransitionUpdate;
  static constexpr uint32_t kIsDone = kTransitionIsDone;
  static constexpr uint32_t kRunning = kPlayRunning;

  static bool inScript(const void *play) {
    return guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0;
  }

  static int32_t rate() {
    return guest::read<int16_t>(guest::read<const void *>(kGameInfo), kUpdateRate);
  }
};

} // namespace

void beforeAreaChange(void *play) {
  AreaChange<Game>::before(play, options().fasterAreaChanges != 0);
}

void afterAreaChange(void *play) {
  const bool faster = options().fasterAreaChanges != 0;
  if (faster && guest::read<uint16_t>(play, kPlayTransitionWait) > kFasterMusicFade) {
    guest::write<uint16_t>(play, kPlayTransitionWait, kFasterMusicFade);
  }
  AreaChange<Game>::after(play, faster);
}

// Audio_FadeOutScene, overridden (hooks.s): the game's calls with the ticks as the option has them.
void fadeOutScene() {
  const int32_t ticks = options().fasterAreaChanges != 0 ? kFasterMusicFade : kMusicFade;
  const auto setBgm = guest::function<void (*)(int32_t player, int32_t ticks)>(kAudioSetBgm);
  for (const int32_t player : kSceneMusicPlayers) {
    setBgm(player, ticks);
  }
  guest::function<void (*)(int32_t)>(kAudioHushEffects)(1);
  const bool keepPart = guest::read<uint8_t>(kAmbienceKind) == kPartlyKeptAmbience;
  guest::function<FadeAmbienceFn>(kAudioFadeAmbience)(ticks, keepPart ? 1 : 0, 0, 0.0F);
  guest::function<void (*)(int32_t)>(kAudioFadeEffects)(ticks);
}

} // namespace z3dmods::oot3d
