#include "models/bgcheck.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace z3d::setup::bgcheck {
namespace {

using Whole = std::array<int64_t, 3>;

int64_t floorDiv(int64_t a, int64_t b) {
  return a / b - (a % b < 0 ? 1 : 0);
}

int64_t floorMod(int64_t a, int64_t b) {
  return a - floorDiv(a, b) * b;
}

Whole between(const Whole &a, const Whole &b) {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

// Whether a triangle touches a box around 0 (separating axes, Akenine-Moller); every length is
// doubled by the caller, so all are whole and the test exact.
bool touches(const std::array<Whole, 3> &v, const Whole &half) {
  for (size_t axis = 0; axis < 3; ++axis) {
    if (std::min({v[0][axis], v[1][axis], v[2][axis]}) > half[axis] ||
        std::max({v[0][axis], v[1][axis], v[2][axis]}) < -half[axis]) {
      return false;
    }
  }
  const std::array<Whole, 3> edges{between(v[1], v[0]), between(v[2], v[1]), between(v[0], v[2])};
  const Whole &e0 = edges[0];
  const Whole &e1 = edges[1];
  const Whole normal{e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2],
                     e0[0] * e1[1] - e0[1] * e1[0]};
  int64_t away = 0;
  int64_t reach = 0;
  for (size_t axis = 0; axis < 3; ++axis) {
    away += normal[axis] * v[0][axis];
    reach += std::abs(normal[axis]) * half[axis];
  }
  if (std::abs(away) > reach) {
    return false;
  }
  for (const Whole &edge : edges) {
    for (size_t axis = 0; axis < 3; ++axis) {
      const size_t a = (axis + 1) % 3;
      const size_t b = (axis + 2) % 3;
      // The box axis crossed with the edge.
      Whole along{};
      for (size_t corner = 0; corner < 3; ++corner) {
        along[corner] = edge[a] * v[corner][b] - edge[b] * v[corner][a];
      }
      const int64_t most = std::abs(edge[b]) * half[a] + std::abs(edge[a]) * half[b];
      if (std::ranges::min(along) > most || std::ranges::max(along) < -most) {
        return false;
      }
    }
  }
  return true;
}

} // namespace

std::optional<std::string> Use::over() const {
  if (polygons > polygonLimit) {
    return std::to_string(polygons) + " collision triangles; the game's lists name " +
           std::to_string(polygonLimit);
  }
  if (nodesAtMost > nodeLimit) {
    return "about " + std::to_string(nodes) + " and at most " + std::to_string(nodesAtMost) +
           " collision list nodes; the game has room for " + std::to_string(nodeLimit);
  }
  return std::nullopt;
}

std::string Use::words() const {
  return std::to_string(nodes) + " of " + std::to_string(nodeLimit) + " list nodes (" +
         std::to_string(100 * nodes / nodeLimit) + "%, at most " + std::to_string(nodesAtMost) +
         "), " + std::to_string(polygons) + " of " + std::to_string(polygonLimit) + " triangles";
}

Rules::Rules(Game game, Symbols symbols, Bytes code)
    : game_(game), symbols_(std::move(symbols)), code_(std::move(code)) {
}

std::array<int64_t, 3> Rules::three(const std::string &prefix,
                                    const std::array<const char *, 3> &ends) const {
  return {symbols_.define(prefix + ends[0]), symbols_.define(prefix + ends[1]),
          symbols_.define(prefix + ends[2])};
}

template <typename Entry>
std::vector<Entry> Rules::entries(std::string_view table, std::string_view count,
                                  size_t size) const {
  const size_t start = symbols_.global(table) - kCodeBase;
  std::vector<Entry> out(static_cast<size_t>(symbols_.define(count)));
  for (size_t i = 0; i < out.size(); ++i) {
    out[i] = read<Entry>(code_, start + i * size);
  }
  return out;
}

