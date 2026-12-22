#include "models/polygons.hpp"

#include <algorithm>
#include <map>
#include <numeric>
#include <set>

namespace z3d::setup::stairs {
namespace {

struct Corner {
  Vec3 position{};
  Key key{};
};
using Corners = std::vector<Corner>;
using Side = std::pair<Key, Key>;

// Whether a polygon turns one way all round, seen from above; corners on a straight edge pass.
bool convex(const Polygon &polygon) {
  const double whole = turn(polygon);
  for (size_t n = 0; n < polygon.size(); ++n) {
    const Vec3 &a = polygon[(n + polygon.size() - 1) % polygon.size()];
    const Vec3 &b = polygon[n];
    const Vec3 &c = polygon[(n + 1) % polygon.size()];
    const double corner = turn({a, b, c}) * whole;
    const double ahead = (b[0] - a[0]) * (c[0] - b[0]) + (b[2] - a[2]) * (c[2] - b[2]);
    if (corner < -kEpsilon || (corner <= kEpsilon && ahead < 0)) {
      return false;
    }
  }
  return true;
}

Polygon positionsOf(const Corners &corners) {
  Polygon out;
  for (const Corner &corner : corners) {
    out.push_back(corner.position);
  }
  return out;
}

// Two polygons as one along the edge that starts at `k` in the first and at `m` in the second;
// empty when they do not make a convex one.
Corners together(const Corners &first, size_t k, const Corners &second, size_t m) {
  Corners both;
  for (size_t n = 0; n < first.size(); ++n) {
    both.push_back(first[(k + 1 + n) % first.size()]);
  }
  for (size_t n = 0; n + 2 < second.size(); ++n) {
    both.push_back(second[(m + 2 + n) % second.size()]);
  }
  // Two that share more than one edge leave the others as spikes: out and straight back.
  bool spike = true;
  while (spike && both.size() > 3) {
    spike = false;
    for (size_t n = 0; n < both.size(); ++n) {
      const size_t next = (n + 1) % both.size();
      if (both[(n + both.size() - 1) % both.size()].key == both[next].key) {
        both.erase(both.begin() + static_cast<std::ptrdiff_t>(std::max(n, next)));
        both.erase(both.begin() + static_cast<std::ptrdiff_t>(std::min(n, next)));
        spike = true;
        break;
      }
    }
  }
  std::set<Key> keys;
  for (const Corner &corner : both) {
    keys.insert(corner.key);
  }
  return keys.size() == both.size() && convex(positionsOf(both)) ? both : Corners{};
}

} // namespace

Groups::Groups(size_t count) : parents_(count) {
  std::iota(parents_.begin(), parents_.end(), size_t{0});
}

size_t Groups::add() {
  parents_.push_back(parents_.size());
  return parents_.size() - 1;
}

size_t Groups::of(size_t item) {
  while (parents_.at(item) != item) {
    parents_[item] = parents_[parents_[item]];
    item = parents_[item];
  }
  return item;
}

void Groups::join(size_t item, size_t with) {
  parents_[of(item)] = of(with);
}

double turn(const Polygon &polygon) {
  Sum total;
  for (size_t n = 0; n < polygon.size(); ++n) {
    const Vec3 &a = polygon[n];
    const Vec3 &b = polygon[(n + 1) % polygon.size()];
    total.add(a[0] * b[2] - b[0] * a[2]);
  }
  return total.value();
}

std::pair<Polygon, Polygon> halves(const Polygon &polygon, const std::vector<double> &values) {
  Polygon low;
  Polygon high;
  for (size_t j = 0; j < polygon.size(); ++j) {
    const size_t k = (j + 1) % polygon.size();
    if (values[j] <= 0) {
      low.push_back(polygon[j]);
    }
    if (values[j] >= 0) {
      high.push_back(polygon[j]);
    }
    if (values[j] * values[k] < 0) {
      const Vec3 crossing = lerp(polygon[j], polygon[k], values[j] / (values[j] - values[k]));
      low.push_back(crossing);
      high.push_back(crossing);
    }
  }
  return {std::move(low), std::move(high)};
}

std::vector<Joined> joined(const std::vector<Polygon> &polygons,
                           const std::function<bool(size_t, size_t)> &same) {
  struct Live {
    Corners corners;
    std::vector<size_t> members;
  };
  std::vector<Live> live(polygons.size());
  for (size_t i = 0; i < polygons.size(); ++i) {
    live[i].members = {i};
    for (const Vec3 &position : polygons[i]) {
      live[i].corners.push_back({position, keyOf(position)});
    }
  }
  bool changed = true;
  while (changed) {
    changed = false;
    // Each edge, in the order met, with the polygons that have it and where it starts in them.
    std::map<Side, size_t> known;
    std::vector<std::vector<std::pair<size_t, size_t>>> edges;
    for (size_t i = 0; i < live.size(); ++i) {
      const Corners &corners = live[i].corners;
      for (size_t k = 0; k < corners.size(); ++k) {
        const Side side = std::minmax(corners[k].key, corners[(k + 1) % corners.size()].key);
        const auto [place, first] = known.try_emplace(side, edges.size());
        if (first) {
          edges.emplace_back();
        }
        edges[place->second].emplace_back(i, k);
      }
    }
    std::vector<bool> touched(live.size());
    for (const auto &found : edges) {
      if (found.size() != 2) {
        continue;
      }
      const auto [i, k] = found[0];
      const auto [j, m] = found[1];
      if (i == j || touched[i] || touched[j] || !same(i, j)) {
        continue;
      }
      const Corners &second = live[j].corners;
      // The shared edge runs a to b in the first and b to a in the second.
      if (live[i].corners[k].key != second[(m + 1) % second.size()].key) {
        continue;
      }
      Corners both = together(live[i].corners, k, second, m);
      if (both.empty()) {
        continue;
      }
      live[i].corners = std::move(both);
      live[i].members.insert(live[i].members.end(), live[j].members.begin(), live[j].members.end());
      live[j] = {};
      touched[i] = true;
      touched[j] = true;
      changed = true;
    }
  }
  std::vector<Joined> out;
  for (Live &each : live) {
    if (!each.members.empty()) {
      out.push_back({positionsOf(each.corners), std::move(each.members)});
    }
  }
  return out;
}

} // namespace z3d::setup::stairs
