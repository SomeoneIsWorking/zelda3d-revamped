#include "install/set_rooms.hpp"

#include "base/work.hpp"
#include "imaging/png.hpp"
#include "install/stepped_rooms.hpp"
#include "models/bgcheck.hpp"
#include "models/grass.hpp"
#include "models/ground_blend.hpp"
#include "models/ground_uv.hpp"
#include "models/lawn.hpp"
#include "models/seams.hpp"
#include "models/zsi.hpp"
#include "vegetation/cards.hpp"
#include "vegetation/hidden_cards.hpp"
#include "vegetation/ivy.hpp"
#include "vegetation/moss.hpp"

#include <map>
#include <optional>
#include <regex>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace z3d::setup {
namespace {

using vegetation::VineNames;

std::map<std::string, vegetation::PlainWall> plainWalls(const json::Value &table) {
  std::map<std::string, vegetation::PlainWall> walls;
  for (const auto &[patch, wall] : json::object(table)) {
    vegetation::PlainWall &named = walls[patch];
    if (wall.string() != nullptr) {
      named.texture = json::string(wall);
      continue;
    }
    named.texture = json::string(json::at(wall, "texture"));
    for (const json::Value &sides : json::array(json::at(wall, "boxes"))) {
      std::array<double, 4> &box = named.boxes.emplace_back();
      for (size_t side = 0; side < box.size(); ++side) {
        box[side] = json::real(json::array(sides).at(side));
      }
    }
  }
  return walls;
}

// None for a set without ivy.
std::optional<VineNames> vineNames(const GameSet &set) {
  if (!set.ivy) {
    return std::nullopt;
  }
  const auto pattern = [](const std::optional<std::string> &text) {
    return text ? std::optional<std::regex>(*text) : std::nullopt;
  };
  return VineNames{.climbing = std::regex(*set.ivy),
                   .patches = pattern(set.regions),
                   .walls = plainWalls(set.regionWalls),
                   .moss = pattern(set.stems)};
}

struct Changed {
  const Files &files;
};
// `changed`'s files in place of `files`' own.
Files with(Files files, Changed changed) {
  for (const auto &[path, data] : changed.files) {
    files.insert_or_assign(path, data);
  }
  return files;
}

// The rooms `change` returns another file for.
template <typename Change> Files changedRooms(const Files &rooms, const Change &change) {
  std::vector<std::optional<Bytes>> made = each(rooms, [&](const auto &room) {
    return change(room.second);
  });
  Files changed;
  size_t number = 0;
  for (const auto &[path, data] : rooms) {
    if (std::optional<Bytes> &file = made[number++]; file && *file != data) {
      changed.emplace_hint(changed.end(), path, *std::move(file));
    }
  }
  return changed;
}

Files faded(const Files &rooms) {
  std::map<std::string, Files> scenes;
  for (const auto &[path, data] : rooms) {
    scenes[zsi::sceneOfRoom(path)].emplace(path, data);
  }
  Files changed;
  for (ground::Faded &scene : each(scenes, [](const auto &named) {
         return ground::fadedScene(named.second);
       })) {
    changed.merge(scene.rooms);
  }
  return changed;
}

Files mapped(const Files &rooms) {
  return changedRooms(rooms, [](const Bytes &room) -> std::optional<Bytes> {
    auto [mapped, textures] = ground::mappedRoom(room);
    return textures.empty() ? std::nullopt : std::optional(std::move(mapped));
  });
}

// Which cards leave the models of a set's rooms.
struct Cards {
  std::optional<std::regex> grass;
  std::optional<std::regex> moss;
};

// `rooms` that hold such cards, the grass's in an entry of its own and the moss's cut.
Files cleared(const Cards &cards, const Files &rooms) {
  Files changed;
  if (cards.grass) {
    changed = changedRooms(rooms, [&](const Bytes &room) {
      return std::optional(grass::withCardsApart(room, *cards.grass));
    });
  }
  if (cards.moss) {
    const Files cut = changedRooms(with(rooms, {changed}), [&](const Bytes &room) {
      return vegetation::cutMoss(room, *cards.moss);
    });
    changed = with(std::move(changed), {cut});
  }
  return changed;
}

// The rooms of `rooms` that another section of their place is drawn beside, split where they meet.
Files seamed(const Files &rooms) {
  Files changed;
  for (const auto &[path, data] : rooms) {
    if (std::optional<Bytes> split = seams::splitRoom(path, data)) {
      changed.emplace(path, *std::move(split));
    }
  }
  return changed;
}

// A layer's stepped rooms with the rest of what a set does to a room: the ground fades after the
// stairs, in what room they leave.
Files finished(Files stepped, const Cards &cards, const Files &floors) {
  std::set<std::string> scenes;
  Files rooms;
  for (const auto &[path, data] : stepped) {
    if (auto scene = zsi::sceneOf(path)) {
      scenes.insert(*std::move(scene));
      rooms.emplace(path, data);
    }
  }
  // A scene's rooms fade against each other, the unstepped ones too.
  Files whole;
  for (const auto &[path, data] : floors) {
    if (scenes.contains(zsi::sceneOfRoom(path))) {
      const auto changed = rooms.find(path);
      whole.emplace(path, changed != rooms.end() ? changed->second : data);
    }
  }
  for (auto &[path, data] : faded(whole)) {
    if (const auto room = rooms.find(path); room != rooms.end()) {
      room->second = data;
    }
  }
  rooms = with(rooms, {cleared(cards, rooms)});
  rooms = with(rooms, {seamed(rooms)});
  return with(std::move(stepped), {rooms});
}

} // namespace