std::map<std::string, int> Rules::sceneIds() const {
  constexpr std::string_view kPrefix = "rom:/";
  const size_t size = symbols_.size("SceneTableEntry");
  const size_t pathAt = symbols_.offset("SceneTableEntry.infoPath");
  std::map<std::string, int> ids;
  const auto take = [&](std::string_view table, std::string_view count) {
    const size_t start = symbols_.global(table) - kCodeBase;
    for (int scene = 0; scene < symbols_.define(count); ++scene) {
      const View from = View(code_).subspan(start + static_cast<size_t>(scene) * size + pathAt);
      const std::string path(from.begin(), std::ranges::find(from, uint8_t{0}));
      if (path.starts_with(kPrefix)) {
        ids.try_emplace(path.substr(kPrefix.size()), scene);
      }
    }
  };
  take("gSceneTable", "SCENE_TABLE_COUNT");
  if (game_ == Game::Ocarina) {
    take("gDungeonSceneTable", "SCENE_TABLE_DUNGEON_COUNT");
  }
  return ids;
}

Budget Rules::budget(int sceneId, int cameraType) const {
  constexpr std::array kSides{"XZ", "Y", "XZ"};
  constexpr std::array kDyna{"NODES", "POLYS", "VTX"};
  const auto spots = entries<int16_t>("sBgCheckSpotScenes", "BGCHECK_SPOT_SCENE_COUNT");
  const bool spot = std::ranges::find(spots, sceneId) != spots.end();
  const auto fixedCamera = [&] {
    return std::ranges::any_of(
        std::array{"FIXED_SHOP_VIEWPOINT", "FIXED_TOGGLE_VIEWPOINT", "FIXED", "FIXED_MARKET"},
        [&](const char *name) {
          return symbols_.define(std::string("SCENE_CAM_TYPE_") + name) == cameraType;
        });
  };
  if (game_ == Game::Ocarina && fixedCamera()) {
    const int64_t side = symbols_.define("BGCHECK_FIXED_CAM_SUBDIV");
    return {{side, side, side},
            symbols_.define(sceneId == symbols_.define("SCENE_STABLE")
                                ? "BGCHECK_FIXED_CAM_STABLE_MEMSIZE"
                                : "BGCHECK_FIXED_CAM_MEMSIZE"),
            three("BGCHECK_FIXED_CAM_DYNA_", kDyna)};
  }
  if (spot) {
    return {three("BGCHECK_SPOT_SUBDIV_", kSides),
            symbols_.define(game_ == Game::Ocarina ? "BGCHECK_SPOT_MEMSIZE" : "BGCHECK_MEMSIZE"),
            three("BGCHECK_SPOT_DYNA_", kDyna)};
  }
  Budget out{three("BGCHECK_SUBDIV_", kSides), symbols_.define("BGCHECK_MEMSIZE"),
             three("BGCHECK_DYNA_", kDyna)};
  // In each table a scene's last entry counts.
  struct Subdivision {
    std::array<int16_t, 4> sceneAndCells;
    int32_t nodes;
  };
  for (const auto &[words, nodes] :
       entries<Subdivision>("sBgCheckSceneSubdiv", "BGCHECK_SCENE_SUBDIV_COUNT",
                            symbols_.size("BgCheckSceneSubdiv"))) {
    if (words[0] == sceneId) {
      out.amounts = {words[1], words[2], words[3]};
      out.fixedNodes = std::max(nodes, 0);
    }
  }
  if (game_ == Game::Majora) {
    for (const auto &words : entries<std::array<int16_t, 4>>(
             "sBgCheckSceneDyna", "BGCHECK_SCENE_DYNA_COUNT", symbols_.size("BgCheckSceneDyna"))) {
      if (words[0] == sceneId) {
        out.dyna = {words[1], words[2], words[3]};
      }
    }
    return out;
  }
  struct Memory {
    int16_t scene;
    std::array<uint8_t, 2> unread;
    uint32_t size;
  };
  for (const Memory &memory : entries<Memory>("sBgCheckSceneMem", "BGCHECK_SCENE_MEM_COUNT",
                                              symbols_.size("BgCheckSceneMem"))) {
    if (memory.scene == sceneId) {
      out.memory = memory.size;
    }
  }
  return out;
}

