#include "install/stepped_rooms.hpp"

#include "base/json.hpp"
#include "base/work.hpp"
#include "models/stone_steps.hpp"
#include "models/zsi.hpp"

#include <optional>
#include <stdexcept>
#include <utility>

namespace z3d::setup {
namespace {

constexpr std::string_view kStairsOption = "stair_steps";
constexpr std::string_view kStone = "stone";

struct RoomJob {
  size_t layer;
  const std::string *path;
  const Bytes *room;
};
struct SteppedOne {
  std::optional<Bytes> room;
  std::vector<stairs::Ramp> ramps;
};
struct SceneJob {
  size_t layer;
  std::string path;
  std::vector<stairs::Ramp> ramps;
};

} // namespace

std::vector<StairsLayer> stairsLayers(const Kit &kit, std::string_view game,
                                      stairs::StoneTextures &stone) {
  const json::Value table = kit.table("patch/" + std::string(game) + "/options.json");
  std::vector<StairsLayer> layers;
  for (const json::Value &option : json::array(json::at(table, "option"))) {
    if (json::string(json::at(option, "id")) != kStairsOption) {
      continue;
    }
    for (const json::Value &layer : json::array(json::at(option, "layers"))) {
      const double rise = json::real(json::at(layer, "rise"));
      StairsLayer &made = layers.emplace_back();
      made.folder = json::string(json::at(layer, "folder"));
      if (json::string(layer, "style", {}) == kStone) {
        made.style = std::make_unique<stairs::Stone>(rise, stone);
      } else {
        made.style = std::make_unique<stairs::Painted>(rise);
      }
    }
  }
  if (layers.empty()) {
    throw std::runtime_error(std::string(game) + ": its patch has no choice of stairs");
  }
  return layers;
}

std::vector<Files> steppedRooms(const Files &rooms, const std::regex &named, const Files &scenes,
                                stairs::Paints &paints, const std::vector<StairsLayer> &layers,
                                const bgcheck::Rules &rules,
                                const std::map<std::string, int> &sceneIds) {
  std::vector<RoomJob> jobs;
  for (const auto &[path, room] : rooms) {
    for (size_t layer = 0; layer < layers.size(); ++layer) {
      jobs.push_back({layer, &path, &room});
    }
  }
  std::vector<SteppedOne> stepped = each(jobs, [&](const RoomJob &job) {
    const stairs::Style &style = *layers[job.layer].style;
    stairs::Stepped made = stairs::steppedRoom(*job.room, named, paints, style);
    if (made.textures.empty()) {
      return SteppedOne{};
    }
    return SteppedOne{std::move(made.room),
                      stairs::roomRamps(*job.room, named, paints, style.rise())};
  });
  std::vector<Files> out(layers.size());
  std::vector<std::map<std::string, std::vector<stairs::Ramp>>> drawn(layers.size());
  for (size_t number = 0; number < jobs.size(); ++number) {
    if (SteppedOne &made = stepped[number]; made.room) {
      const RoomJob &job = jobs[number];
      out[job.layer].emplace(*job.path, *std::move(made.room));
      std::vector<stairs::Ramp> &ramps = drawn[job.layer][zsi::sceneOfRoom(*job.path)];
      ramps.insert(ramps.end(), made.ramps.begin(), made.ramps.end());
    }
  }

  std::vector<SceneJob> collisions;
  for (size_t layer = 0; layer < layers.size(); ++layer) {
    for (auto &[path, ramps] : drawn[layer]) {
      collisions.push_back({layer, path, std::move(ramps)});
    }
  }
  std::vector<std::optional<Bytes>> cut = each(collisions, [&](const SceneJob &job) {
    std::optional<Bytes> scene = stairs::steppedCollision(zsi::Scene::parse(scenes.at(job.path)),
                                                          job.ramps, *layers[job.layer].style);
    if (scene) {
      const auto id = sceneIds.find(job.path);
      if (id == sceneIds.end()) {
        throw std::runtime_error(job.path + ": not in the game's scene table");
      }
      if (const auto over = rules.use(zsi::Scene::parse(*scene), id->second).over()) {
        throw std::runtime_error(job.path + ": stepped, it has " + *over);
      }
    }
    return scene;
  });
  for (size_t number = 0; number < collisions.size(); ++number) {
    if (std::optional<Bytes> &scene = cut[number]) {
      out[collisions[number].layer].emplace(collisions[number].path, *std::move(scene));
    }
  }
  return out;
}

} // namespace z3d::setup
