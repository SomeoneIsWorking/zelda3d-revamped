// The single-screen menus' drawing (docs/plans/oot3d-single-screen.md): the shared menu atlas's
// pieces, the game's item icons, its font's glyphs and its message prompt icons, each kind a pool
// of layouts of the game's own (menu_layout.hpp) built with the pause screens and drawn in the
// touch screen's pass, which goes over the top screen's picture (one_screen.cpp). Calls are in the
// top screen's pixels; what is drawn later goes over what is drawn earlier, a layout at a time, so
// a caller draws its pieces of one kind together.
#pragma once

#include "menu_atlas.hpp"
#include "menu_layout.hpp"
#include "menu_room.hpp"
#include "symbols.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::oot3d {

enum class Align : uint8_t { Left, Centre, Right };

// The menus' text colours: dark ink, faded ink, the paper's own colour, gold, white and what is
// carved in stone.
enum class Ink : uint8_t { Dark, Faded, Paper, Gold, White, Carved };

// A colour an atlas piece's own is multiplied by.
struct Tint {
  float red = 1.0F;
  float green = 1.0F;
  float blue = 1.0F;
};

// A button's glyph, named by its cell of the message text's prompt sheet (message/parts.ctxb,
// decomp z3Dmessage.hpp MESSAGE_ICON_*), in its pixels, and drawn from ours (prompts.hpp): the
// pad's button, the key the app binds there or what a finger presses, by the device in use.
struct MenuIcon {
  int16_t u;
  int16_t v;
};
inline constexpr MenuIcon kIconA{kMessageIconButtonsX, kMessageIconButtonsY};
inline constexpr MenuIcon kIconB{kMessageIconButtonsX + kMessageIconCell, kMessageIconButtonsY};
inline constexpr MenuIcon kIconL{kMessageIconButtonsX + 4 * kMessageIconCell, kMessageIconButtonsY};
inline constexpr MenuIcon kIconR{kMessageIconButtonsX + 5 * kMessageIconCell, kMessageIconButtonsY};
// START, in a cell the game leaves empty (oot3d-prompts.json's "name start"): the game's own START
// glyph (224, 32) is keyed to play's item screen.
inline constexpr MenuIcon kIconStart{kMessageIconButtonsX + 5 * kMessageIconCell,
                                     5 * kMessageIconCell};
// The circle pad's cell, the left stick on the pad and the movement keys on the keyboard.
inline constexpr MenuIcon kIconStick{kMessageIconButtonsX, 0};
// The single-screen menus' A, X, L and R, after the slots' labels (its "pause" keys): the
// pad's buttons, and the keys the app's pause menus table binds there (Space, X, Q and E), which
// differ from the text's by-name keys.
inline constexpr MenuIcon kIconMenuA{11 * kMessageIconCell, 6 * kMessageIconCell};
inline constexpr MenuIcon kIconMenuX{12 * kMessageIconCell, 6 * kMessageIconCell};
inline constexpr MenuIcon kIconMenuL{13 * kMessageIconCell, 6 * kMessageIconCell};
inline constexpr MenuIcon kIconMenuR{14 * kMessageIconCell, 6 * kMessageIconCell};
// The button on BACK. The game's art has a B there, a circle 12.4 pixels wide, with its middle this
// far from the corner of BACK's word: ours is as large as covers it.
inline constexpr MenuIcon kIconBack{6 * kMessageIconCell, 7 * kMessageIconCell};
inline constexpr float kBackButton = 15.2F;
inline constexpr float kBackButtonX = 26.5F;
inline constexpr float kBackButtonY = 12.2F;
// Item slot n's label: the row at y 96 holds one a slot, its pad button or its key.
constexpr MenuIcon slotIcon(uint32_t slot) {
  return {static_cast<int16_t>(slot * kMessageIconCell), 6 * kMessageIconCell};
}

