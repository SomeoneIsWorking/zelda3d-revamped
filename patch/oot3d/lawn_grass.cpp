// Lawn grass (docs/plans/3d-vegetation.md): the install's marker model, one tuft of white blades
// in the lawn's material (tools/z3dmods/lawn.py), drawn once a frame after the actors, lit as the
// rooms are. The z3d app's renderer draws that draw once a tuft of the scene's lawn; the link
// block tells the app the marker's vertices, the scene, and what each draw's blades bend from.
// Ivy's marker (tools/z3dmods/ivy.py), a leaf and a stem step in the climbable cards' material, is
// drawn the same way right after it, once a leaf or step of the scene's ivy.
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "options.hpp"
#include "romfs_file.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

namespace {

using AllocFn = void *(*)(void *allocator, uint32_t size, const char *file, uint32_t line);
using CmbInitFn = void (*)(void *manager, void *cmb);
using CmbUploadFn = uint32_t (*)(void *manager, int32_t gpu);
using CreateFn = void *(*)(void *factory, void *manager, int32_t shared);
using SetMatrixFn = void (*)(void *model, const float *matrix);
using QueueFn = void (*)(void *model, int32_t arg);
using DrawAllFn = void (*)(void *play, void *actorCtx);
using LightsInitFn = void (*)(void *lights);
using NewLightsFn = uint8_t *(*)(void *lightCtx, void *gfx);
using BindAllFn = void (*)(void *lights, void *listHead, const float *position);
using LightsDrawFn = void (*)(void *lights, void *modelLights);

inline constexpr char kMarkerPath[] = "rom:/grass/marker.cmb";
inline constexpr char kIvyMarkerPath[] = "rom:/ivy/marker.cmb";
// gResourceAllocator's and gModelLightsAllocator's vtable entry that allocates.
inline constexpr uint32_t kAllocEntry = 3 * sizeof(uint32_t);
inline constexpr int32_t kMatrixFloats = 12;
inline constexpr float kIdentity[kMatrixFloats] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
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
      load();
    }
    ticks_++;
    for (Point &point : trail_) {
      point.press = point.press * kLetGo > kLetGone ? point.press * kLetGo : 0.0F;
    }
    float eye[3];
    for (int32_t i = 0; i < 3; i++) {
      eye[i] = guest::read<float>(play, kPlayView + kViewEye + i * sizeof(float));
    }
    for (const uint32_t category : kWalkers) {
      for (auto actor = guest::read<uintptr_t>(play, kPlayActorCtx + kActorCtxLists +
                                                         category * kActorListEntrySize + kActorListHead);
           actor != 0; actor = guest::read<uintptr_t>(actor + kActorNext)) {
        step(actor, eye);
      }
    }
    if (marker_ != nullptr) {
      slotLink().lawn_scene = static_cast<uint16_t>(guest::read<int16_t>(play, kPlaySceneNum) + 1);
    }
  }

  // The play state ends: no lawn until the next one updates.
  void leave() {
    slotLink().lawn_scene = 0;
    for (Point &point : trail_) {
      point.press = 0.0F;
    }
  }

  void draw(uint8_t *play) {
    if (marker_ == nullptr) {
      return;
    }
    volatile SlotLink &link = slotLink();
    link.lawn_ticks = static_cast<float>(ticks_) + link.draw_fraction;
    const uint8_t *view = play + kPlayView;
    for (int32_t i = 0; i < 3; i++) {
      link.lawn_eye[i] = guest::read<float>(view, kViewEye + i * sizeof(float));
      link.lawn_at[i] = guest::read<float>(view, kViewAt + i * sizeof(float));
    }
    for (int32_t i = 0; i < kTrailPoints; i++) {
      link.lawn_trail[4 * i] = trail_[i].x;
      link.lawn_trail[4 * i + 1] = trail_[i].y;
      link.lawn_trail[4 * i + 2] = trail_[i].z;
      link.lawn_trail[4 * i + 3] = trail_[i].press;
    }
    light(play);
    void *const models[] = {marker_, options().ivy != 0 ? ivy_ : nullptr};
    for (void *model : models) {
      if (model != nullptr) {
        guest::write<uint8_t>(model, kModelDrawn, 1);
        guest::function<SetMatrixFn>(kModelSetMatrix)(model, kIdentity);
        guest::function<QueueFn>(kModelQueue)(model, 0);
      }
    }
  }

