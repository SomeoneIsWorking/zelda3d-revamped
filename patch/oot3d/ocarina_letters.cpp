// The ocarina's letters from our own sheet, for the device in use: the play page's five notes', and
// the notes of the song on show under the song list. The game draws both with quads of the pages'
// one batch; its letters go, and ours are drawn right after the pages, in the page's own pixels, so
// they are placed and scaled with it (one_screen.cpp), and slide with it by its quads' offsets.
#include "ocarina_letters.hpp"

#include "../common/guest.hpp"
#include "../common/view.hpp"
#include "menu_layout.hpp"
#include "menu_quads.hpp"
#include "ocarina_pages.hpp"
#include "ocarina_touch.hpp"
#include "prompts.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The game's OcarinaScreen_Draw, from hooks.s.
void ocarinaScreenDrawGame();
void drawOcarinaScreen();
void placeSongNotes();

namespace {

// The notes' prompts, from the first, by the game's numbers for them: L, R, Y, X and A.
inline constexpr int32_t kNotesU = 0;
inline constexpr int32_t kNotesV = 3 * kMessageIconCell;
inline constexpr uint32_t kNotes = 5;
// The letters' quads in the page's batch, by the notes' numbers. X's and Y's change places on our
// page, as they lie on an Xbox pad (ocarina_pages.cpp).
inline constexpr uint32_t kLetterQuads[kNotes] = {
    kOcarinaScreenQuadLetterL, kOcarinaScreenQuadLetterR, kOcarinaScreenQuadLetterY,
    kOcarinaScreenQuadLetterX, kOcarinaScreenQuadLetterA};
inline constexpr uint32_t kPlaceQuads[kNotes] = {
    kOcarinaScreenQuadLetterL, kOcarinaScreenQuadLetterR, kOcarinaScreenQuadLetterX,
    kOcarinaScreenQuadLetterY, kOcarinaScreenQuadLetterA};
inline constexpr float kLetterSide = 21.0F;
inline constexpr float kSongNoteSide = kMessageIconCell;
// What opens the song list, on the corner of its button on the page that plays, which the page
// draws: the corner and the prompt's side in the top screen's pixels, as Quit's
// (ocarina_pages.cpp); it goes to the view's corner with the page.
inline constexpr int32_t kSongsU = 10 * kMessageIconCell;
inline constexpr int32_t kSongsV = kMessageIconCell;
inline constexpr float kSongsLeft = 367.0F;
inline constexpr float kSongsTop = 75.0F;
inline constexpr float kSongsSide = 12.0F;
inline constexpr QuadTables kPageQuads{kOcarinaScreenQuadPositions, kOcarinaScreenQuadSizes};

struct Point {
  float x;
  float y;
};

Point pointAt(uintptr_t table, uint32_t quad) {
  return {guest::read<float>(table + quad * kVec2fSize),
          guest::read<float>(table + quad * kVec2fSize + sizeof(float))};
}

// How far a quad of the page's is from its place as the page slides in and out, or hides it.
Point offsetOf(uint32_t quad) {
  const auto batch = guest::read<uintptr_t>(kOcarinaScreenQuads);
  return pointAt(guest::read<uintptr_t>(batch + kQuadBatchOffsets), quad);
}

class Letters {
public:
  void build(void *sheet) {
    layout_.create(kNotes + kSongNotes + 1);
    usePromptSheet(layout_, sheet);
    built_ = true;
  }

  void draw() const {
    if (!built_) {
      return;
    }
    for (uint32_t note = 0; note < kNotes; ++note) {
      const Point corner = pointAt(kPageQuads.positions, kPlaceQuads[note]);
      const Point size = pointAt(kPageQuads.sizes, kPlaceQuads[note]);
      const Point offset = offsetOf(kLetterQuads[note]);
      put(note, note, corner.x + offset.x + (size.x - kLetterSide) / 2.0F,
          corner.y + offset.y + (size.y - kLetterSide) / 2.0F, kLetterSide);
    }
    const uint32_t entry = guest::read<uint32_t>(kOcarinaSongListShown);
    const uint32_t count =
        guest::read<int32_t>(kOcarinaScreenState) == kOcarinaScreenSongList && songOnShow() >= 0
            ? guest::read<uint32_t>(kOcarinaListNoteCounts + entry * sizeof(uint32_t))
            : 0;
    for (uint32_t i = 0; i < kSongNotes; ++i) {
      if (i >= count) {
        layout_.place(kNotes + i, kOffScreen, 0.0F, 0.0F, 0.0F);
        continue;
      }
      const auto notes = guest::read<uintptr_t>(kOcarinaListNotes + entry * sizeof(uint32_t));
      const auto note = guest::read<uint32_t>(notes + i * sizeof(uint32_t));
      put(kNotes + i, note, static_cast<float>(kOcarinaListNotesX + i * kOcarinaListNotesPitch),
          guest::read<float>(kOcarinaListNoteRows + note * sizeof(float)), kSongNoteSide);
    }
    drawSongsButton();
    layout_.fade(1.0F);
    layout_.draw();
  }

private:
  static constexpr uint32_t kSongNotes = kOcarinaListNotesMost;
  static constexpr uint32_t kSongsButton = kNotes + kSongNotes;

  // It comes and goes with the letters; a finger presses the button itself.
  void drawSongsButton() const {
    const PagePlace page = ocarinaPlace();
    const Point offset = offsetOf(kLetterQuads[0]);
    const float left = kSongsLeft + view().toRight();
    const float top = kSongsTop + view().toTop();
    const float x =
        deviceInUse() == HostDevice::Touch ? kOffScreen : (left - page.left) / page.scale;
    setPrompt(layout_, kSongsButton, kSongsU, kSongsV);
    layout_.place(kSongsButton, x + offset.x, (top - page.top) / page.scale + offset.y,
                  kSongsSide / page.scale, kSongsSide / page.scale);
  }

  void put(uint32_t quad, uint32_t note, float x, float y, float side) const {
    setPrompt(layout_, quad, kNotesU + static_cast<int32_t>(note) * kMessageIconCell, kNotesV);
    layout_.place(quad, x, y, side, side);
  }

  MenuLayout layout_;
  bool built_ = false;
};

constinit Letters letters;

} // namespace

void buildOcarinaLetters(void *promptSheet) {
  letters.build(promptSheet);
}

void hideOcarinaLetters(uintptr_t batch) {
  for (const uint32_t quad : kLetterQuads) {
    shiftQuads(batch, kPageQuads, {quad, 1}, {kOffScreen, 0.0F});
  }
}

// OcarinaScreen_PlaceSongNotes, replaced (hooks.s song_notes): the game's quads for them stay
// empty.
void placeSongNotes() {
}

// OcarinaScreen_Draw, overridden (hooks.s ocarina_draw).
void drawOcarinaScreen() {
  ocarinaScreenDrawGame();
  if (guest::read<int32_t>(kOcarinaScreenState) != kOcarinaScreenClosed) {
    letters.draw();
  }
}

} // namespace z3dmods::oot3d
