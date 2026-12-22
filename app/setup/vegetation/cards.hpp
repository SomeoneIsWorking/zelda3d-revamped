// The flat cards the games paint their vines on: which of a room's meshes they are, and the faces
// the ivy grows over.
#pragma once

#include "base/bytes.hpp"
#include "models/cmb.hpp"
#include "models/zsi.hpp"
#include "vegetation/growth.hpp"

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <regex>
#include <string>
#include <vector>

namespace z3d::setup::vegetation {

// The plain wall beside a climbable patch, painted over it under the ivy.
struct PlainWall {
  std::string texture;
  // The texel boxes (left, top, right, bottom) of it that carry on the walls at the patch's sides,
  // laid top to bottom; the whole texture when there are none.
  std::vector<std::array<double, 4>> boxes;
};

// A set's vines, by the names of the textures that paint them.
struct VineNames {
  // Climbable cards, cut out by their alpha.
  std::regex climbing;
  // Opaque cards that paint vines on part of a climbable wall.
  std::optional<std::regex> patches;
  // Each patch's texture, to its plain wall.
  std::map<std::string, PlainWall> walls;
  // Moss with stems hanging under it.
  std::optional<std::regex> moss;

  [[nodiscard]] bool patch(const std::string &texture) const;
  // Whether ivy grows on it: a climbable card or patch.
  [[nodiscard]] bool grown(const std::string &texture) const;
};

// Numbers of triangles.
using Group = std::vector<size_t>;

struct CardCorner {
  Vec3 position{};
  Vec3 normal{};
  std::array<double, 4> color{};
  // From the texture's top left; whole textures on when it repeats.
  Vec2 texel{};
};

// A card's mesh, its corners' texels those of its texture.
struct Card {
  Vec2 size{};
  std::vector<cmb::Triangle> triangles;
  std::vector<CardCorner> corners;
  // The triangles joined by shared corners.
  std::vector<Group> groups;

  Card(const cmb::Model &model, size_t mesh);
  [[nodiscard]] std::array<CardCorner, 3> triangle(size_t number) const;
  // Whether a group is a sprite beside the vine art: it wears less than half the texture both ways.
  [[nodiscard]] bool sprite(const Group &group) const;
};

// What a card's mesh can keep of its vertices, of what it reads by vertex.
[[nodiscard]] cmb::Slices cardSlices(const cmb::Model &model, const cmb::Shape &shape);
// `mesh`'s triangles replaced by those of `vertices`, three after three.
[[nodiscard]] cmb::Model withTriangles(const cmb::Model &model, size_t mesh,
                                       const cmb::Columns &vertices);

// A room and its first model.
struct RoomModel {
  zsi::Room room;
  size_t at = 0;
  cmb::Model model;
  // Whether the room has no other.
  bool alone = false;

  [[nodiscard]] Bytes with(const cmb::Model &changed) const;
};
// None in a room without a model.
[[nodiscard]] std::optional<RoomModel> roomModel(const Bytes &room);

using Wanted = std::function<bool(const std::string &)>;
// The model's meshes whose texture's name `wanted` takes.
[[nodiscard]] std::vector<size_t> cardsOf(const cmb::Model &model, const Wanted &wanted);
// The texture a mesh of cardsOf wears.
[[nodiscard]] const Texture &textureOf(const cmb::Model &model, size_t mesh);

// Calls visit(model, mesh, texture) for every mesh of the rooms' first models whose texture's name
// `wanted` takes, in the rooms' order.
void forCards(const Files &rooms, const Wanted &wanted,
              const std::function<void(const cmb::Model &, size_t, const Texture &)> &visit);

// A room's climbable cards, sprites left out but on a patch.
[[nodiscard]] std::vector<std::vector<Face>> climbableCards(const Bytes &room,
                                                            const VineNames &names);

// Every room with a climbable patch's card, each such card cut down to its triangles on its scene's
// climbable walls, or left out where it has none: what the ivy grows over, not what the game draws.
// `scenes` are the scene files. Of rooms that draw one patch, the first keeps it.
[[nodiscard]] Files patchRooms(const Files &rooms, const Files &scenes, const VineNames &names);

} // namespace z3d::setup::vegetation
