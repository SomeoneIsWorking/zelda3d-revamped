// The games' room and scene files (.zsi): a room's models, a scene's collision.
//
// Command layout after noclip.website's src/OcarinaOfTime3D/zsi.ts (MIT, Jasper St. Pierre and
// contributors); the collision after decomp/oot3d docs/notes/scene_collision.md.
#pragma once

#include "base/bytes.hpp"
#include "base/vectors.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace z3d::setup::zsi {

// Bytes that may be added to a room file. A loaded room takes three times its file in the system
// arena (decomp arena.md), and Kakariko with its stepped room leaves 4.3 MB of it free.
inline constexpr size_t kRoomGrowth = 0x100000;

// The scene file a room file belongs to; none when `path` is not a room.
[[nodiscard]] std::optional<std::string> sceneOf(std::string_view path);
// The same of a path that is a room's; throws when it is not.
[[nodiscard]] std::string sceneOfRoom(std::string_view path);

// A radius around 0 that holds a whole room.
inline constexpr double kEverywhere = 10000.0;
// A mesh entry added to a room: the game draws its model moved to its centre.
struct Entry {
  Vec3 centre{};
  double radius = 0.0;
  Bytes model;
};

struct Room {
  Bytes data;
  // File offsets of every header command, the main setup's and the alternates'.
  std::vector<size_t> commands;
  // File offsets of every model pointer that is set.
  std::vector<size_t> modelPointers;

  [[nodiscard]] static Room parse(Bytes data);

  // File offsets of the room's models.
  [[nodiscard]] std::vector<size_t> models() const;
  // Where the game draws the model at a file offset: its entry's centre, which its own places are
  // from.
  [[nodiscard]] Vec3 centreOf(size_t model) const;
  // File offsets of the first mesh entry's opaque and translucent model: the room's own, before any
  // entry an install added.
  [[nodiscard]] std::pair<std::optional<size_t>, std::optional<size_t>> firstEntry() const;
  // The bytes from a model's start on, for cmb::Model::parse.
  [[nodiscard]] View from(size_t model) const {
    return View(data).subspan(model);
  }
  // More mesh entries, drawn opaque.
  [[nodiscard]] Bytes withEntries(const std::vector<Entry> &entries) const;
  // The model at a file offset replaced; everything after it moves.
  [[nodiscard]] Bytes withModel(size_t model, View cmb) const;

private:
  [[nodiscard]] size_t meshHeader() const;
};

using Corner = std::array<int, 3>;

inline constexpr int kNormalOne = 32767;
// The vertex a triangle's corner names; the bits above are its flags.
inline constexpr uint16_t kVertexIndex = 0x1FFF;

// A collision triangle. `corners` keep their flags.
struct Polygon {
  uint16_t surface = 0;
  std::array<uint16_t, 3> corners{};
  std::array<int16_t, 3> normal{};
  float distance = 0.0F;
  // The format's remaining word, kept as read.
  int16_t word = 0;

  bool operator==(const Polygon &) const = default;
  [[nodiscard]] std::array<size_t, 3> vertices() const {
    return {static_cast<size_t>(corners[0] & kVertexIndex),
            static_cast<size_t>(corners[1] & kVertexIndex),
            static_cast<size_t>(corners[2] & kVertexIndex)};
  }
  // Passed through by actors; the camera and projectiles still meet it.
  [[nodiscard]] Polygon passedByActors() const;
  // This triangle's surface over other corners, with its plane computed and its flags kept.
  [[nodiscard]] Polygon over(const std::array<uint16_t, 3> &named,
                             const std::vector<Corner> &positions) const;
};

// A scene file's collision: its vertices (whole numbers, world space) and triangles.
struct Scene {
  Bytes data;
  size_t header = 0;
  std::vector<Corner> vertices;
  std::vector<Polygon> polygons;
  // The camera type set by the time the game reads the collision.
  int cameraTypeAtCollision = 0;

  [[nodiscard]] static Scene parse(Bytes data);

  // The collision's surface types, each its two words.
  [[nodiscard]] std::vector<std::array<uint32_t, 2>> surfaceTypes() const;
  // The collision's lowest and highest corner, as its header has them.
  [[nodiscard]] std::pair<Corner, Corner> bounds() const;
  // Other vertices and triangles, written after everything else.
  [[nodiscard]] Bytes withCollision(const std::vector<Corner> &newVertices,
                                    const std::vector<Polygon> &newPolygons) const;
};

} // namespace z3d::setup::zsi
