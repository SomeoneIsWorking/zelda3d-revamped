// The game's code with our patch, as the core applies them: the dump's code whole,
// the patch as records on it, and an exheader whose .bss reaches past our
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

// `code` and `exheader` are the dump's own. Throws when the kit's
// patch was built for other code: a hook where the code differs, or another place for the payload.
[[nodiscard]] CodeLayer codeLayer(const Kit &kit, const GameSet &set, Bytes code, Bytes exheader);

} // namespace z3d::setup
