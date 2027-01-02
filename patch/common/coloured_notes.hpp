// A song's notes on a menu's page where the player's device has no buttons for them: a note each,
// in its colour. `Canvas` is either game's MenuCanvas and `Piece` its atlas's note.
#pragma once

#include "note_colours.hpp"
#include "room_parts.hpp"

#include <stdint.h>

namespace z3dmods {

inline constexpr Tint noteTint(uint32_t note) {
  constexpr float kFull = 255.0F;
  const uint32_t colour = kNoteColours[note < kNoteColourCount ? note : 0];
  return {static_cast<float>(colour >> 16U & 0xFFU) / kFull,
          static_cast<float>(colour >> 8U & 0xFFU) / kFull,
          static_cast<float>(colour & 0xFFU) / kFull};
}

// Where the note's head has its middle in its picture, from the top.
inline constexpr float kNoteHead = 0.79F;

// One note, `size` tall, its picture's middle at (x, y).
template <typename Canvas, typename Piece>
void drawColouredNote(Canvas &canvas, const Piece &piece, uint32_t note, float x, float y,
                      float size) {
  const float width = piece.width * size / piece.height;
  const Tint tint = noteTint(note);
  canvas.piece(piece, x - width / 2.0F, y - size / 2.0F, width, size, tint, tint);
}

// A song table's row, its count first, from `left` on.
template <typename Canvas, typename Piece>
void drawColouredSong(Canvas &canvas, const Piece &piece, const uint8_t *row, float left, float y,
                      float size) {
  constexpr float kStep = 0.95F;
  for (uint32_t i = 0; i < row[0]; ++i) {
    drawColouredNote(canvas, piece, row[1 + i],
                     left + size * (0.5F + kStep * static_cast<float>(i)), y, size);
  }
}

} // namespace z3dmods
