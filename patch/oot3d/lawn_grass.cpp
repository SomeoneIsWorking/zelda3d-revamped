// Lawn grass (docs/plans/3d-vegetation.md): the install's marker model, one tuft of white blades
// in the lawn's material (app/setup/models/lawn.hpp), drawn once a frame after the actors, lit as
// the rooms are. The z3d app's renderer draws that draw once a tuft of the scene's lawn; the link
// block tells the app the marker's vertices, the scene, and what each draw's blades bend from.
// Ivy's marker (app/setup/vegetation/ivy.hpp), a leaf and a stem step in the climbable cards'
// material, is drawn the same way right after it, once a leaf or step of one of the scene's ivy
// tables: its ivy (the climbing walls' and the moss's hanging stems as ivy) while the
// climbing_vines choice is Ivy, else its hanging stems alone; none in a scene with neither
// (vine_walls.cpp's scenes table).
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "marker_model.hpp"
#include "options.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

using DrawAllFn = void (*)(void *play, void *actorCtx);
using QueueAddFn = void (*)(void *queue, void *model, int32_t arg);

inline constexpr char kMarkerPath[] = "rom:/grass/marker.cmb";
inline constexpr char kIvyMarkerPath[] = "rom:/ivy/marker.cmb";
// The climbing_vines choice that draws ivy over the card (options.toml; vine_walls.cpp's kIvy).
inline constexpr uint8_t kIvyStyle = 1;
// Which of the scene's ivy tables the ivy marker draws (the link block's ivy_table).
enum IvyTable : uint8_t { kNoIvy = 0, kIvyTable = 1, kStemsTable = 2 };
// The actors whose feet bend the lawn.
inline constexpr uint32_t kWalkers[] = {kActorCatPlayer, kActorCatNpc, kActorCatEnemy};
// A trail point keeps this much of its press each tick once its foot lifts: half in a fifth of a
// second, gone within a second.
inline constexpr float kLetGo = 0.9F;
inline constexpr float kLetGone = 0.04F;
// A foot this high over its floor presses fully, and none from kLifted up: a standing child's foot
// is 3 up, a running one lands 3.5 to 5 up and swings to 14.
inline constexpr float kPlanted = 5.0F;
inline constexpr float kLifted = 9.0F;
// Feet farther than this from the eye press nothing: the trail's points go to the feet in view.
inline constexpr float kSeen = 450.0F;
// A foot this close to a trail point, in world units, presses it again rather than a new one.
inline constexpr float kSameStep = 4.0F;
inline constexpr int32_t kTrailPoints = sizeof(SlotLink::lawn_trail) / (4 * sizeof(float));

struct Point {
  float x;
  float y;
  float z;
  float press;
};

class LawnGrass {
public:
  void update(uint8_t *play) {
    if (!loaded_) {
      loaded_ = true;
      marker_.load(kMarkerPath);
      slotLink().lawn_marker = marker_.vertices();
      // No ivy marker is made without a lawn's: its draws read the lawn's ticks, eye and at.
      if (marker_.made()) {
        ivy_.load(kIvyMarkerPath);
        slotLink().ivy_marker = ivy_.vertices();
      }
    }
    ticks_++;
    for (int32_t i = 0; i < kTrailPoints; i++) {
      before_[i] = trail_[i];
      beforePlaced_[i] = placed_[i];
    }
    for (Point &point : trail_) {
      point.press = point.press * kLetGo > kLetGone ? point.press * kLetGo : 0.0F;
    }
    float eye[3];
    for (int32_t i = 0; i < 3; i++) {
      eye[i] = guest::read<float>(play, kPlayView + kViewEye + i * sizeof(float));
    }
    for (const uint32_t category : kWalkers) {
      for (auto actor =
               guest::read<uintptr_t>(play, kPlayActorCtx + kActorCtxLists +
                                                category * kActorListEntrySize + kActorListHead);
           actor != 0; actor = guest::read<uintptr_t>(actor + kActorNext)) {
        step(actor, eye);
      }
    }
    if (marker_.made()) {
      slotLink().lawn_scene = static_cast<uint16_t>(guest::read<int16_t>(play, kPlaySceneNum) + 1);
    }
    const uint8_t scene = vineScene(play);
    lawnHere_ = (scene & kSceneHasLawn) != 0;
    ivyTable_ = !ivy_.made()                                                     ? kNoIvy
                : options().climbingVines == kIvyStyle && (scene & kSceneHasIvy) ? kIvyTable
                : (scene & kSceneHasStems) != 0                                  ? kStemsTable
                                                                                 : kNoIvy;
    slotLink().ivy_table = ivyTable_;
  }

  // The play state ends: no lawn until the next one updates.
  void leave() {
    slotLink().lawn_scene = 0;
    slotLink().ivy_table = kNoIvy;
    ivyTable_ = kNoIvy;
    lawnHere_ = false;
    for (Point &point : trail_) {
      point.press = 0.0F;
    }
  }

