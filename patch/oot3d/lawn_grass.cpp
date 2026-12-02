// Lawn grass drawn by the game near the camera (docs/plans/3d-vegetation.md): the install's tuft
// models (tools/z3dmods/lawn.py), each made as an actor's model is (decomp docs/frame.md "Models"),
// placed over the scene's table of tufts.
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "romfs_file.hpp"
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
using DeleteFn = void (*)(void *model);
using DrawAllFn = void (*)(void *play, void *actorCtx);
using LightsInitFn = void (*)(void *lights);
using NewLightsFn = uint8_t *(*)(void *lightCtx, void *gfx);
using BindAllFn = void (*)(void *lights, void *listHead, const float *position);
using LightsDrawFn = void (*)(void *lights, void *modelLights);

inline constexpr char kScenesPath[] = "rom:/grass/scenes.bin";
inline constexpr char kModelsPath[] = "rom:/grass/tufts.bin";
inline constexpr char kTablePrefix[] = "rom:/grass/";
inline constexpr char kTableSuffix[] = ".bin";
// gResourceAllocator's and gModelLightsAllocator's vtable entry that allocates.
inline constexpr uint32_t kAllocEntry = 3 * sizeof(uint32_t);
// The palette's size the install builds at most (lawn.PALETTE).
inline constexpr int32_t kColors = 16;
// Tufts drawn at most, of the model queue's 0x200 the actors share.
inline constexpr int32_t kMostDrawn = 256;
inline constexpr int32_t kMostSeen = 1024;
// Tuft models made at most, over every colour.
inline constexpr int32_t kModels = 384;
// A model's vtable entry that destroys and frees it.
inline constexpr uint32_t kModelDeleteEntry = sizeof(uint32_t);
// Tufts within this many world units of where the camera looks, and ahead of the eye, are drawn.
inline constexpr float kReach = 320.0F;
// How far behind the eye a tuft still draws, for the blades that lean into view.
inline constexpr float kBehind = 40.0F;
inline constexpr int32_t kMatrixFloats = 12;
inline constexpr int32_t kTurns = 16;
// What a table leaves of the system arena's largest free block besides the block of the largest
// room not loaded.
inline constexpr uint32_t kArenaMargin = 0x40000;
// A scene's entry in the scenes file: its table's size, then its rooms' blocks (lawn.scenes).
inline constexpr int32_t kRooms = 16;
inline constexpr uint32_t kSceneEntry = (1 + kRooms) * sizeof(uint32_t);

// A scene table's header and tuft (lawn.table).
struct TableHead {
  uint32_t count;
  uint16_t columns;
  uint16_t rows;
  float lowX;
  float lowZ;
  float cell;
};

// x and z in 256ths of the tuft's cell, y in world units, the colour's index and the turn.
struct Tuft {
  uint8_t x;
  uint8_t z;
  uint8_t yLow;
  uint8_t yHigh;
  uint8_t colorTurn;

  float y() const {
    return static_cast<float>(static_cast<int16_t>(yLow | yHigh << 8));
  }
  uint8_t color() const {
    return colorTurn >> 4;
  }
  uint8_t turn() const {
    return colorTurn & 0xF;
  }
};

static_assert(sizeof(TableHead) == 20 && sizeof(Tuft) == 5);

constexpr double sine(double angle) {
  double term = angle;
  double sum = angle;
  for (int32_t n = 1; n < 12; n++) {
    term *= -angle * angle / ((2 * n) * (2 * n + 1));
    sum += term;
  }
  return sum;
}

struct Turns {
  float sin[kTurns];
  float cos[kTurns];
};

constexpr Turns makeTurns() {
  constexpr double kPi = 3.14159265358979323846;
  Turns out{};
  for (int32_t i = 0; i < kTurns; i++) {
    const double angle = 2 * kPi * i / kTurns - kPi;
    out.sin[i] = static_cast<float>(sine(angle));
    out.cos[i] = static_cast<float>(sine(angle + kPi / 2));
  }
  return out;
}

inline constexpr Turns kTurnTable = makeTurns();

struct Seen {
  float distance;
  float x;
  float z;
  uint32_t index;
};

// A drawn tuft: where, its colour and turn, and its model's index in the colour's pool.
struct Placed {
  float x;
  float y;
  float z;
  uint8_t color;
  uint8_t turn;
  uint16_t slot;
};

