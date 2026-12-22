#include "vegetation/ivy.hpp"

#include "base/work.hpp"
#include "formats/pica_texture.hpp"
#include "models/zsi.hpp"
#include "vegetation/ivy_art.hpp"
#include "vegetation/moss.hpp"

#include <algorithm>
#include <numeric>
#include <stdexcept>
#include <vector>
#include <optional>

namespace z3d::setup::vegetation {
namespace {

// What grows in a room.
struct Growing {
  std::string path;
  std::vector<std::vector<Face>> cards;
  std::vector<Instance> hangingIvy;
  std::vector<Instance> hanging;
};

Growing growingIn(const Files::value_type &room, const VineNames &names) {
  const auto &[path, data] = room;
  Growing out;
  out.path = path;
  out.cards = climbableCards(data, names);
  if (names.moss) {
    const auto stems = hangingStems(data, *names.moss);
    out.hangingIvy = hungStems(stems, path + ":ivy", HangingStyle::Ivy);
    out.hanging = hungStems(stems, path + ":stems", HangingStyle::Stems);
  }
  return out;
}

// The marker in the material of the first card cut out by its alpha.
std::optional<Bytes> markerOf(const Files &rooms, const VineNames &names) {
  for (const auto &[path, room] : rooms) {
    const auto found = roomModel(room);
    if (!found) {
      continue;
    }
    for (const size_t mesh : cardsOf(found->model, [&](const std::string &name) {
           return names.grown(name);
         })) {
      if (textureOf(found->model, mesh).format == pica::kEtc1A4) {
        return ivyMarker(found->model, mesh);
      }
    }
  }
  return std::nullopt;
}

using Scenes = std::map<std::string, std::vector<Instance>>;

void appendTables(Files &files, std::set<int> &ids, const Scenes &scenes, const std::string &folder,
                  const std::map<std::string, int> &sceneIds) {
  const std::vector<Bytes> tables = each(scenes, [](const auto &scene) {
    return instanceTable(scene.second);
  });
  size_t at = 0;
  for (const auto &[scene, instances] : scenes) {
    const auto id = sceneIds.find(scene);
    if (id == sceneIds.end()) {
      throw std::runtime_error(scene + ": not in the game's scene table");
    }
    files[folder + std::to_string(id->second) + ".bin"] = tables[at++];
    ids.insert(id->second);
  }
}

void extend(std::vector<Instance> &out, const std::vector<Instance> &more) {
  out.insert(out.end(), more.begin(), more.end());
}

} // namespace

IvyFiles ivyFiles(const Files &rooms, const VineNames &names,
                  const std::map<std::string, int> &sceneIds) {
  const std::vector<Growing> growing = each(rooms, [&](const auto &room) {
    return growingIn(room, names);
  });

  struct Job {
    const std::vector<Face> *faces;
    std::string seed;
    double area;
  };
  std::vector<Job> jobs;
  for (const Growing &room : growing) {
    for (size_t card = 0; card < room.cards.size(); ++card) {
      const std::vector<Face> &faces = room.cards[card];
      const double size =
          std::accumulate(faces.begin(), faces.end(), 0.0, [](double total, const Face &face) {
            return total + area(face);
          });
      jobs.push_back({&faces, room.path + ":" + std::to_string(card), size});
    }
  }
  // The largest first, so none is left growing alone at the end.
  std::vector<size_t> order(jobs.size());
  std::iota(order.begin(), order.end(), size_t{0});
  std::ranges::stable_sort(order, std::greater{}, [&](size_t job) {
    return jobs[job].area;
  });
  std::vector<std::vector<Instance>> grown(jobs.size());
  forEach(order.size(), [&](size_t at) {
    const Job &job = jobs[order[at]];
    grown[order[at]] = grownIvy(*job.faces, job.seed);
  });

  Scenes ivy;
  Scenes hanging;
  size_t next = 0;
  for (const Growing &room : growing) {
    if (room.cards.empty() && room.hangingIvy.empty()) {
      continue;
    }
    const std::string scene = zsi::sceneOf(room.path).value();
    for (size_t card = 0; card < room.cards.size(); ++card) {
      extend(ivy[scene], grown[next++]);
    }
    extend(ivy[scene], room.hangingIvy);
    if (!room.hanging.empty()) {
      extend(hanging[scene], room.hanging);
    }
  }
  IvyFiles out;
  const auto marker = markerOf(rooms, names);
  if (ivy.empty() || !marker) {
    return out;
  }
  out.files["ivy/marker.cmb"] = *marker;
  appendTables(out.files, out.ivy, ivy, "ivy/", sceneIds);
  appendTables(out.files, out.hanging, hanging, "ivy/hang/", sceneIds);
  return out;
}

Bytes vineScenes(const std::set<int> &ivy, const std::set<int> &hanging,
                 const std::set<int> &lawn) {
  // As the patch's vine_walls.cpp reads them.
  constexpr size_t kScenes = 256;
  constexpr uint8_t kHasIvy = 0x10;
  constexpr uint8_t kHasHanging = 0x20;
  constexpr uint8_t kHasLawn = 0x40;
  Bytes out(kScenes);
  const auto mark = [&](const std::set<int> &scenes, uint8_t flag) {
    for (const int scene : scenes) {
      out.at(static_cast<size_t>(scene)) |= flag;
    }
  };
  mark(ivy, kHasIvy);
  mark(hanging, kHasHanging);
  mark(lawn, kHasLawn);
  return out;
}

} // namespace z3d::setup::vegetation
