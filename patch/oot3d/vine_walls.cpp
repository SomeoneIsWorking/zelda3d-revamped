// Climbing vine walls in 3D (docs/plans/3d-vegetation.md, "Vines in the Deku Tree"), drawn in the
// player's choice of style (options.toml's climbing_vines): the relief and the tubes each have
// their own marker model in the install's romfs (tools/z3dmods/vine_walls.py, vine_tubes.py), drawn
// once a frame after the actors, lit as the rooms are. The z3d app's renderer draws that draw once
// an instance of the scene's vines in that style; the link block tells the app the style, the
// marker's vertices and the scene, and where the player stands, which the relief clears. The card
// alone and ivy draw no marker here: ivy is drawn over the card by the lawn's pass
// (lawn_grass.cpp).
#include "options.hpp"
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "marker_model.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

// The option's choices, in options.toml's order; the app's VineStyle matches.
enum Style : uint8_t { kCard = 0, kRelief = 1, kTubes = 2, kIvy = 3, kStyles = 4 };

// Each style's marker; the card alone has none, nor has ivy, which lawn_grass.cpp draws.
inline constexpr const char *kMarkerPaths[kStyles] = {
    nullptr,
    "rom:/vines/relief/marker.cmb",
    "rom:/vines/tubes/marker.cmb",
    nullptr,
};

class VineWalls {
public:
  void update(uint8_t *play) {
    uint8_t style = options().climbingVines;
    if (style >= kStyles) {
      style = kCard;
    }
    MarkerModel *marker = this->marker(style);
    slotLink().vine_style = style;
    slotLink().vine_marker = marker != nullptr ? marker->vertices() : 0;
    slotLink().vine_scene =
        marker != nullptr ? static_cast<uint16_t>(guest::read<int16_t>(play, kPlaySceneNum) + 1) : 0;
    style_ = style;
  }

  // The play state ends: no vines until the next one updates.
  void leave() {
    slotLink().vine_scene = 0;
  }

  void draw(uint8_t *play) {
    MarkerModel *marker = this->marker(style_);
    if (marker == nullptr) {
      return;
    }
    // Where the player stands at this draw (an in-between's too), so the relief clears them.
    auto &link = slotLink();
    const uintptr_t actor = playerOf(play);
    for (int32_t i = 0; i < 3; i++) {
      link.vine_player[i] = actor != 0 ? guest::read<float>(actor + kActorWorld + i * sizeof(float)) : 0.0F;
    }
    link.vine_player[3] = actor != 0 ? 1.0F : 0.0F;
    marker->draw(play);
  }

private:
  // The style's marker, made the first time it is asked for; none when it has no file.
  MarkerModel *marker(uint8_t style) {
    if (kMarkerPaths[style] == nullptr) {
      return nullptr;
    }
    if (!loaded_[style]) {
      loaded_[style] = true;
      markers_[style].load(kMarkerPaths[style]);
    }
    return markers_[style].made() ? &markers_[style] : nullptr;
  }

  bool loaded_[kStyles] = {};
  MarkerModel markers_[kStyles];
  uint8_t style_ = kCard;
};

constinit VineWalls vineWalls;

} // namespace

void updateVineWalls(void *play) {
  vineWalls.update(static_cast<uint8_t *>(play));
}

void leaveVineWalls() {
  vineWalls.leave();
}

void drawVineWalls(void *play) {
  vineWalls.draw(static_cast<uint8_t *>(play));
}

} // namespace z3dmods::oot3d
