// The single-screen menus' drawing (docs/plans/single-screen-menu-mockups.md): our atlas's pieces,
// the game's item icons and its text, each a layout of the game's made once and queued on the top
// screen over the last, in the order drawn. A frame's drawing starts with begin.
#pragma once

#include "../common/room_parts.hpp"
#include "menu_atlas.hpp"
#include "menu_room.hpp"
#include "symbols.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {

enum class Align : uint8_t { Left, Centre, Right };

// The menus' text colours: dark ink, faded ink, the paper's own colour, white, what is carved in
// stone, and the game's own red, blue and light blue.
enum class Ink : uint8_t { Dark, Faded, Paper, White, Carved, Red, Blue, LightBlue };

// A line holds up to 64 glyphs and is placed by its middle; a paragraph holds up to 128, its
// lines where its message breaks, and is placed by its top.
enum class TextRoom : uint8_t { Line, Paragraph };

// One text on the menus: the game's layout it is drawn with, kept by its owner so that the
// message is set only when it changes (setting one is costly and borrows play's message box).
class MenuText {
public:
  constexpr MenuText() = default;
  constexpr explicit MenuText(TextRoom room) : room_(room) {
  }

private:
  friend class MenuCanvas;
  TextRoom room_ = TextRoom::Line;
  void *layout_ = nullptr;
  uint8_t *pane_ = nullptr;
  int32_t message_ = -1;
  Align align_ = Align::Left;
  Ink ink_ = Ink::Dark;
};

// The item's frame in the item icons' picture.
uint8_t itemIconFrame(uint8_t item);

class MenuCanvas {
public:
  // Starts a frame: the parts drawn from here are queued on `manager`.
  // `after` is the last order the screen's own layouts take; the canvas draws over them.
  void begin(void *manager, uint32_t after = 1);
  // The parts drawn from here go to the layout queue `drawQueue`, after its order `after`.
  void into(uint32_t drawQueue, uint32_t after);
  // What is drawn from here stands on a wall of the menus' room (menu_room.hpp), or lies flat with
  // null, as after begin.
  void standOn(const WallMatrix *wall);
  // A piece with its top left at (x, y), at its own size or stretched to width x height.
  void piece(const AtlasPiece &piece, float x, float y);
  void piece(const AtlasPiece &piece, float x, float y, float width, float height);
  // The same in a colour, from `left` to `right` across it.
  void piece(const AtlasPiece &piece, float x, float y, float width, float height, const Tint &left,
             const Tint &right);
  // The item's icon, `size` across, centred on (x, y); its count when `count` is set.
  void item(uint8_t item, float x, float y, float size, bool count);
  // The item icons' picture at `frame`, `size` across, centred on (x, y).
  void icon(uint8_t frame, float x, float y, float size);
  // A person's face from the notebook's art (frame: the person's code less 0x6C), `size` across,
  // centred on (x, y), with its stamp: 0 none, 1 the stamp, 2 the failure's mark; and the alarm's
  // clock with `clock`.
  void face(uint8_t frame, uint8_t mark, bool clock, float x, float y, float size);
  // A layout of the game's, over what is drawn so far.
  void layout(void *layout);
  // A message in the game's font, `size` points high, at y by its room's placing; its laid-out
  // width. Smaller where it would be wider than `most`, if that is set.
  float text(MenuText &text, int32_t message, float x, float y, Align align, float size, Ink ink,
             float most = 0.0F);

private:
  static constexpr size_t kPictures = 256;
  static constexpr size_t kIcons = 80;
  static constexpr size_t kFaces = 24;
  // A face's layout and its two players.
  struct Face {
    void *layout;
    void *change;
    void *mark;
    uint8_t *clock;
  };

  bool make();
  void *nextIcon();
  void queue(void *layout);
  // The next picture's layout, laid out as `piece` asks and not yet queued, or null.
  uint8_t *picture(const AtlasPiece &piece, float x, float y, float width, float height,
                   void *&layout);

  void *manager_ = nullptr;
  uint32_t queue_ = 0;
  uint32_t order_ = 0;
  void *pictures_[kPictures] = {};
  void *icons_[kIcons] = {};
  // Each one's picture's place in the sheet as last drawn.
  float areas_[kIcons][4] = {};
  Face faces_[kFaces] = {};
  size_t usedPictures_ = 0;
  size_t usedIcons_ = 0;
  size_t usedFaces_ = 0;
  alignas(16) uint8_t texture_[kTextureSize] = {};
  // The wall asked for, which the next layout queued takes up.
  WallMatrix wall_ = {};
  bool walled_ = false;
  bool wallNew_ = false;
  bool tried_ = false;
  bool made_ = false;
};

} // namespace z3dmods::mm3d
