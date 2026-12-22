// A ramp's triangles folded into the steps painted on them.
//
// The ramp is the stairs' pitch line, the line through the step noses, as on real stairs: it is cut
// where its texture paints a step edge and folded into vertical risers and flat treads below it,
// with each nose on the ramp where the paint has it. The curbs the texture paints along its sides
// stay flat on the ramp, and the steps sit between them; side faces close every step edge up to the
// ramp. Nothing rises above the ramp, so the steps stay inside the walls that meet it.
#pragma once

#include "models/cmb.hpp"
#include "models/stair_paint.hpp"

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

namespace z3d::setup::stairs {

// A corner's values beside its position, one attribute after the other; interpolated along cuts.
struct Extra {
  std::array<double, 13> values{};
  size_t size = 0;

  void push(double value) {
    values.at(size++) = value;
  }
};

struct Corner {
  Vec3 position{};
  Extra extra;
};
using Face = std::array<Corner, 3>;

class Fold {
public:
  // The triangles of a shape or of a collision floor. `uvSlot` is where an extra holds the stair
  // texture's (u, v); none when it holds none, as a floor's.
  Fold(const std::vector<Vec3> &positions, const std::vector<Extra> &extras,
       const std::vector<Vec2> &uvs, const std::vector<cmb::Triangle> &triangles,
       const Profile &steps, std::optional<size_t> uvSlot);

  // The drawn faces, flat shaded by the caller; the closing faces are seen from either side.
  [[nodiscard]] std::vector<Face> drawn() const;
  // The faces to stand on and walk into.
  [[nodiscard]] std::vector<Face> floor() const;

private:
  struct Vertex {
    Vec3 position{};
    Extra extra;
    Vec2 uv{};
    // Change of position per unit of v along the ramp's steepest v ascent; zero on landings.
    Vec3 along{};
    // The height of its flight's foot: no step folds below the floor the flight starts from.
    double foot = 0.0;
  };
  using Piece = std::vector<Vertex>;
  struct Folded {
    std::vector<Face> faces;
    // What closes the steps wherever no other step continues them: up to the ramp along the curbs
    // and the ramp's open edges, and between two ramps' steps where they meet out of phase.
    std::vector<Face> closing;
    // The closing faces past the ramp's edge: a step's plan moves uphill as it folds, so at the top
    // it ends under whatever the ramp leads to. Those are its last riser, cut short.
    std::vector<Face> beyond;
  };
  // A stepped piece's edge, along the line it lies on.
  struct Edge {
    double start;
    double end;
    Vertex a;
    Vertex b;
    // The piece's middle.
    Vec3 inside;
  };

  [[nodiscard]] Folded folded(bool wholeCurbs) const;
  void close(const std::vector<Edge> &line, Folded &out) const;
  static Vertex mix(const Vertex &a, const Vertex &b, double f);
  // A convex polygon cut into slabs where a coordinate linear across it passes each of `phases`
  // and a whole number.
  static std::vector<Piece> split(const Piece &polygon,
                                  const std::function<double(const Vertex &)> &coordinate,
                                  const std::vector<double> &phases);
  // In steps.
  [[nodiscard]] double height(const Vertex &vertex) const {
    return vertex.uv[1] * profile_.stepsPerTile;
  }
  [[nodiscard]] bool stepped(const Piece &piece) const;
  // Where the ramp point at step coordinate `t` folds to: the coordinate it stands over and the one
  // whose ramp height it takes.
  [[nodiscard]] Vec2 foldedAt(double t) const;
  [[nodiscard]] Vec3 place(const Vertex &vertex) const;
  // A ramp point's values for the face that rises from its folded place back up to it, bottom then
  // top: the rows a riser paints over that height.
  [[nodiscard]] std::array<Extra, 2> riserRows(const Vertex &vertex) const;

  Profile profile_;
  std::optional<size_t> uvSlot_;
  std::vector<Piece> triangles_;
};

} // namespace z3d::setup::stairs
