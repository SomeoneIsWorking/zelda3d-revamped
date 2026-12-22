// The game's code with our patch over the base mod's, as the core applies them: the base mod's code
// whole, our patch as records on it, and an exheader whose .bss reaches past our payload.
#pragma once

#include "base/bytes.hpp"
#include "base/kit.hpp"
#include "install/game_set.hpp"

namespace z3d::setup {

struct CodeLayer {
  Bytes code;
  Bytes patch;
  Bytes exheader;
};

// The dump's code with the base mod's patch on it: `file` names the patch, whose kind its name
// says.
[[nodiscard]] Bytes baseCode(const std::string &file, View patch, View vanilla);

// `code` is baseCode's, `exheader` the base mod's. Throws when the kit's patch was built for
// another base: a hook where the code differs, or another place for the payload.
[[nodiscard]] CodeLayer codeLayer(const Kit &kit, const GameSet &set, Bytes code, Bytes exheader);

} // namespace z3d::setup
