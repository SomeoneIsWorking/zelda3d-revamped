#include "imaging/staff_notes.hpp"

#include "formats/gar.hpp"

#include <array>
#include <stdexcept>
#include <string_view>

namespace z3d::setup {
namespace {

constexpr std::string_view kLayout = "OcarinaNote.mfl";
constexpr size_t kNotes = 5;
using Offsets = std::array<float, kNotes>;

// An animation's track of one property: its kind's word, then the keys.
constexpr uint32_t kAcross = 0x000A0001;
constexpr uint32_t kDown = 0x000B0001;
constexpr uint32_t kLastFrame = kNotes - 1;
constexpr uint32_t kPacked = 0x00020000;
constexpr size_t kKeys = 0x0C;
// A track by keys: the frame, the key's kind, its value.
constexpr size_t kKeySize = 0x0C;
constexpr size_t kKeyValue = 0x08;

// Where the notes L, R, Y, X and A are in the sheet, of its 256 by 128, past the cell at (176, 0):
// the game's, and the five clear ones from (16, 64).
constexpr Offsets kGameAcross{0.0F, 0.0625F, -0.0625F, -0.125F, -0.25F};
constexpr Offsets kGameDown{};
constexpr Offsets kOwnAcross{-0.625F, -0.5625F, -0.5F, -0.4375F, -0.375F};
constexpr Offsets kOwnDown{0.5F, 0.5F, 0.5F, 0.5F, 0.5F};

// A track's values from `at`, `step` apart, as `own` where they are the game's.
void replace(Bytes &data, size_t at, size_t step, const Offsets &game, const Offsets &own) {
  for (size_t note = 0; note < kNotes; ++note) {
    if (read<float>(data, at + note * step) != game.at(note)) {
      throw std::runtime_error("the staff's notes are not where the game has them");
    }
    write(data, at + note * step, own.at(note));
  }
}

} // namespace

Bytes withStaffNotes(Bytes archive) {
  const gar::Place layout = gar::placeOf(archive, kLayout);
  size_t tracks = 0;
  for (size_t at = layout.offset; at + kKeys <= layout.offset + layout.size; at += 4) {
    const auto kind = read<uint32_t>(archive, at);
    if (kind != kAcross && kind != kDown) {
      continue;
    }
    const Offsets &game = kind == kAcross ? kGameAcross : kGameDown;
    const Offsets &own = kind == kAcross ? kOwnAcross : kOwnDown;
    const auto first = read<uint32_t>(archive, at + 4);
    const auto second = read<uint32_t>(archive, at + 8);
    if (first == kNotes && second == kLastFrame) {
      replace(archive, at + kKeys + kKeyValue, kKeySize, game, own);
      ++tracks;
    } else if (first == kPacked && second == kLastFrame) {
      replace(archive, at + kKeys, sizeof(float), game, own);
      ++tracks;
    }
  }
  // Each property once by keys and once packed.
  if (tracks != 4) {
    throw std::runtime_error("the staff's notes have other tracks than the game's");
  }
  return archive;
}

} // namespace z3d::setup