int64_t Rules::nodeLimit(const Budget &budget, int64_t polygons) const {
  const int64_t node = symbols_.define("BGCHECK_SSNODE_SIZE");
  const int64_t cells = budget.amounts[0] * budget.amounts[1] * budget.amounts[2];
  const int64_t taken = cells * symbols_.define("BGCHECK_LOOKUP_SIZE") + polygons +
                        budget.dyna[0] * node +
                        budget.dyna[1] * symbols_.define("BGCHECK_DYNA_POLY_SIZE") +
                        budget.dyna[2] * symbols_.define("BGCHECK_DYNA_VTX_SIZE") +
                        symbols_.define("BGCHECK_CONTEXT_SIZE");
  // What is left of the memory, and no more than a 16 bit node index can name.
  const int64_t room = budget.fixedNodes != 0 ? budget.fixedNodes
                                              : std::max<int64_t>(budget.memory - taken, 0) / node;
  return std::min(room, symbols_.define("BGCHECK_SSNODE_NULL"));
}

std::pair<int64_t, int64_t> Rules::nodes(const zsi::Scene &scene,
                                         const std::array<int64_t, 3> &amounts) const {
  // A cell is widened by the overlap on every side.
  const int64_t overlap = symbols_.define("BGCHECK_SUBDIV_OVERLAP");
  const int64_t least = symbols_.define("BGCHECK_SUBDIV_MIN");
  const auto [low, high] = scene.bounds();
  Whole side{};
  Whole half{};
  for (size_t axis = 0; axis < 3; ++axis) {
    side[axis] = std::max((high[axis] - low[axis]) / amounts[axis] + 1, least);
    half[axis] = side[axis] + 2 * overlap;
  }
  int64_t touching = 0;
  int64_t tested = 0;
  for (const zsi::Polygon &polygon : scene.polygons) {
    std::array<Whole, 3> corners{};
    for (size_t corner = 0; corner < 3; ++corner) {
      const zsi::Corner &vertex = scene.vertices.at(polygon.vertices()[corner]);
      corners[corner] = {vertex[0], vertex[1], vertex[2]};
    }
    Whole first{};
    Whole end{};
    for (size_t axis = 0; axis < 3; ++axis) {
      const auto [least1, most1] =
          std::minmax({corners[0][axis], corners[1][axis], corners[2][axis]});
      const int64_t near = least1 - low[axis];
      const int64_t far = most1 - low[axis];
      const int64_t start = floorDiv(near, side[axis]);
      const int64_t stop = floorDiv(far, side[axis]);
      first[axis] =
          std::max<int64_t>(start - (floorMod(near, side[axis]) < overlap && start > 0 ? 1 : 0), 0);
      end[axis] = std::min(
          stop + (side[axis] - overlap < floorMod(far, side[axis]) && stop < amounts[axis] - 1 ? 1
                                                                                               : 0),
          amounts[axis] - 1);
    }
    for (int64_t x = first[0]; x <= end[0]; ++x) {
      for (int64_t y = first[1]; y <= end[1]; ++y) {
        for (int64_t z = first[2]; z <= end[2]; ++z) {
          // The corners from the cell's centre, every length doubled.
          const Whole cell{x, y, z};
          std::array<Whole, 3> from = corners;
          for (Whole &corner : from) {
            for (size_t axis = 0; axis < 3; ++axis) {
              corner[axis] = 2 * corner[axis] - (2 * low[axis] + side[axis] * (2 * cell[axis] + 1));
            }
          }
          ++tested;
          touching += touches(from, half) ? 1 : 0;
        }
      }
    }
  }
  return {touching, tested};
}

Use Rules::use(const zsi::Scene &scene, int sceneId) const {
  const Budget given = budget(sceneId, scene.cameraTypeAtCollision);
  const auto [touching, tested] = nodes(scene, given.amounts);
  const auto polygons = static_cast<int64_t>(scene.polygons.size());
  return {touching, tested, nodeLimit(given, polygons), polygons,
          symbols_.define("BGCHECK_POLY_ID_MAX") + 1};
}

} // namespace z3d::setup::bgcheck