class MenuCanvas {
public:
  // With the pause screens (pause_screens.cpp initItemMenu): the layouts made before are gone with
  // the screens' memory; the next ready makes them again.
  void forget() {
    built_ = false;
    wanted_ = true;
  }
  // Whether the canvas can draw: its layouts and sheets made on the first call after forget, once
  // the game's screens have made theirs. Only the single-screen design calls it, so the game's
  // screens alone keep their memory as before.
  bool ready();
  // Starts a frame of the menus at `alpha`.
  void begin(float alpha);
  // From here the frame is drawn for a projection that scales the touch screen by `placing` (the
  // Map tab, one_screen.cpp): each place is taken back by as much, so it shows where it is
  // asked for. begin puts it back to none.
  void undoScale(const ScreenScale &placing) {
    placing_ = placing;
  }
  // From here to the next split the frame stands on a wall of the menus' room (menu_room.hpp),
  // a page's places on it from the canvas's top left. begin and split lay it flat again.
  void standOn(const WallMatrix &wall) {
    wall_ = wall;
    walled_ = true;
  }
  // A piece with its top left at (x, y), at its own size or stretched to width x height.
  void piece(const AtlasPiece &piece, float x, float y);
  void piece(const AtlasPiece &piece, float x, float y, float width, float height);
  // The same in a colour, or from `left` to `right` across it.
  void piece(const AtlasPiece &piece, float x, float y, float width, float height, const Tint &left,
             const Tint &right);
  void piece(const AtlasPiece &piece, float x, float y, float width, float height,
             const Tint &tint) {
    this->piece(piece, x, y, width, height, tint, tint);
  }
  // A button's glyph, `size` square, with its top left at (x, y). Glyphs go over the rest of the
  // frame, drawn together at its end.
  void icon(const MenuIcon &icon, float x, float y, float size);
  // The item's icon, `size` across, centred on (x, y), without the game's count.
  void item(uint8_t item, float x, float y, float size);
  // Message `message` in the game's font, its cells `size` high: its first line's middle at y,
  // each line `size` below the last; its prompt icons ({24:xx}) inline. Its widest line's width.
  float text(int32_t message, float x, float y, Align align, float size, Ink ink);
  // Message `message` from the left at x, its first line's middle at y, broken at its spaces into
  // lines no wider than `width` (its own line breaks taken as spaces) and drawn at the largest
  // size up to `size` whose lines fit `height` from the first line's top; where `centred`, y is
  // the lines' middle instead. Its lines' size.
  float wrappedText(int32_t message, float x, float y, float width, float height, float size,
                    Ink ink, bool centred = false);
  // The message's widest line's width at `size`, as text draws it.
  [[nodiscard]] float width(int32_t message, float size) const;
  // Draws the frame: every layout used, in the order used.
  void end();
  // Draws what the frame holds so far, under whatever is drawn next (the game's own screen); the
  // frame goes on in layouts not yet used, to end.
  void split();

private:
  enum class Kind : uint8_t { Atlas, Items, Glyphs, Icons };
  static constexpr size_t kKinds = 4;
  static constexpr size_t kLayouts = 24;
  struct Pool {
    Kind kind;
    uint32_t quads;
    size_t layouts;
  };
  static constexpr Pool kPools[kKinds] = {
      {Kind::Atlas, 48, 9}, {Kind::Items, 40, 4}, {Kind::Glyphs, 64, 8}, {Kind::Icons, 48, 3}};
  // The glyphs icon asked for this frame, drawn at its end.
  struct PendingIcon {
    MenuIcon icon;
    float x;
    float y;
    float size;
  };
  static constexpr size_t kPendingIcons = 24;

  void build();
  // Makes layout `index`, on the first frame that needs it: the designs need different ones.
  void make(size_t index);
  // A quad from the kind's layout in use, or the kind's next free one; false when they are spent.
  bool take(Kind kind, size_t &layout, uint32_t &quad);
  // A glyph's or an icon's quad at (x, y), `size` square, from its sheet's cell at (u, v).
  // wrappedText's lines at `size`: drawn where `draw`; how many there are.
  uint32_t wrapLines(int32_t message, float x, float y, float width, float size, Ink ink,
                     bool draw);
  void cell(Kind kind, float u, float v, float cellSide, float x, float y, float size, Ink ink);

  MenuLayout layouts_[kLayouts];
  bool made_[kLayouts] = {};
  void *atlas_ = nullptr;
  void *font_ = nullptr;
  void *icons_ = nullptr;
  Kind kinds_[kLayouts] = {};
  uint32_t counts_[kLayouts] = {};
  uint32_t used_[kLayouts] = {};
  bool taken_[kLayouts] = {};
  // The layouts in the order this frame took them.
  size_t order_[kLayouts] = {};
  size_t ordered_ = 0;
  PendingIcon pending_[kPendingIcons] = {};
  size_t pendingCount_ = 0;
  float alpha_ = 1.0F;
  ScreenScale placing_;
  WallMatrix wall_{};
  bool walled_ = false;
  // A place in the touch screen's pixels taken back by undoScale's.
  [[nodiscard]] float atX(float x) const {
    return placing_.undoX(x);
  }
  [[nodiscard]] float atY(float y) const {
    return placing_.undoY(y);
  }
  bool built_ = false;
  bool wanted_ = false;
};

// The message's text in the language the game reads (MessageManager.language), and its length; null
// for a number the file lacks.
const uint8_t *menuMessage(int32_t number, uint32_t &length);

} // namespace z3dmods::oot3d