  void draw(uint8_t *play) {
    if (!marker_.made()) {
      return;
    }
    volatile SlotLink &link = slotLink();
    link.lawn_ticks = static_cast<float>(ticks_) + link.draw_fraction;
    const uint8_t *view = play + kPlayView;
    for (int32_t i = 0; i < 3; i++) {
      link.lawn_eye[i] = guest::read<float>(view, kViewEye + i * sizeof(float));
      link.lawn_at[i] = guest::read<float>(view, kViewAt + i * sizeof(float));
    }
    // An in-between (draw_fraction below 0, docs/plans/replay-interpolation.md) draws each point
    // that fraction of the way from the tick before, while the same foot holds it; a point moved to
    // a new foot since is drawn as it is now.
    const float t = 1.0F + link.draw_fraction;
    for (int32_t i = 0; i < kTrailPoints; i++) {
      Point point = trail_[i];
      if (t < 1.0F && placed_[i] == beforePlaced_[i]) {
        const Point &from = before_[i];
        point = {from.x + (point.x - from.x) * t, from.y + (point.y - from.y) * t,
                 from.z + (point.z - from.z) * t, from.press + (point.press - from.press) * t};
      }
      link.lawn_trail[4 * i] = point.x;
      link.lawn_trail[4 * i + 1] = point.y;
      link.lawn_trail[4 * i + 2] = point.z;
      link.lawn_trail[4 * i + 3] = point.press;
    }
    // Where the player leaves it out the game's own grass cards are drawn (drawRoomModel). Where
    // the install laid no lawn the core has none to draw in the marker's place, and would draw the
    // marker itself: one white tuft (Mido's house, 2026-12-14).
    if (lawnHere_ && options().grass != 0) {
      marker_.draw(play);
    }
    if (ivyTable_ != kNoIvy) {
      ivy_.draw(play);
    }
  }

private:
  // An actor's feet on its floor near the eye, or where it stands when its draw keeps none, press
  // the trail.
  void step(uintptr_t actor, const float *eye) {
    const uintptr_t world = actor + kActorWorld;
    float far = 0.0F;
    for (int32_t i = 0; i < 3; i++) {
      const float d = guest::read<float>(world + i * sizeof(float)) - eye[i];
      far += d * d;
    }
    if (far > kSeen * kSeen) {
      return;
    }
    const auto floor = guest::read<float>(actor + kActorFloorHeight);
    const uintptr_t feet = actor + kActorShape + kActorShapeFeetPos;
    bool kept = false;
    for (int32_t foot = 0; foot < 2; foot++) {
      const uintptr_t at = feet + foot * 3 * sizeof(float);
      const float x = guest::read<float>(at);
      const float y = guest::read<float>(at + sizeof(float));
      const float z = guest::read<float>(at + 2 * sizeof(float));
      if (x != 0.0F || y != 0.0F || z != 0.0F) {
        press(x, y, z, floor);
        kept = true;
      }
    }
    if (!kept) {
      press(guest::read<float>(world), guest::read<float>(world + sizeof(float)),
            guest::read<float>(world + 2 * sizeof(float)), floor);
    }
  }

  // How hard a foot this high over its floor presses: fully when planted, none once lifted.
  static float weight(float y, float floor) {
    const float over = y - floor;
    if (over <= kPlanted) {
      return 1.0F;
    }
    return over >= kLifted ? 0.0F : (kLifted - over) * (1.0F / (kLifted - kPlanted));
  }

  // The point nearest the foot within kSameStep is pressed again; else the one most let go is moved
  // there.
  void press(float x, float y, float z, float floor) {
    const float hard = weight(y, floor);
    if (hard <= 0.0F) {
      return;
    }
    Point *target = &trail_[0];
    float nearest = kSameStep * kSameStep;
    bool same = false;
    for (Point &point : trail_) {
      const float d = (point.x - x) * (point.x - x) + (point.y - y) * (point.y - y) +
                      (point.z - z) * (point.z - z);
      if (point.press > 0.0F && d < nearest) {
        nearest = d;
        target = &point;
        same = true;
      }
    }
    if (!same) {
      for (Point &point : trail_) {
        if (point.press < target->press) {
          target = &point;
        }
      }
      placed_[target - trail_]++;
    }
    *target = {x, y, z, same && target->press > hard ? target->press : hard};
  }

  bool loaded_ = false;
  bool lawnHere_ = false;
  MarkerModel marker_;
  MarkerModel ivy_;
  uint8_t ivyTable_ = kNoIvy;
  uint32_t ticks_ = 0;
  Point trail_[kTrailPoints] = {};
  // Each point's count of moves to a new foot, and the trail and counts as the tick before left
  // them: an in-between blends a point only while its count is unchanged.
  uint32_t placed_[kTrailPoints] = {};
  Point before_[kTrailPoints] = {};
  uint32_t beforePlaced_[kTrailPoints] = {};
};

constinit LawnGrass lawnGrass;

// The game's grass cards, whose model the install names so (app/setup/models/grass.hpp).
bool grassCards(const void *model) {
  constexpr char kName[] = "z3d_grass_cards";
  const auto parts = guest::read<uintptr_t>(model, kModelParts);
  const auto manager = guest::read<uintptr_t>(parts + kModelPartsCmbManager);
  const auto cmb = guest::read<uintptr_t>(manager + kCmbManagerCmb);
  for (uint32_t i = 0; i < sizeof(kName); i++) {
    if (guest::read<char>(cmb + kCmbName + i) != kName[i]) {
      return false;
    }
  }
  return true;
}

} // namespace

void updateLawnGrass(void *play) {
  lawnGrass.update(static_cast<uint8_t *>(play));
}

void leaveLawnGrass() {
  lawnGrass.leave();
}

// Room_Draw's call of ModelQueue_Add (hooks.s): a room's models, but its grass cards where our lawn
// stands in for them.
void drawRoomModel(void *queue, void *model, int32_t arg) {
  if (options().grass == 0 || !grassCards(model)) {
    guest::function<QueueAddFn>(kModelQueueAdd)(queue, model, arg);
  }
}

// Gameplay_Draw's call of Actor_DrawAll (hooks.s): the actors, then the lawn's and the ivy's
// markers.
void drawActors(void *play, void *actorCtx) {
  guest::function<DrawAllFn>(kActorDrawAll)(play, actorCtx);
  lawnGrass.draw(static_cast<uint8_t *>(play));
}

} // namespace z3dmods::oot3d