class LawnGrass {
public:
  void update(uint8_t *play) {
    if (!loaded_) {
      loaded_ = true;
      load();
    }
    const auto scene = static_cast<uint32_t>(guest::read<int16_t>(play, kPlaySceneNum));
    // One past the scene, so the zero the object starts with is no scene.
    if (scene + 1 != scenePlusOne_) {
      enter(play, scene);
    }
    pick(play);
  }

  // The play state ends: its scene's table and the tufts' models go before the next scene loads.
  void leave() {
    drawn_ = 0;
    for (int32_t color = 0; color < colors_; color++) {
      while (made_[color] > 0) {
        unmake(color);
      }
    }
    scenePlusOne_ = 0;
    if (table_ != nullptr) {
      freeRomFile(table_);
      table_ = nullptr;
    }
  }

  void draw(uint8_t *play) {
    if (drawn_ == 0) {
      return;
    }
    light(play);
    for (int32_t i = 0; i < drawn_; i++) {
      const Placed &tuft = placed_[i];
      void *model = pools_[tuft.color][tuft.slot];
      const float s = kTurnTable.sin[tuft.turn];
      const float c = kTurnTable.cos[tuft.turn];
      const float matrix[kMatrixFloats] = {c, 0, s, tuft.x, 0, 1, 0, tuft.y, -s, 0, c, tuft.z};
      guest::write<uint8_t>(model, kModelDrawn, 1);
      guest::function<SetMatrixFn>(kModelSetMatrix)(model, matrix);
      guest::function<QueueFn>(kModelQueue)(model, 0);
    }
  }

private:
  static void *allocate(uintptr_t allocatorAt, uint32_t size) {
    const auto allocator = guest::read<uintptr_t>(allocatorAt);
    const auto alloc = guest::read<AllocFn>(guest::read<uintptr_t>(allocator) + kAllocEntry);
    return alloc(reinterpret_cast<void *>(allocator), size, kModelsPath, 0);
  }

  // The scenes' list and a CMB manager a palette colour; the models come as the tufts need them.
  void load() {
    scenes_ = static_cast<uint8_t *>(readRomFile(kScenesPath));
    auto *file = static_cast<uint8_t *>(readRomFile(kModelsPath));
    if (scenes_ == nullptr || file == nullptr) {
      return;
    }
    colors_ = static_cast<int32_t>(guest::read<uint32_t>(file, 0));
    colors_ = colors_ < kColors ? colors_ : kColors;
    for (int32_t i = 0; i < colors_; i++) {
      void *cmb = file + guest::read<uint32_t>(file, sizeof(uint32_t) + 2 * sizeof(uint32_t) * i);
      void *manager = allocate(kResourceAllocator, kCmbManagerSize);
      guest::function<CmbInitFn>(kCmbManagerInit)(manager, cmb);
      guest::write<uintptr_t>(manager, kCmbManagerOwner, kModelSystem + kModelSystemCmbOwner);
      guest::function<CmbUploadFn>(kCmbManagerUpload)(manager, 1);
      managers_[i] = manager;
    }
    // Every tuft shares one lights context, lit as a room's is (draw).
    auto *factory = guest::read<uint8_t *>(kModelSystem + kModelSystemFactory);
    lights_ = allocate(kModelLightsAllocator, kModelLightsSize);
    guest::function<LightsInitFn>(kModelLightsInit)(lights_);
    guest::write<uint32_t>(lights_, 0, guest::read<uint32_t>(factory, kModelFactoryLightsOwner));
  }

  // The scene's table, when the install made one.
  void enter(uint8_t *play, uint32_t scene) {
    leave();
    scenePlusOne_ = scene + 1;
    if (scenes_ == nullptr || colors_ == 0 || scene >= guest::read<uint32_t>(scenes_, 0)) {
      return;
    }
    // The file loader does not check its allocation: a table goes only where it leaves room for
    // the largest of the scene's rooms not loaded; a loaded room's block is its own again.
    const uint8_t *entry = scenes_ + sizeof(uint32_t) + kSceneEntry * scene;
    const uint32_t size = guest::read<uint32_t>(entry, 0);
    const int8_t current = guest::read<int8_t>(play, kPlayRoomCtx + kRoomCtxCurRoomNum);
    const int8_t previous = guest::read<int8_t>(play, kPlayRoomCtx + kRoomCtxPrevRoomNum);
    uint32_t reserve = 0;
    for (int32_t room = 0; room < kRooms; room++) {
      const uint32_t block = guest::read<uint32_t>(entry, sizeof(uint32_t) * (1 + room));
      if (room != current && room != previous && block > reserve) {
        reserve = block;
      }
    }
    if (size == 0 || largestFree() < size + reserve + kArenaMargin) {
      return;
    }
    char path[sizeof(kTablePrefix) + 5 + sizeof(kTableSuffix)];
    char *at = path;
    for (const char *c = kTablePrefix; *c != 0; c++) {
      *at++ = *c;
    }
    char digits[5];
    int32_t count = 0;
    for (uint32_t left = scene; count == 0 || left != 0; left /= 10) {
      digits[count++] = static_cast<char>('0' + left % 10);
    }
    while (count > 0) {
      *at++ = digits[--count];
    }
    for (const char *c = kTableSuffix; *c != 0; c++) {
      *at++ = *c;
    }
    *at = 0;
    table_ = static_cast<uint8_t *>(readRomFile(path));
    if (table_ == nullptr) {
      return;
    }
    head_ = reinterpret_cast<const TableHead *>(table_);
    starts_ = reinterpret_cast<const uint32_t *>(table_ + sizeof(TableHead));
    tufts_ = reinterpret_cast<const Tuft *>(starts_ + head_->columns * head_->rows + 1);
  }

