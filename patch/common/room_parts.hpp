// What both games' room of pages (menu_room.hpp) draws alike from the shared atlas's room pieces
// (tools/z3dmods/room_art.py): the pages' stone, coloured, with its raised and sunken bevels, the
// openings, the cursor, counts, the heart, and the plates that stand before the room. `Canvas`
// draws a piece at a place, in a size and a colour or two; the art is each game's atlas's.
#pragma once

#include "menu_frame.hpp"
#include "menu_room.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods {

// A colour an atlas piece's own is multiplied by.
struct Tint {
  float red = 1.0F;
  float green = 1.0F;
  float blue = 1.0F;
};

struct RoomArea {
  float x;
  float y;
  float width;
  float height;
};
inline constexpr RoomArea kRoomPage = {0.0F, 0.0F, kRoomPageWidth, kRoomPageHeight};

// A page's stone: its colour at the sides and in the middle, over the stone's own grey.
struct RoomStone {
  Tint side;
  Tint middle;
};

// A page's title, carved into its head.
inline constexpr float kRoomTitleMiddle = 11.0F;
inline constexpr float kRoomTitleSize = 15.0F;
// The cut's lower edge, which catches the light, below and right of it.
inline constexpr float kRoomTitleEdge = 0.7F;
// The frame round what is worn or held by a button, and the cursor's, this far outside its icon.
inline constexpr float kRoomPickedGrow = 2.0F;
inline constexpr float kRoomCursorGrow = 3.0F;
inline constexpr float kRoomDigitWidth = 7.0F;
// The stone plates before the room, in the canvas's pixels: the name's, and the two a page is
// turned on, with their button's icon.
inline constexpr RoomArea kRoomPlate = {100.0F, 198.0F, 200.0F, 22.0F};
inline constexpr float kRoomPlateMargin = 8.0F;
inline constexpr float kRoomPointerTop = 112.0F;
inline constexpr float kRoomPointerLeft = 62.0F;
inline constexpr float kRoomPointerIcon = 13.0F;
inline constexpr float kRoomPointerIconIn = 6.5F;

// Quest Status's staff: five lines, the first at `top`, a note's pitch from the foot's line up.
inline constexpr float kRoomStaffTop = 124.0F;
inline constexpr float kRoomStaffGap = 5.0F;
inline constexpr float kRoomStaffLeft = 14.0F;
inline constexpr float kRoomStaffRight = 128.0F;

