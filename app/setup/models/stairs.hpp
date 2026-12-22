// Stepped geometry for the games' stair ramps.
//
// The games draw stairs as smooth ramps with steps painted on. Each is drawn anew in a style: the
// painted steps folded below the ramp (Painted), or our own stone steps (stone_steps.hpp). The
// scene's collision is cut at each stepped ramp's outline and stepped the same way inside it, so
// Link walks the treads.
#pragma once

#include "imaging/image.hpp"
#include "models/cmb.hpp"
#include "models/stair_fold.hpp"
#include "models/stair_paint.hpp"
#include "models/stair_ramps.hpp"
#include "models/zsi.hpp"

#include <optional>
#include <regex>
#include <string>
#include <utility>
#include <vector>

namespace z3d::setup::stairs {

// One stair shape for a style to draw anew.
struct Shape {
  const cmb::Model &model;
  size_t index;
  std::vector<Vec3> positions;
  // Every attribute but position and normal, in `extras`' order.
  std::vector<Extra> packed;
  std::vector<cmb::Slice> extras;
  std::vector<cmb::Triangle> triangles;
  Profile steps;
  // The model before any shape or texture changed, and the shape's texture in it.
  const cmb::Model &source;
  size_t texture;

  // Where an attribute starts in a packed extra; none when the shape has none.
  [[nodiscard]] std::optional<size_t> slot(cmb::Slice slice) const;
  // The texture coordinates' start, which every stair shape has.
  [[nodiscard]] size_t uvSlot() const;
};

// A collision triangle's part over a ramp.
struct Footing {
  // The triangle, by its place in the scene.
  size_t source;
  Polygon over;
  const Ramp *ramp;
};
struct Tread {
  size_t source;
  Corners corners;
};

// How steps are made. Any thread may use one.
class Style {
public:
  explicit Style(double rise) : rise_(rise) {
  }
  virtual ~Style() = default;
  Style(const Style &) = delete;
  Style &operator=(const Style &) = delete;

  // The height of a step, in world units.
  [[nodiscard]] double rise() const {
    return rise_;
  }
  // Whether the steps over `ramp` open space below it, where walls and ceilings are cut.
  [[nodiscard]] virtual bool clearsUnder(const Ramp &ramp) const = 0;
  // The shape's faces; none for one the style leaves as it is.
  [[nodiscard]] virtual std::optional<std::vector<Face>> faces(const Shape &shape) const = 0;
  // `data`, a model of `source`'s textures, with a stair texture drawn anew.
  [[nodiscard]] virtual Bytes retextured(Bytes data, const cmb::Model &source, size_t texture,
                                         const Paint &paint) const = 0;
  // The step faces over the collision's footings. `drawn` are the scene's ramps.
  [[nodiscard]] virtual std::vector<Tread> floor(const std::vector<Footing> &footings,
                                                 const std::vector<Ramp> &drawn) const = 0;

private:
  double rise_;
};

// The game's painted steps folded below the ramp.
class Painted final : public Style {
public:
  using Style::Style;
  [[nodiscard]] bool clearsUnder(const Ramp &ramp) const override;
  [[nodiscard]] std::optional<std::vector<Face>> faces(const Shape &shape) const override;
  [[nodiscard]] Bytes retextured(Bytes data, const cmb::Model &source, size_t texture,
                                 const Paint &paint) const override;
  [[nodiscard]] std::vector<Tread> floor(const std::vector<Footing> &footings,
                                         const std::vector<Ramp> &drawn) const override;
};

struct Stepped {
  Bytes room;
  // The textures stepped; none when the room has no stairs and is unchanged.
  std::vector<std::string> textures;
};
// A room file with its stair ramps drawn in `style`. `named` finds a stair texture's name (a set's
// "stairs").
[[nodiscard]] Stepped steppedRoom(const Bytes &room, const std::regex &named, Paints &paints,
                                  const Style &style);
// The ramp triangles steppedRoom steps, `rise` high, as the room file has them.
[[nodiscard]] std::vector<Ramp> roomRamps(const Bytes &room, const std::regex &named,
                                          Paints &paints, double rise);

// The scene with the collision over the stepped ramps `drawn` made the steps `style` draws: each
// sloped floor triangle is cut at the ramps' outlines, the parts over a ramp become its treads and
// risers, and the parts beside it stay; for a style whose steps fold below the ramp, walls and
// ceilings lose their parts just under it. None when no triangle lies on a ramp.
[[nodiscard]] std::optional<Bytes>
steppedCollision(const zsi::Scene &scene, const std::vector<Ramp> &drawn, const Style &style);

} // namespace z3d::setup::stairs