private:
  static void *allocate(uintptr_t allocatorAt, uint32_t size) {
    const auto allocator = guest::read<uintptr_t>(allocatorAt);
    const auto alloc = guest::read<AllocFn>(guest::read<uintptr_t>(allocator) + kAllocEntry);
    return alloc(reinterpret_cast<void *>(allocator), size, kMarkerPath, 0);
  }

  // The markers, made as an actor's model is (decomp docs/frame.md "Models") with lights of their
  // own that draw() lights. No ivy marker is made without a lawn's.
  void load() {
    auto *factory = guest::read<uint8_t *>(kModelSystem + kModelSystemFactory);
    lights_ = allocate(kModelLightsAllocator, kModelLightsSize);
    guest::function<LightsInitFn>(kModelLightsInit)(lights_);
    guest::write<uint32_t>(lights_, 0, guest::read<uint32_t>(factory, kModelFactoryLightsOwner));
    uint32_t vertices = 0;
    marker_ = make(kMarkerPath, factory, vertices);
    if (marker_ == nullptr) {
      return;
    }
    slotLink().lawn_marker = vertices;
    ivy_ = make(kIvyMarkerPath, factory, vertices);
    if (ivy_ != nullptr) {
      slotLink().ivy_marker = vertices;
    }
  }

  // A marker's model lit by lights_, and the GPU address of its positions; its CMB manager,
  // uploaded as ZAR_GetCMBByIndex makes one. None when the install made no such file.
  void *make(const char *path, uint8_t *factory, uint32_t &vertices) {
    void *cmb = readRomFile(path);
    if (cmb == nullptr) {
      return nullptr;
    }
    void *manager = allocate(kResourceAllocator, kCmbManagerSize);
    guest::function<CmbInitFn>(kCmbManagerInit)(manager, cmb);
    guest::write<uintptr_t>(manager, kCmbManagerOwner, kModelSystem + kModelSystemCmbOwner);
    guest::function<CmbUploadFn>(kCmbManagerUpload)(manager, 1);
    void *shared = guest::read<void *>(factory, kModelFactorySharedContext);
    guest::write<void *>(factory, kModelFactorySharedContext, lights_);
    void *model = guest::function<CreateFn>(kModelFactoryCreate)(factory, manager, 1);
    guest::write<void *>(factory, kModelFactorySharedContext, shared);
    vertices = guest::read<uint32_t>(manager, kCmbManagerVertices);
    return model;
  }

  // An actor's feet on its floor near the eye, or where it stands when its draw keeps none, press the trail.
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

  // The point nearest the foot within kSameStep is pressed again; else the one most let go is moved there.
  void press(float x, float y, float z, float floor) {
    const float hard = weight(y, floor);
    if (hard <= 0.0F) {
      return;
    }
    Point *target = &trail_[0];
    float nearest = kSameStep * kSameStep;
    bool same = false;
    for (Point &point : trail_) {
      const float d = (point.x - x) * (point.x - x) + (point.y - y) * (point.y - y) + (point.z - z) * (point.z - z);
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
    }
    *target = {x, y, z, same && target->press > hard ? target->press : hard};
  }

  // Lit as Gameplay_Draw lights the rooms' models (Room_LightAll): the scene's lights, no point lights.
  void light(uint8_t *play) {
    void *lightCtx = play + kPlayLightCtx;
    uint8_t *bound = guest::function<NewLightsFn>(kLightContextNewLights)(lightCtx, guest::read<void *>(play, 0));
    guest::function<BindAllFn>(kLightsBindAll)(bound, guest::read<void *>(lightCtx, 0), nullptr);
    guest::function<LightsDrawFn>(kLightsDrawRoom)(bound, lights_);
  }

  bool loaded_ = false;
  void *marker_ = nullptr;
  void *ivy_ = nullptr;
  void *lights_ = nullptr;
  uint32_t ticks_ = 0;
  Point trail_[kTrailPoints] = {};
};

constinit LawnGrass lawnGrass;

} // namespace

void updateLawnGrass(void *play) {
  lawnGrass.update(static_cast<uint8_t *>(play));
}

void leaveLawnGrass() {
  lawnGrass.leave();
}

// Gameplay_Draw's call of Actor_DrawAll (hooks.s): the actors, then the lawn's marker.
void drawActors(void *play, void *actorCtx) {
  guest::function<DrawAllFn>(kActorDrawAll)(play, actorCtx);
  lawnGrass.draw(static_cast<uint8_t *>(play));
}

} // namespace z3dmods::oot3d
