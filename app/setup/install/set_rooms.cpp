#include "install/set_rooms.hpp"

#include "base/work.hpp"
#include "models/bgcheck.hpp"
#include "models/grass.hpp"
#include "models/ground_blend.hpp"
#include "models/ground_uv.hpp"
#include "models/lawn.hpp"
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

// `changed`'s files in place of `files`' own.
Files with(Files files, const Files &changed) {
  for (const auto &[path, data] : changed) {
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
    scenes[*zsi::sceneOf(path)].emplace(path, data);
  }
  Files changed;
  for (ground::Faded &scene : each(scenes, [](const auto &named) {
         return ground::fadedScene(named.second);
       })) {
    changed.merge(scene.rooms);
  }
  return changed;
}

// The rooms' ground and cards, each step on what the last one left.
Files grounds(const GameSet &set, const std::optional<VineNames> &vines, const Files &rooms) {
  Files changed = changedRooms(rooms, [](const Bytes &room) -> std::optional<Bytes> {
    auto [mapped, textures] = ground::mappedRoom(room);
    return textures.empty() ? std::nullopt : std::optional(std::move(mapped));
  });
  changed = with(changed, faded(with(rooms, changed)));
  if (set.grass) {
    const std::regex cards(*set.grass);
    changed = with(changed, changedRooms(with(rooms, changed), [&](const Bytes &room) {
                     return std::optional(grass::clearedRoom(room, cards).first);
                   }));
  }
  if (vines && vines->moss) {
    changed = with(changed, changedRooms(with(rooms, changed), [&](const Bytes &room) {
                     return vegetation::cutMoss(room, *vines->moss);
                   }));
  }
  return changed;
}

} // namespace

SetRooms setRooms(const Kit &kit, const GameSet &set, const GameFiles &files,
                  const TexturePack *pack, const Bytes &code) {
  const auto [rooms, scenes] = files.scenes();
  const std::optional<VineNames> vines = vineNames(set);
  SetRooms made;
  made.files = grounds(set, vines, rooms);
  if (!set.grass && !vines) {
    return made;
  }
  const bgcheck::Rules rules(set.game->rules, kit.symbols(set.game->name), code);
  const std::map<std::string, int> ids = rules.sceneIds();
  lawn::Lawns lawns;
  if (set.grass) {
    lawns = lawn::lawns(rooms, ids);
    made.files.merge(lawns.files);
  }
  vegetation::IvyFiles ivy;
  if (vines) {
    // The vines grow over the climbable patches' triangles alone; the game draws its cards whole.
    const Files climbing = with(rooms, vegetation::patchRooms(rooms, scenes, *vines));
    ivy = vegetation::ivyFiles(climbing, *vines, ids);
    made.files.merge(ivy.files);
    if (pack != nullptr && !ivy.ivy.empty()) {
      made.hiddenVines = vegetation::hiddenCards(climbing, *vines, *pack);
    }
  }
  if (!lawns.scenes.empty() || !ivy.ivy.empty() || !ivy.hanging.empty()) {
    made.files.emplace(vegetation::kVineScenes,
                       vegetation::vineScenes(ivy.ivy, ivy.hanging, lawns.scenes));
  }
  return made;
}

} // namespace z3d::setup
