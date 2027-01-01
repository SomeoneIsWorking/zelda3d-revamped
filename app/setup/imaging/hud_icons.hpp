// The game art the app's play HUD draws (app/src/hud.hpp): item icons cut from the game's own icon
// sheet, or the texture pack's copy of it, by the game's table of an icon frame per item id, and
// named pieces (the rupee, the key, the hearts) cut from the HUD's sheet the same way.
//
// patch/<game>/hud.json names them under `icons`: `sheet` (a RomFS CTXB, or
// `<archive>.gar/<file>`), `frame` (a frame's size in the sheet's own pixels), `columns` and
// `icons` (how many frames are icons; the sheet holds other art after them). A game with a table of
// an icon frame per item id names it: `frames` (the decomp's global), `count` and `none` (its
// length and its "no icon" value). Without one, an item's frame is its id.
//
// `art` names the HUD's sheet (`sheet`) and each piece's place in the sheet's own pixels
// (`<name>`: [x, y, w, h]).
//
// Each `picture` is one the game puts together from a sheet's pieces, kept larger than an icon: its
// `name`, its `sheet` and `pieces`, each [x, y, w, h] in the sheet's own pixels and then the
// piece's place in the picture, x and y. One with a negative width is mirrored and lies left of its
// x, as the game's own layouts have it.
//
// A piece or icon from the pack's copy keeps only the pack's ink joined to the game's own art in
// that cell: the pack's upscaled art spills a few pixels over the game's cell edges, and a cut
// taking a neighbour's spill in draws it as a line down the HUD.
//
// `words` names the sheet of the A button's words: cells of `cell` pixels from `first`, `rows` to a
// column, counted down each column; an action's number is its word's cell. `count` is how many
// cells are words and `none` the number that shows no word (the decomp's defines). `{language}` in
// `sheet` is each of `languages` (system language to the sheet's folder); a word is cut once a
// language, as `word_<the system's language number>_<action>`.
#pragma once

#include "base/kit.hpp"
#include "formats/texture_pack.hpp"
#include "imaging/game_files.hpp"

#include <string_view>

namespace z3d::setup {

// Gives `icon` each image by its name without an ending: an item's id or a piece's name. `sheet`
// gets the pack's copy of the icon sheet with each icon's cell cut as the HUD's icons are, by its
// file name: the game's menus draw the icons straight from the sheet. Nothing of it without a
// pack's copy, and nothing at all for a game without a table. `code` is the game's, `pack` null for
// a player without one.
void hudIcons(const Kit &kit, std::string_view game, const ReadGame &read, const TexturePack *pack,
              View code, const PutImage &icon, const PutImage &sheet);

} // namespace z3d::setup
