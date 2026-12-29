// Replacements for a game's menu textures: a base mod's edits at a texture pack's scale, and pad
// glyphs.
//
// A base mod that edits a vanilla texture changes its Azahar hash, so the texture pack's
// high-resolution copy of the vanilla texture no longer applies. Each replacement starts from that
// copy and redoes the mod's edits at the pack's scale, as an edit table lists them
// (sets/hud/*.json): re-lettered areas keep the pack's vanilla art, moved art is copied, new
// lettering is drawn in port-assets' key font, and the 3DS button prompts the mod leaves become
// port-assets' Xbox pad glyphs, and a "ui" cell is one of our own menu pieces (menu_art.hpp). The
// result is named after the mod's texture, so the pack covers the mod's version too.
//
// With no base mod behind a texture only the prompts change, and the replacement carries the
// name of the pack's own copy, which the set then leaves out. A texture inside a GAR archive is
// named `<archive>.gar/<file>.ctxb`. A language the pack has no copies of ("stand_in": language to
// another) is drawn at the pack's scale from the other language's copy, and from its own pixels
// enlarged in and around what differs (its words); "words" adds boxes of a texture to that.
//
// A texture whose prompt cells each name the app's key binding for that prompt ("key":
// "<table> <name>" lines of `z3d --keys`, several for one cell) also gets a keyboard image: each
// cell a key cap labelled with the app's key, or the mouse button. The core shows it while the
// player last used the keyboard (the pack's variants/keyboard/). And a touch image
// (variants/touch/): each cell the silhouette of what a finger presses for it, so no prompt names
// a button there.
#pragma once

#include "base/kit.hpp"
#include "formats/texture_pack.hpp"
#include "imaging/app_keys.hpp"
#include "imaging/game_files.hpp"

#include <filesystem>
#include <optional>
#include <string_view>

namespace z3d::setup {

inline constexpr size_t kMenusAtOnce = 2;

// Takes the menus' images by the pack's file name: every texture's with the pad's prompts, and
// those with the keyboard's and touch's of a texture whose prompts name keys.
struct PutMenus {
  PutImage pad;
  PutImage keyboard;
  PutImage touch;
};

// `table` is the edits' under sets/, `read` the game's own files and `baseRomfs` the folder, if
// any, of those the base mod replaces. Without a pack the edits go on the game's own textures
// enlarged. `atOnce` textures are worked on together, on no more cores than there are: each of a 4K
// pack's takes up to 200 MB meanwhile.
void menuImages(const Kit &kit, std::string_view table, const ReadGame &read,
                const std::optional<std::filesystem::path> &baseRomfs, const TexturePack *pack,
                const AppKeys &keys, const PutMenus &put, size_t atOnce = kMenusAtOnce);

} // namespace z3d::setup
