// A game's own text made for the PC, as sets/text/<game>.json defines it:
//
// - "font": the game's font file drawn again from an outline font (sets/fonts/) at a weight, and
//   the texture pack's images of it at a scale. An image's name is the hash of the texture the game
//   makes of the font (OoT3D: its static glyph texture, patch/oot3d/font_atlas.cpp; MM3D: each
//   sheet).
// - "outlined_fonts": the game's outlined bitmap fonts (OoT3D's file-select date), each with the
//   same keys; their files stay as they are and only their glyph texture is drawn again.
// - "menu_sheet": the RomFS path of the text font's glyphs as one white sheet the patch's menus
// draw
//   in any colour (OoT3D: menu_canvas.cpp), the static glyph texture's cells, and its pack image.
// - "messages": one table a language, applied in order: the message file, the language (QM: its
//   index in the file; GMSG files hold one each) and "edits", a file beside the table with that
//   language's edits: each a regular expression over the message's markup and what to put; "only"
//   or "except" name messages by number. An edit that changes nothing is an error. "menu_language"
//   (QM) names the language of our menu messages (menu_text.hpp) added to that language's texts.
#pragma once

#include "imaging/menu_text.hpp"

namespace z3d::setup {

struct GameText {
  // The game's files to replace, by RomFS path.
  Files files;
  // The pack's images, by file name.
  Files images;
};

// `table` is the text's under sets/, and `newHash` how the pack names textures
// (formats/pica_texture.hpp).
[[nodiscard]] GameText makeText(const Kit &kit, std::string_view table, const ReadGame &read,
                                const MenuText &menus, bool newHash);

} // namespace z3d::setup
