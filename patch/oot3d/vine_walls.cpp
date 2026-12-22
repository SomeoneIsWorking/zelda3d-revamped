// The climbing vine walls (docs/plans/3d-vegetation.md): the player's choice of how they show
// (options.toml's climbing_vines), the pack's card alone with its joins fixed or ivy grown over it,
// and the install's scenes table of which scenes have ivy and hanging stems
// (app/setup/vegetation/painting.hpp). The ivy is drawn over the card by the lawn's pass
// (lawn_grass.cpp); the link block tells the app the choice, by which it selects the pack's
// variant that hides the card's painting under the ivy (app/src/vine_host.hpp).
#include "options.hpp"
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "romfs_file.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

// The option's choices, in options.toml's order; the app's VineStyle matches.
enum Style : uint8_t { kCard = 0, kIvy = 1, kStyles = 2 };

inline constexpr char kScenesPath[] = "rom:/vines/scenes.bin";
// The scenes table: a byte a scene id (app/setup/vegetation/painting.hpp's SCENE_BYTES).
inline constexpr int32_t kSceneBytes = 256;

class VineWalls {
public:
  // What the install made for the play state's scene (app/setup/vegetation/painting.hpp's scenes table); 0 for none.
  uint8_t scene(uint8_t *play) {
    if (!scenesRead_) {
      scenesRead_ = true;
      scenes_ = static_cast<const uint8_t *>(readRomFile(kScenesPath));
    }
    const int16_t id = guest::read<int16_t>(play, kPlaySceneNum);
    return scenes_ != nullptr && id >= 0 && id < kSceneBytes ? scenes_[id] : 0;
  }

  void update() {
    const uint8_t style = options().climbingVines;
    slotLink().vine_style = style < kStyles ? style : kCard;
  }

private:
  bool scenesRead_ = false;
  const uint8_t *scenes_ = nullptr;
};

constinit VineWalls vineWalls;

} // namespace

void updateVineWalls() {
  vineWalls.update();
}

uint8_t vineScene(void *play) {
  return vineWalls.scene(static_cast<uint8_t *>(play));
}

} // namespace z3dmods::oot3d
