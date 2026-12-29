// The game's code with our patch, as the core applies them: the code whole, the dump's own or with
// a base mod's patch on it, ours as records on that, and an exheader whose .bss reaches past our
// payload.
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

// `code` and `exheader` are the dump's own, or baseCode's and the base mod's. Throws when the kit's
// patch was built for other code: a hook where the code differs, or another place for the payload.
[[nodiscard]] CodeLayer codeLayer(const Kit &kit, const GameSet &set, Bytes code, Bytes exheader);

} // namespace z3d::setup