  // The system arena's largest free block.
  static uint32_t largestFree() {
    uint32_t largest = 0;
    for (auto node = guest::read<uintptr_t>(kSystemArena); node != 0;
         node = guest::read<uintptr_t>(node + kArenaNodeNext)) {
      const uint32_t size = guest::read<uint32_t>(node + kArenaNodeSize);
      if (guest::read<uint16_t>(node + kArenaNodeIsFree) != 0 && size > largest) {
        largest = size;
      }
    }
    return largest;
  }

  // The tufts nearest where the camera looks within kReach and ahead of the eye, at most kMostDrawn.
  void pick(uint8_t *play) {
    drawn_ = 0;
    if (table_ == nullptr) {
      return;
    }
    const uint8_t *view = play + kPlayView;
    const float ex = guest::read<float>(view, kViewEye);
    const float ez = guest::read<float>(view, kViewEye + 2 * sizeof(float));
    const float ax = guest::read<float>(view, kViewAt);
    const float az = guest::read<float>(view, kViewAt + 2 * sizeof(float));
    const float fx = ax - ex;
    const float fz = az - ez;
    const float behind = kBehind * kBehind * (fx * fx + fz * fz);
    const float step = head_->cell / 256.0F;
    const int32_t lowColumn = column(ax - kReach);
    const int32_t highColumn = column(ax + kReach);
    const int32_t lowRow = row(az - kReach);
    const int32_t highRow = row(az + kReach);
    int32_t seen = 0;
    for (int32_t r = lowRow; r <= highRow; r++) {
      const float cellZ = head_->lowZ + static_cast<float>(r) * head_->cell;
      for (int32_t c = lowColumn; c <= highColumn; c++) {
        const float cellX = head_->lowX + static_cast<float>(c) * head_->cell;
        const int32_t cell = r * head_->columns + c;
        for (uint32_t i = starts_[cell]; i < starts_[cell + 1] && seen < kMostSeen; i++) {
          const float x = cellX + static_cast<float>(tufts_[i].x) * step;
          const float z = cellZ + static_cast<float>(tufts_[i].z) * step;
          const float distance = (x - ax) * (x - ax) + (z - az) * (z - az);
          const float ahead = (x - ex) * fx + (z - ez) * fz;
          if (distance < kReach * kReach && (ahead >= 0 || ahead * ahead < behind)) {
            seen_[seen++] = {distance, x, z, i};
          }
        }
      }
    }
    if (seen > kMostDrawn) {
      nearest(seen, kMostDrawn);
      seen = kMostDrawn;
    }
    for (int32_t color = 0; color < colors_; color++) {
      wanted_[color] = 0;
    }
    for (int32_t i = 0; i < seen; i++) {
      const uint8_t color = tufts_[seen_[i].index].color();
      wanted_[color < colors_ ? color : 0] += color < colors_ ? 1 : 0;
    }
    fit();
    for (int32_t color = 0; color < colors_; color++) {
      wanted_[color] = 0;
    }
    for (int32_t i = 0; i < seen; i++) {
      const Tuft &tuft = tufts_[seen_[i].index];
      const uint8_t color = tuft.color();
      if (color < colors_ && wanted_[color] < made_[color]) {
        placed_[drawn_++] = {seen_[i].x, tuft.y(), seen_[i].z, color, tuft.turn(),
                             static_cast<uint16_t>(wanted_[color]++)};
      }
    }
  }

  int32_t column(float x) const {
    return clamp(static_cast<int32_t>((x - head_->lowX) / head_->cell), head_->columns);
  }

