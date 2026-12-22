// A stair flight laid out as square steps.
//
// A flight is the ramp triangles of one shape that touch and lie in one plane. Seen along its
// uphill direction it is cut into equal steps; each tread sits a full step above the ramp at its
// front, so its back meets the ramp and the last tread is level with the landing. Risers stand at
// the back of each tread, the first step has a front, and open flight edges are closed by side caps
// down to the ramp. Across the flight, the columns the game's texture paints as curbs stay curbs:
// walls whose tops run on the step noses.
#pragma once

#include "models/stair_ramps.hpp"

#include <optional>
#include <vector>

namespace z3d::setup::stairs {

inline constexpr double kStoneEpsilon = 1e-6;

// One face of a flight.
struct StoneFace {
  Polygon corners;
  // Which way it faces.
  Vec3 facing{};
  // Its vertex colour's share of the ramp's.
  double shade = 1.0;
  // Each corner's place in the stone: across in tiles, and v in the step's tile; none for a curb,
  // which takes the ramp's paint.
  std::optional<std::vector<Vec2>> stone;
  // Whether Link meets it.
  bool solid = false;
};

class Flight {
public:
  // `members` are its ramps' places in the list it is made from. None when it is no bigger than a
  // unit some way.
  [[nodiscard]] static std::optional<Flight> laid(const std::vector<Ramp> &ramps,
                                                  std::vector<size_t> members, const Vec3 &normals,
                                                  double rise);

  [[nodiscard]] const std::vector<Ramp> &ramps() const {
    return ramps_;
  }
  [[nodiscard]] const std::vector<size_t> &members() const {
    return members_;
  }
  // The ramp triangle under (x, z), else the one whose centre is nearest.
  [[nodiscard]] const Ramp &nearest(double x, double z) const;
  // Every face, the stepped spans' in stone and the curbs' in the ramp's paint.
  [[nodiscard]] std::vector<StoneFace> faces() const;

private:
  // Part of the width, stepped or a curb.
  struct Span {
    double low;
    double high;
    bool curb;
  };
  // A place by its way up the flight, its height and its way across.
  struct Place {
    double a;
    double y;
    double c;
  };

  [[nodiscard]] Vec3 world(const Place &place) const;
  [[nodiscard]] double rampY(double a) const;
  [[nodiscard]] const Ramp *under(double x, double z) const;
  [[nodiscard]] std::vector<Span> spansRead() const;

  std::vector<Ramp> ramps_;
  std::vector<size_t> members_;
  // Seen from above.
  Vec2 uphill_{};
  double lowA_ = 0.0;
  double highA_ = 0.0;
  double lowC_ = 0.0;
  double highC_ = 0.0;
  double lowY_ = 0.0;
  double highY_ = 0.0;
  int steps_ = 1;
  std::vector<Span> spans_;
};

// The ramp triangles grouped into flights, each cut into steps `rise` high.
[[nodiscard]] std::vector<Flight> flightsOf(const std::vector<Ramp> &ramps, double rise);

} // namespace z3d::setup::stairs
