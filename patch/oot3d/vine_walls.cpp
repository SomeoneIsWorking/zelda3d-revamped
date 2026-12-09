// Climbing vine walls in 3D (docs/plans/3d-vegetation.md, "Vines in the Deku Tree"), drawn in the
// player's choice of style (options.toml's climbing_vines): the relief and the tubes each have
// their own marker models in the install's romfs (tools/z3dmods/vine_walls.py, vine_tubes.py), drawn
// once a frame after the actors, lit as the rooms are. The z3d app's renderer draws that draw once
// an instance of the scene's vines in that style; the link block tells the app the style, the
// marker's vertices and the scene, and where the player stands, which the relief clears. The card
// alone and ivy draw no marker here: ivy is drawn over the card by the lawn's pass
// (lawn_grass.cpp).
//
// The install's scenes table (vines/scenes.bin) says what each scene has: the relief draws with the
// marker in the scene's card texture (one of several, each made the first time a scene wants it
// and kept), the tubes with their one marker; a scene without climbing vines draws neither.
#include "options.hpp"
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "marker_model.hpp"
#include "romfs_file.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

// The option's choices, in options.toml's order; the app's VineStyle matches.
enum Style : uint8_t { kCard = 0, kRelief = 1, kTubes = 2, kIvy = 3, kStyles = 4 };

inline constexpr char kScenesPath[] = "rom:/vines/scenes.bin";
inline constexpr char kTubesPath[] = "rom:/vines/tubes/marker.cmb";
// The relief's markers, "rom:/vines/relief/marker<n>.cmb", n from 1 (vine_walls.py's MARKER_PATH).
inline constexpr char kReliefPath[] = "rom:/vines/relief/marker";
inline constexpr char kReliefSuffix[] = ".cmb";
// The scenes table: a byte a scene id (vine_walls.py's SCENE_BYTES), its relief marker's number in
// the low bits (MARKER_BITS).
inline constexpr int32_t kSceneBytes = 256;
inline constexpr uint8_t kMarkerBits = 0x0F;
inline constexpr int32_t kReliefMarkers = kMarkerBits + 1;

class VineWalls {
public:
  // What the install made for the play state's scene (vine_walls.py's scenes table); 0 for none.
  uint8_t scene(uint8_t *play) {
    if (!scenesRead_) {
      scenesRead_ = true;
      scenes_ = static_cast<const uint8_t *>(readRomFile(kScenesPath));
    }
    const int16_t id = guest::read<int16_t>(play, kPlaySceneNum);
    return scenes_ != nullptr && id >= 0 && id < kSceneBytes ? scenes_[id] : 0;
  }

  void update(uint8_t *play) {
    uint8_t style = options().climbingVines;
    if (style >= kStyles) {
      style = kCard;
    }
    const uint8_t relief = scene(play) & kMarkerBits;
    MarkerModel *marker = relief == 0 ? nullptr : this->marker(style, relief);
    slotLink().vine_style = style;
    slotLink().vine_marker = marker != nullptr ? marker->vertices() : 0;
    slotLink().vine_scene =
        marker != nullptr ? static_cast<uint16_t>(guest::read<int16_t>(play, kPlaySceneNum) + 1) : 0;
    style_ = style;
    relief_ = relief;
  }

  // The play state ends: no vines until the next one updates.
  void leave() {
    slotLink().vine_scene = 0;
  }

  void draw(uint8_t *play) {
    MarkerModel *marker = relief_ == 0 ? nullptr : this->marker(style_, relief_);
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
  // The style's marker for a scene whose relief wears marker `relief`, made the first time it is
  // asked for; none for the card alone and ivy, or when it has no file.
  MarkerModel *marker(uint8_t style, uint8_t relief) {
    if (style == kTubes) {
      if (!tubesLoaded_) {
        tubesLoaded_ = true;
        tubes_.load(kTubesPath);
      }
      return tubes_.made() ? &tubes_ : nullptr;
    }
    if (style != kRelief) {
      return nullptr;
    }
    if (!reliefLoaded_[relief]) {
      reliefLoaded_[relief] = true;
      char path[sizeof(kReliefPath) + 2 + sizeof(kReliefSuffix)];
      int32_t at = 0;
      for (const char *c = kReliefPath; *c != 0; c++) {
        path[at++] = *c;
      }
      if (relief >= 10) {
        path[at++] = static_cast<char>('0' + relief / 10);
      }
      path[at++] = static_cast<char>('0' + relief % 10);
      for (const char *c = kReliefSuffix; *c != 0; c++) {
        path[at++] = *c;
      }
      path[at] = 0;
      reliefMarkers_[relief].load(path);
    }
    return reliefMarkers_[relief].made() ? &reliefMarkers_[relief] : nullptr;
  }

  bool scenesRead_ = false;
  const uint8_t *scenes_ = nullptr;
  bool tubesLoaded_ = false;
  MarkerModel tubes_;
  bool reliefLoaded_[kReliefMarkers] = {};
  MarkerModel reliefMarkers_[kReliefMarkers];
  uint8_t style_ = kCard;
  uint8_t relief_ = 0;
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

uint8_t vineScene(void *play) {
  return vineWalls.scene(static_cast<uint8_t *>(play));
}

} // namespace z3dmods::oot3d