  int32_t row(float z) const {
    return clamp(static_cast<int32_t>((z - head_->lowZ) / head_->cell), head_->rows);
  }

  static int32_t clamp(int32_t value, int32_t count) {
    return value < 0 ? 0 : value >= count ? count - 1 : value;
  }

  // Moves the `keep` nearest of the first `count` seen tufts to the front (quickselect).
  void nearest(int32_t count, int32_t keep) {
    int32_t low = 0;
    int32_t high = count - 1;
    while (low < high) {
      const float pivot = seen_[(low + high) / 2].distance;
      int32_t i = low;
      int32_t j = high;
      while (i <= j) {
        while (seen_[i].distance < pivot) {
          i++;
        }
        while (seen_[j].distance > pivot) {
          j--;
        }
        if (i <= j) {
          const Seen swap = seen_[i];
          seen_[i++] = seen_[j];
          seen_[j--] = swap;
        }
      }
      if (keep - 1 <= j) {
        high = j;
      } else if (keep - 1 >= i) {
        low = i;
      } else {
        return;
      }
    }
  }

  // Each colour's pool made as large as `wanted_`, within kModels: the spare models of colours that
  // want fewer go first. Made in the update so the draw only places them.
  void fit() {
    int32_t total = 0;
    for (int32_t color = 0; color < colors_; color++) {
      total += made_[color] + (wanted_[color] > made_[color] ? wanted_[color] - made_[color] : 0);
    }
    for (int32_t color = 0; color < colors_ && total > kModels; color++) {
      while (made_[color] > wanted_[color] && total > kModels) {
        unmake(color);
        total--;
      }
    }
    auto *factory = guest::read<uint8_t *>(kModelSystem + kModelSystemFactory);
    void *shared = guest::read<void *>(factory, kModelFactorySharedContext);
    guest::write<void *>(factory, kModelFactorySharedContext, lights_);
    for (int32_t color = 0; color < colors_; color++) {
      while (made_[color] < wanted_[color]) {
        void *model = guest::function<CreateFn>(kModelFactoryCreate)(factory, managers_[color], 1);
        if (model == nullptr) {
          break;
        }
        pools_[color][made_[color]++] = model;
      }
    }
    guest::write<void *>(factory, kModelFactorySharedContext, shared);
  }

  // A model with the shared lights frees its parts and not the lights (decomp docs/frame.md).
  void unmake(int32_t color) {
    void *model = pools_[color][--made_[color]];
    guest::function<DeleteFn>(guest::read<uintptr_t>(guest::read<uintptr_t>(model, 0) + kModelDeleteEntry))(model);
  }

  // Lit as Gameplay_Draw lights the rooms' models (Room_LightAll): the scene's lights, no point lights.
  void light(uint8_t *play) {
    void *lightCtx = play + kPlayLightCtx;
    uint8_t *bound = guest::function<NewLightsFn>(kLightContextNewLights)(lightCtx, guest::read<void *>(play, 0));
    guest::function<BindAllFn>(kLightsBindAll)(bound, guest::read<void *>(lightCtx, 0), nullptr);
    guest::function<LightsDrawFn>(kLightsDrawRoom)(bound, lights_);
  }

  bool loaded_ = false;
  uint32_t scenePlusOne_ = 0;
  uint8_t *scenes_ = nullptr;
  int32_t colors_ = 0;
  void *managers_[kColors] = {};
  void *lights_ = nullptr;
  uint8_t *table_ = nullptr;
  const TableHead *head_ = nullptr;
  const uint32_t *starts_ = nullptr;
  const Tuft *tufts_ = nullptr;
  int32_t made_[kColors] = {};
  void *pools_[kColors][kMostDrawn] = {};
  Seen seen_[kMostSeen] = {};
  int32_t wanted_[kColors] = {};
  Placed placed_[kMostDrawn] = {};
  int32_t drawn_ = 0;
};

constinit LawnGrass lawnGrass;

} // namespace

void updateLawnGrass(void *play) {
  lawnGrass.update(static_cast<uint8_t *>(play));
}

void leaveLawnGrass() {
  lawnGrass.leave();
}

// Gameplay_Draw's call of Actor_DrawAll (hooks.s): the actors, then the grass.
void drawActors(void *play, void *actorCtx) {
  guest::function<DrawAllFn>(kActorDrawAll)(play, actorCtx);
  lawnGrass.draw(static_cast<uint8_t *>(play));
}

} // namespace z3dmods::oot3d
