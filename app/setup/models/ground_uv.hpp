// Floors whose texture the remake's models lay as a patchwork, mapped again by position.
//
// The remakes' floors give each triangle its own piece of a repeating texture: turned, mirrored or
// scaled against the triangle beside it (in Kokiri Forest's grass, `s04_yuka_01r`, a third of the
// shared edges). The game's own art is blurred toward its edges and hides the breaks; a texture
// pack's sharper redraw shows every one as a line. Such a floor's texture coordinates are replaced
// by its vertices' world x and z at the mesh's own texels per unit, so every shared edge reads the
// same texels on both sides, and the texture repeats across the floor as the hardware wraps it.
#pragma once

#include "models/cmb.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace z3d::setup::ground {

// Whether most of the mesh's area faces up.
[[nodiscard]] bool floor(const cmb::Column &positions, const std::vector<cmb::Triangle> &triangles);

// The mesh's median world units per texel along its triangles' edges; none when no edge spans a
// texel.
[[nodiscard]] std::optional<double> unitsPerTexel(const cmb::Column &positions,
                                                  const cmb::Column &coordinates,
                                                  const std::vector<cmb::Triangle> &triangles,
                                                  const Texture &texture);

// Whether the game's image of the texture is ground that may be laid anywhere: opaque, alike across
// both axes, and repeating without a seam across its wrap.
[[nodiscard]] bool repeats(const cmb::Model &model, const Texture &texture);

// The mean colour of the game's image of the texture, each channel 0 to 1; none for one that is not
// read here.
[[nodiscard]] std::optional<Vec3> meanColour(const cmb::Model &model, const Texture &texture);

// The room file with every model's patchwork floors mapped by position, and their textures.
[[nodiscard]] std::pair<Bytes, std::vector<std::string>> mappedRoom(Bytes data);

} // namespace z3d::setup::ground
