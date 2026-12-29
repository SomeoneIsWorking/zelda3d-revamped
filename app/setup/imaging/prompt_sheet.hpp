// Our sheet of button prompts (sets/hud/<game>-prompts.json): every prompt once a device, which the
// patch draws in the place of the game's own, choosing the cell by the device in use
// (tools/z3dmods/prompt_sheet.py, patch/<game>/prompts.hpp). The sheet is one of the game's
// files, so the prompts show with custom textures off; with them on, the same sheet drawn at the
// size a 4K screen shows it stands in for it, with a texture pack or without.
#pragma once

#include "base/bytes.hpp"
#include "base/kit.hpp"
#include "imaging/app_keys.hpp"

#include <string_view>

namespace z3d::setup {

struct PromptSheet {
  // The game's own, by romfs path.
  Files files;
  // What is shown for it, by the name a pack with `newHash` gives it (formats/pica_texture.hpp).
  Files images;
};

// Empty for a game without such a sheet.
[[nodiscard]] PromptSheet promptSheet(const Kit &kit, std::string_view game, const AppKeys &keys,
                                      bool newHash);

} // namespace z3d::setup