SetRooms setRooms(const Kit &kit, const GameSet &set, const GameFiles &files,
                  const TexturePack *pack, const Bytes &code) {
  const auto [rooms, scenes] = files.scenes();
  const std::optional<VineNames> vines = vineNames(set);
  Cards cards;
  if (set.grass) {
    cards.grass.emplace(*set.grass);
  }
  if (vines) {
    cards.moss = vines->moss;
  }
  SetRooms made;
  made.files = mapped(rooms);
  const Files floors = with(rooms, {made.files});
  made.files = with(made.files, {faded(floors)});
  made.files = with(made.files, {cleared(cards, with(rooms, {made.files}))});
  made.files = with(made.files, {seamed(with(rooms, {made.files}))});
  if (!set.grass && !vines && !set.stairs) {
    return made;
  }
  const bgcheck::Rules rules(set.game->rules, kit.symbols(set.game->name), code);
  const std::map<std::string, int> ids = rules.sceneIds();
  if (set.stairs) {
    stairs::Paints paints(pack);
    stairs::StoneTextures stone(pack, readPng(kit.glyph("stairs", "stone")));
    const std::vector<StairsLayer> layers = stairsLayers(kit, set.game->name, stone);
    const std::regex named(*set.stairs, std::regex::ECMAScript | std::regex::icase);
    std::vector<Files> stepped = steppedRooms(floors, named, scenes, paints, layers, rules, ids);
    for (size_t layer = 0; layer < layers.size(); ++layer) {
      made.stairs.emplace(layers[layer].folder, finished(std::move(stepped[layer]), cards, floors));
    }
    made.stone = stone.packImages();
  }
  lawn::Lawns lawns;
  if (set.grass) {
    lawns = lawn::lawns(rooms, ids);
    made.files.merge(lawns.files);
  }
  vegetation::IvyFiles ivy;
  if (vines) {
    // The vines grow over the climbable patches' triangles alone; the game draws its cards whole.
    const Files climbing = with(rooms, {vegetation::patchRooms(rooms, *vines, scenes)});
    ivy = vegetation::ivyFiles(climbing, *vines, ids);
    made.files.merge(ivy.files);
    if (!ivy.ivy.empty()) {
      made.hiddenVines = vegetation::hiddenCards(climbing, *vines, pack);
    }
  }
  if (!lawns.scenes.empty() || !ivy.ivy.empty() || !ivy.hanging.empty()) {
    made.files.emplace(vegetation::kVineScenes,
                       vegetation::vineScenes(ivy.ivy, ivy.hanging, lawns.scenes));
  }
  return made;
}

} // namespace z3d::setup
