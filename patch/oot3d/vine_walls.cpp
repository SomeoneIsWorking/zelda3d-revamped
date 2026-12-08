// Climbing vine walls in 3D (docs/plans/3d-vegetation.md, "Vines in the Deku Tree"): the
// install's marker model, one tube segment in a vine card's material (tools/z3dmods/vine_walls.py),
// drawn once a frame after the actors, lit as the rooms are. The z3d app's renderer draws that
// draw once a segment of the scene's vines; the link block tells the app the marker's vertices
// and the scene.
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "marker_model.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

inline constexpr char kMarkerPath[] = "rom:/vines/marker.cmb";

class VineWalls {
public:
  void update(uint8_t *play) {
    if (!loaded_) {
      loaded_ = true;
      marker_.load(kMarkerPath);
      slotLink().vine_marker = marker_.vertices();
    }
    if (marker_.made()) {
      slotLink().vine_scene = static_cast<uint16_t>(guest::read<int16_t>(play, kPlaySceneNum) + 1);
    }
  }

  // The play state ends: no vines until the next one updates.
  void leave() {
    slotLink().vine_scene = 0;
  }

  void draw(uint8_t *play) {
    marker_.draw(play);
  }

private:
  bool loaded_ = false;
  MarkerModel marker_;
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