template <typename Canvas, typename Piece> class RoomParts {
public:
  // The atlas's room pieces.
  struct Art {
    const Piece *stone;
    const Piece *bevel[3][3];
    const Piece *shade;
    const Piece *corner;
    const Piece *picked;
    const Piece *pointer;
    const Piece (*digits)[10];
    const Piece *heart;
    const Piece *heartFull;
  };

  constexpr explicit RoomParts(const Art &art) : art_(art) {
  }

  // `area` of a stone part `whole` wide, laid with the tile, which joins itself, from the part's
  // corner, and cut in the part's middle, where its colour turns.
  void stone(Canvas &canvas, const RoomStone &stone, const RoomArea &area,
             const RoomArea &whole) const {
    const float side = art_.stone->width;
    const auto after = [](float at, float step) {
      return (static_cast<float>(static_cast<int32_t>(at / step)) + 1.0F) * step;
    };
    const float right = area.x + area.width - whole.x;
    const float foot = area.y + area.height - whole.y;
    for (float y = area.y - whole.y; y < foot;) {
      const float below = least(after(y, side), foot);
      for (float x = area.x - whole.x; x < right;) {
        float next = least(after(x, side), right);
        if (x < whole.width / 2.0F && next > whole.width / 2.0F) {
          next = whole.width / 2.0F;
        }
        Piece cut = *art_.stone;
        cut.u += cut.uWidth * (x - after(x, side) + side) / side;
        cut.v += cut.vHeight * (y - after(y, side) + side) / side;
        cut.uWidth *= (next - x) / side;
        cut.vHeight *= (below - y) / side;
        canvas.piece(cut, whole.x + x, whole.y + y, next - x, below - y,
                     stoneAt(stone, x, whole.width), stoneAt(stone, next, whole.width));
        x = next;
      }
      y = below;
    }
  }

  // The bevel along the inside of `area`: raised, or sunk, which is the raised one turned round.
  void bevel(Canvas &canvas, const RoomArea &area, bool sunk) const {
    constexpr int kLast = 2;
    const float corner = art_.bevel[0][0]->width;
    const float xs[] = {area.x, area.x + corner, area.x + area.width - corner, area.x + area.width};
    const float ys[] = {area.y, area.y + corner, area.y + area.height - corner,
                        area.y + area.height};
    for (int row = 0; row <= kLast; ++row) {
      for (int column = 0; column <= kLast; ++column) {
        const Piece *slice =
            sunk ? art_.bevel[kLast - row][kLast - column] : art_.bevel[row][column];
        if (slice == nullptr) {
          continue;
        }
        Piece turned = *slice;
        if (sunk) {
          turned.u += turned.uWidth;
          turned.v += turned.vHeight;
          turned.uWidth = -turned.uWidth;
          turned.vHeight = -turned.vHeight;
        }
        canvas.piece(turned, xs[column], ys[row], xs[column + 1] - xs[column],
                     ys[row + 1] - ys[row]);
      }
    }
  }

  // A page's stone round `opening`, or whole where it has none.
  void page(Canvas &canvas, const RoomStone &colour, const RoomArea *opening) const {
    const RoomArea &page = kRoomPage;
    if (opening == nullptr) {
      stone(canvas, colour, page, page);
    } else {
      const float right = opening->x + opening->width;
      const float foot = opening->y + opening->height;
      stone(canvas, colour, {0.0F, 0.0F, page.width, opening->y}, page);
      stone(canvas, colour, {0.0F, foot, page.width, page.height - foot}, page);
      stone(canvas, colour, {0.0F, opening->y, opening->x, opening->height}, page);
      stone(canvas, colour, {right, opening->y, page.width - right, opening->height}, page);
    }
    bevel(canvas, page, false);
  }

  void darken(Canvas &canvas, const RoomArea &area) const {
    canvas.piece(*art_.shade, area.x, area.y, area.width, area.height);
  }

  // An opening the scene shows through, dark.
  void opening(Canvas &canvas, const RoomArea &opening) const {
    darken(canvas, opening);
    bevel(canvas, opening, true);
  }

  // The staff's lines, cut into the page.
  void staff(Canvas &canvas, uint32_t lines) const {
    constexpr float kGroove = 0.7F;
    for (uint32_t line = 0; line < lines; ++line) {
      canvas.piece(*art_.shade, kRoomStaffLeft,
                   kRoomStaffTop + kRoomStaffGap * static_cast<float>(line),
                   kRoomStaffRight - kRoomStaffLeft, kGroove);
    }
  }

  void picked(Canvas &canvas, float x, float y, float side) const {
    const float grown = side + 2.0F * kRoomPickedGrow;
    canvas.piece(*art_.picked, x - kRoomPickedGrow, y - kRoomPickedGrow, grown, grown);
  }

  // The cursor's four corners round a cell.
  void cursor(Canvas &canvas, float x, float y, float side) const {
    const float corner = art_.corner->width;
    for (int index = 0; index < 4; ++index) {
      const bool right = index % 2 != 0;
      const bool low = index >= 2;
      Piece piece = *art_.corner;
      if (right) {
        piece.u += piece.uWidth;
        piece.uWidth = -piece.uWidth;
      }
      if (low) {
        piece.v += piece.vHeight;
        piece.vHeight = -piece.vHeight;
      }
      canvas.piece(piece, right ? x + side + kRoomCursorGrow - corner : x - kRoomCursorGrow,
                   low ? y + side + kRoomCursorGrow - corner : y - kRoomCursorGrow);
    }
  }

  // `count` in the room's digits from x, its top at y.
  void count(Canvas &canvas, uint32_t count, float x, float y, const Tint &tint) const {
    const Piece *digits[3];
    const size_t used = menuNumberGlyphs(count, *art_.digits, digits);
    for (size_t i = 0; i < used; ++i) {
      canvas.piece(*digits[i], x, y, digits[i]->width, digits[i]->height, tint, tint);
      x += kRoomDigitWidth;
    }
  }

  // The heart with `held` of its quarters, each at its corner in `order`, halves across and down.
  void heart(Canvas &canvas, float x, float y, float side, uint32_t held,
             const float (&order)[4][2]) const {
    canvas.piece(*art_.heart, x, y, side, side);
    for (uint32_t i = 0; i < held && i < 4; ++i) {
      Piece quarter = *art_.heartFull;
      quarter.u += quarter.uWidth * order[i][0];
      quarter.v += quarter.vHeight * order[i][1];
      quarter.uWidth /= 2.0F;
      quarter.vHeight /= 2.0F;
      canvas.piece(quarter, x + side * order[i][0], y + side * order[i][1], side / 2.0F,
                   side / 2.0F);
    }
  }

  // The stone plate before the room that names what the cursor is on.
  void plate(Canvas &canvas, const RoomStone &colour) const {
    stone(canvas, colour, kRoomPlate, kRoomPlate);
    bevel(canvas, kRoomPlate, false);
  }

  // The two plates the room is turned on, without their buttons' icons.
  void pointers(Canvas &canvas, const Tint &tint) const {
    const Piece &plate = *art_.pointer;
    canvas.piece(plate, kRoomPointerLeft, kRoomPointerTop, plate.width, plate.height, tint, tint);
    Piece mirrored = plate;
    mirrored.u += mirrored.uWidth;
    mirrored.uWidth = -mirrored.uWidth;
    canvas.piece(mirrored, pointerRight(), kRoomPointerTop, plate.width, plate.height, tint, tint);
  }
  [[nodiscard]] constexpr float pointerRight() const {
    return kCanvasWidth - kRoomPointerLeft - art_.pointer->width;
  }
  // -1 or 1 for the pointer under (x, y), or 0.
  [[nodiscard]] int pointerAt(float x, float y) const {
    const Piece &plate = *art_.pointer;
    if (y < kRoomPointerTop || y >= kRoomPointerTop + plate.height) {
      return 0;
    }
    if (x >= kRoomPointerLeft && x < kRoomPointerLeft + plate.width) {
      return -1;
    }
    return x >= pointerRight() && x < pointerRight() + plate.width ? 1 : 0;
  }

private:
  static constexpr float least(float a, float b) {
    return a < b ? a : b;
  }
  static constexpr Tint between(const Tint &from, const Tint &to, float part) {
    return {from.red + (to.red - from.red) * part, from.green + (to.green - from.green) * part,
            from.blue + (to.blue - from.blue) * part};
  }
  // The stone's colour `x` along a part `width` wide.
  static constexpr Tint stoneAt(const RoomStone &stone, float x, float width) {
    const float off = 2.0F * x / width - 1.0F;
    return between(stone.middle, stone.side, off < 0.0F ? -off : off);
  }

  Art art_;
};

// How far aside a step may go for each pixel along.
inline constexpr float kMostAside = 3.0F;

// The nearest of a page's cells from `from` a step (`across`, `down`) away, or `from`. A cell has
// its place in x and y and its side.
template <typename Cell>
int32_t nearestRoomCell(const Cell *cells, int32_t count, int32_t from, int across, int down) {
  const auto middleX = [&](int32_t at) {
    return cells[at].x + cells[at].side / 2.0F;
  };
  const auto middleY = [&](int32_t at) {
    return cells[at].y + cells[at].side / 2.0F;
  };
  const bool level = across != 0;
  const auto way = static_cast<float>(level ? across : down);
  int32_t best = from;
  float bestScore = 0.0F;
  for (int32_t i = 0; i < count; ++i) {
    const float dx = middleX(i) - middleX(from);
    const float dy = middleY(i) - middleY(from);
    const float along = (level ? dx : dy) * way;
    const float aside = level ? dy : dx;
    const float off = aside < 0.0F ? -aside : aside;
    // Not what lies so far aside that the move would hardly be the one asked for.
    if (along <= 1.0F || off > kMostAside * along) {
      continue;
    }
    const float score = along + 2.0F * off;
    if (best == from || score < bestScore) {
      best = i;
      bestScore = score;
    }
  }
  return best;
}

} // namespace z3dmods
