#include "notebook_page.hpp"

#include "../common/guest.hpp"
#include "pause_menu.hpp"
#include "symbols.hpp"
#include "top_touch_screen.hpp"

namespace z3dmods::mm3d {
namespace {

namespace nb = notebook;

inline constexpr Tint kWhite = {1.0F, 1.0F, 1.0F};
inline constexpr Tint kLineGrey = {0.42F, 0.42F, 0.42F};
inline constexpr Tint kLinePicked[2] = {{0.05F, 0.05F, 0.25F}, {0.30F, 0.32F, 0.85F}};
inline constexpr Tint kBarBlue = {0.0F, 0.0F, 0.82F};
// Only heard of.
inline constexpr Tint kBarHeard = {0.45F, 0.52F, 0.78F};
inline constexpr Tint kNowRed = {0.78F, 0.16F, 0.16F};

// The tag with the day and the clock.
inline constexpr RoomArea kTag = {70.0F, 6.0F, 104.0F, 16.0F};
inline constexpr float kTagDayLeft = 78.0F;
inline constexpr float kTagTimeLeft = 132.0F;
inline constexpr float kSmallText = 8.0F;

// The days' columns.
struct DayColours {
  Tint head;
  Tint lane;
  Tint hours;
};
inline constexpr DayColours kDayColours[nb::kDays] = {
    {{0.46F, 0.53F, 0.60F}, {0.66F, 0.72F, 0.73F}, {0.76F, 0.81F, 0.81F}},
    {{0.60F, 0.57F, 0.42F}, {0.77F, 0.75F, 0.60F}, {0.85F, 0.83F, 0.70F}},
    {{0.66F, 0.48F, 0.51F}, {0.90F, 0.79F, 0.79F}, {0.95F, 0.88F, 0.87F}}};
inline constexpr int32_t kDayText[nb::kDays] = {kMenuTextDayOne, kMenuTextDayTwo,
                                                kMenuTextFinalDay};
inline constexpr float kDaysLeft = 74.0F;
inline constexpr float kDayWidth = 94.0F;
inline constexpr float kDayGap = 5.0F;
inline constexpr float kDaysRight = kDaysLeft + kDayWidth * 3.0F + kDayGap * 2.0F;
inline constexpr float kHeadTop = 26.0F;
inline constexpr float kHeadHeight = 12.0F;
inline constexpr uint32_t kHourLines = 3;
// Six in the evening, half the day.
inline constexpr uint32_t kEvening = 18 * 60;
inline constexpr float kEveningScale = 0.55F;

// The days end under the box, over the prompts.
inline constexpr float kDaysFoot = 213.0F;

// The rows.
inline constexpr float kRowsTop = 41.0F;
inline constexpr float kRowPitch = 25.4F;
inline constexpr float kFaceX = 44.0F;
inline constexpr float kFaceSize = 22.0F;
inline constexpr float kFacePicked = 26.0F;
inline constexpr float kFaceCorner = 1.5F;
inline constexpr float kLineLeft = 56.0F;
inline constexpr float kStickerX = kDaysRight + 5.0F;
inline constexpr float kMoreX = 14.0F;
// A bar in its white rim, and how far two at one time stand apart.
inline constexpr float kBarHeight = 5.0F;
inline constexpr float kBarRim = 1.5F;
inline constexpr float kBarLeast = 5.0F;
inline constexpr float kBarApart = 5.0F;
inline constexpr float kMarkCorner = 2.0F;

// The box that tells of the cursor's place.
inline constexpr RoomArea kBox = {20.0F, 168.5F, 360.0F, 49.5F};
inline constexpr float kBoxFaceX = 40.0F;
inline constexpr float kBoxFaceSize = 26.0F;
inline constexpr float kBoxTextLeft = 60.0F;
inline constexpr float kBoxNameMiddle = kBox.y + 9.0F;
inline constexpr float kBoxPlaceRight = kBox.x + kBox.width - 12.0F;
inline constexpr float kBoxTextTop = kBox.y + 15.5F;
inline constexpr float kNameSize = 9.0F;

struct PageTexts {
  MenuText day;
  MenuText heads[nb::kDays];
  MenuText name;
  MenuText place;
  MenuText words{TextRoom::Paragraph};
  MenuText empty;
};
constinit PageTexts texts;

float dayLeft(uint32_t day) {
  return kDaysLeft + (kDayWidth + kDayGap) * static_cast<float>(day);
}

float minuteX(uint32_t minutes) {
  return kDayWidth * static_cast<float>(minutes) / static_cast<float>(nb::kDayMinutes);
}

float rowMiddle(uint32_t row) {
  return kRowsTop + kRowPitch * (static_cast<float>(row) + 0.5F);
}

void fill(MenuCanvas &canvas, float x, float y, float width, float height, const Tint &colour) {
  canvas.piece(kAtlasNoteWhite, x, y, width, height, colour, colour);
}

// `piece` turned over across, down or both.
AtlasPiece turned(AtlasPiece piece, bool across, bool down) {
  if (across) {
    piece.u += piece.uWidth;
    piece.uWidth = -piece.uWidth;
  }
  if (down) {
    piece.v += piece.vHeight;
    piece.vHeight = -piece.vHeight;
  }
  return piece;
}

// `piece`, a top left corner, at each corner of the box.
void corners(MenuCanvas &canvas, const AtlasPiece &piece, const RoomArea &box) {
  for (uint32_t corner = 0; corner < 4; ++corner) {
    const bool right = corner % 2 != 0;
    const bool foot = corner >= 2;
    canvas.piece(turned(piece, right, foot), right ? box.x + box.width - piece.width : box.x,
                 foot ? box.y + box.height - piece.height : box.y, piece.width, piece.height);
  }
}

void whiteBox(MenuCanvas &canvas, const RoomArea &box) {
  const float round = kAtlasNoteBox.width;
  corners(canvas, kAtlasNoteBox, box);
  fill(canvas, box.x + round, box.y, box.width - 2.0F * round, box.height, kWhite);
  if (box.height > 2.0F * round) {
    fill(canvas, box.x, box.y + round, round, box.height - 2.0F * round, kWhite);
    fill(canvas, box.x + box.width - round, box.y + round, round, box.height - 2.0F * round,
         kWhite);
  }
}

struct BarPlace {
  float left;
  float width;
  // Its middle, from the row's.
  float down;
};

bool together(const nb::Window &one, const nb::Window &other) {
  return one.day == other.day && one.start < other.end && other.start < one.end;
}

// Bars at one time stand above and below the row's line in turn.
BarPlace barPlace(const nb::Bar *bars, uint32_t count, uint32_t at) {
  const nb::Window &window = bars[at].window;
  uint32_t before = 0;
  bool shared = false;
  for (uint32_t i = 0; i < count; ++i) {
    if (i != at && together(window, bars[i].window)) {
      shared = true;
      before += i < at ? 1 : 0;
    }
  }
  const float length = window.end > window.start ? minuteX(window.end - window.start) : 0.0F;
  return {dayLeft(window.day) + minuteX(window.start), length > kBarLeast ? length : kBarLeast,
          !shared           ? 0.0F
          : before % 2 == 0 ? -kBarApart
                            : kBarApart};
}

// What was got from the step, or a coin: gold once the step is over.
const AtlasPiece &markOf(uint32_t step) {
  if (nb::mark(step) != nb::Mark::Stamp) {
    return kAtlasNoteCoin;
  }
  const uint8_t reward = nb::stepReward(step);
  return reward == nb::kNoReward ? kAtlasNoteCoinDone
         : nb::isMask(reward)    ? kAtlasNoteMask
                                 : kAtlasNoteBow;
}

// Every step of the person's is done.
bool helped(uint32_t person) {
  constexpr uint32_t kStepsMost = 8;
  uint32_t steps[kStepsMost];
  const uint32_t count = nb::personSteps(person, steps, kStepsMost);
  for (uint32_t i = 0; i < count; ++i) {
    if (nb::mark(steps[i]) != nb::Mark::Stamp) {
      return false;
    }
  }
  return count > 0;
}

void drawDays(MenuCanvas &canvas) {
  for (uint32_t day = 0; day < nb::kDays; ++day) {
    const DayColours &colours = kDayColours[day];
    const float left = dayLeft(day);
    fill(canvas, left, kHeadTop + kHeadHeight, kDayWidth, kDaysFoot - kHeadTop - kHeadHeight,
         colours.lane);
    fill(canvas, left, kHeadTop, kDayWidth, kHeadHeight, colours.head);
    for (uint32_t line = 1; line <= kHourLines; ++line) {
      fill(canvas, left + kDayWidth * static_cast<float>(line) / (kHourLines + 1.0F),
           kHeadTop + kHeadHeight, 0.75F, kDaysFoot - kHeadTop - kHeadHeight, colours.hours);
    }
    const float middle = kHeadTop + kHeadHeight / 2.0F;
    canvas.text(texts.heads[day], kDayText[day], left + 3.0F, middle, Align::Left, kSmallText,
                Ink::White);
    drawMenuTime(canvas, kEvening, left + kDayWidth * 0.55F, middle, kEveningScale, true);
  }
}

void drawRow(MenuCanvas &canvas, const NotePageView &view, uint32_t row) {
  const uint32_t person = view.people[view.top + row];
  const bool picked = view.top + row == view.person;
  const float middle = rowMiddle(row);
  if (picked) {
    // There and back in 32 frames.
    const uint32_t beat = view.frame % 32;
    const float part = static_cast<float>(beat < 16 ? beat : 32 - beat) / 16.0F;
    const Tint &from = kLinePicked[0];
    const Tint &to = kLinePicked[1];
    fill(canvas, kLineLeft, middle - 1.0F, kDaysRight - kLineLeft, 2.0F,
         {from.red + (to.red - from.red) * part, from.green + (to.green - from.green) * part,
          from.blue + (to.blue - from.blue) * part});
  } else {
    fill(canvas, kLineLeft, middle - 0.4F, kDaysRight - kLineLeft, 0.8F, kLineGrey);
  }
  nb::Bar bars[nb::kBarsMost];
  const uint32_t count = nb::barsOf(person, bars);
  for (uint32_t i = 0; i < count; ++i) {
    const BarPlace place = barPlace(bars, count, i);
    const float top = middle + place.down - kBarHeight / 2.0F;
    fill(canvas, place.left - kBarRim, top - kBarRim, place.width + 2.0F * kBarRim,
         kBarHeight + 2.0F * kBarRim, kWhite);
    fill(canvas, place.left, top, place.width, kBarHeight,
         nb::shows(bars[i].step) == nb::Shows::Heard ? kBarHeard : kBarBlue);
  }
  for (uint32_t i = 0; i < count; ++i) {
    const BarPlace place = barPlace(bars, count, i);
    const AtlasPiece &mark = markOf(bars[i].step);
    const float left = place.left + (place.width - mark.width) / 2.0F;
    const float top = middle + place.down - mark.height / 2.0F;
    canvas.piece(mark, left, top);
    if (picked && static_cast<int32_t>(i) == view.bar) {
      corners(canvas, kAtlasNoteCorner,
              {left - kMarkCorner, top - kMarkCorner, mark.width + 2.0F * kMarkCorner,
               mark.height + 2.0F * kMarkCorner});
    }
  }
  if (helped(person)) {
    canvas.piece(kAtlasNoteSticker, kStickerX, middle - kAtlasNoteSticker.height / 2.0F);
  }
  const float size = picked ? kFacePicked : kFaceSize;
  canvas.face(nb::personFace(person), 0, nb::alarm().person == static_cast<int32_t>(person), kFaceX,
              middle, size);
}

void drawBox(MenuCanvas &canvas, const NotePageView &view) {
  whiteBox(canvas, kBox);
  const float middle = kBox.y + kBox.height / 2.0F;
  if (view.count == 0) {
    canvas.text(texts.empty, kMenuTextNotebookEmpty, kBox.x + kBox.width / 2.0F, middle,
                Align::Centre, kNameSize, Ink::Faded);
    return;
  }
  const uint32_t person = view.people[view.person];
  int32_t words = nb::kNoMessage;
  nb::Bar bars[nb::kBarsMost];
  if (view.bar >= 0 && static_cast<uint32_t>(view.bar) < nb::barsOf(person, bars)) {
    const uint32_t step = bars[view.bar].step;
    const uint8_t reward = nb::stepReward(step);
    if (reward != nb::kNoReward && nb::mark(step) == nb::Mark::Stamp) {
      canvas.item(reward, kBoxFaceX, middle, kBoxFaceSize, false);
    } else {
      constexpr float kLarge = 1.6F;
      const AtlasPiece &mark = markOf(step);
      canvas.piece(mark, kBoxFaceX - mark.width * kLarge / 2.0F,
                   middle - mark.height * kLarge / 2.0F, mark.width * kLarge, mark.height * kLarge);
    }
    float room = kBoxPlaceRight - kBoxTextLeft;
    if (const int32_t place = nb::stepPlace(step); place != nb::kNoMessage) {
      room -= canvas.text(texts.place, place, kBoxPlaceRight, kBoxNameMiddle, Align::Right,
                          kSmallText, Ink::LightBlue, room / 2.0F) +
              6.0F;
    }
    canvas.text(texts.name, nb::stepTitle(step), kBoxTextLeft, kBoxNameMiddle, Align::Left,
                kNameSize, Ink::Blue, room);
    words = nb::stepDescription(step);
  } else {
    canvas.face(nb::personFace(person), 0, false, kBoxFaceX, middle, kBoxFaceSize);
    canvas.text(texts.name, nb::personName(person), kBoxTextLeft, kBoxNameMiddle, Align::Left,
                kNameSize, Ink::Red, kBoxPlaceRight - kBoxTextLeft);
    words = nb::personDescription(person);
  }
  if (words != nb::kNoMessage) {
    canvas.text(texts.words, words, kBoxTextLeft, kBoxTextTop, Align::Left, kSmallText, Ink::Dark);
  }
}

void drawNow(MenuCanvas &canvas) {
  const uint32_t today = nb::today();
  whiteBox(canvas, kTag);
  const float middle = kTag.y + kTag.height / 2.0F;
  const uint32_t day = today >= 1 && today <= nb::kDays ? today - 1 : 0;
  canvas.text(texts.day, kDayText[day], kTagDayLeft, middle, Align::Left, kSmallText, Ink::Dark);
  drawMenuTime(canvas, (nb::nowMinutes() + nb::kDayStartMinutes) % nb::kDayMinutes, kTagTimeLeft,
               middle, 0.9F);
  if (today < 1 || today > nb::kDays) {
    return;
  }
  const float x = dayLeft(day) + minuteX(nb::nowMinutes());
  fill(canvas, x - 0.5F, kHeadTop, 1.0F, kDaysFoot - kHeadTop, kNowRed);
  canvas.piece(kAtlasNoteTime, x - kAtlasNoteTime.width / 2.0F,
               kHeadTop - kAtlasNoteTime.height + 2.0F);
}

} // namespace

void drawNotePage(MenuCanvas &canvas, const NotePageView &view) {
  const AtlasPiece &paper = kAtlasNotePaper;
  // Twice its size, which leaves room for what lies on it among the canvas's pictures.
  constexpr float kPaperTimes = 2.0F;
  for (float y = 0.0F; y < kTopHeight; y += paper.height * kPaperTimes) {
    for (float x = 0.0F; x < kTopWidth; x += paper.width * kPaperTimes) {
      const float across =
          kTopWidth - x < paper.width * kPaperTimes ? kTopWidth - x : paper.width * kPaperTimes;
      const float down =
          kTopHeight - y < paper.height * kPaperTimes ? kTopHeight - y : paper.height * kPaperTimes;
      AtlasPiece cut = paper;
      cut.uWidth *= across / (paper.width * kPaperTimes);
      cut.vHeight *= down / (paper.height * kPaperTimes);
      canvas.piece(cut, x, y, across, down);
    }
  }
  drawDays(canvas);
  drawNow(canvas);
  for (uint32_t row = 0; row < kNotePageRows && view.top + row < view.count; ++row) {
    drawRow(canvas, view, row);
  }
  if (view.count > 0 && view.bar == kOnFace) {
    const float side = kFacePicked + 2.0F * kFaceCorner;
    corners(canvas, kAtlasNoteCorner,
            {kFaceX - side / 2.0F, rowMiddle(view.person - view.top) - side / 2.0F, side, side});
  }
  if (view.top > 0) {
    canvas.piece(kAtlasNoteMore, kMoreX, kRowsTop + 2.0F);
  }
  if (view.top + kNotePageRows < view.count) {
    canvas.piece(turned(kAtlasNoteMore, false, true), kMoreX,
                 rowMiddle(kNotePageRows - 1) + kRowPitch / 2.0F - 10.0F);
  }
  drawBox(canvas, view);
}

bool notePageAt(const MenuPoint &at, const NotePageView &view, NotePagePlace &out) {
  if (at.y < kRowsTop || at.x < kFaceX - kFaceSize / 2.0F || at.x > kStickerX) {
    return false;
  }
  const auto row = static_cast<uint32_t>((at.y - kRowsTop) / kRowPitch);
  if (row >= kNotePageRows || view.top + row >= view.count) {
    return false;
  }
  out = {row, kOnFace};
  nb::Bar bars[nb::kBarsMost];
  const uint32_t count = nb::barsOf(view.people[view.top + row], bars);
  for (uint32_t i = 0; i < count; ++i) {
    const BarPlace place = barPlace(bars, count, i);
    // As wide as the mark on it at least.
    const float middle = place.left + place.width / 2.0F;
    const float half =
        place.width > kAtlasNoteCoin.width ? place.width / 2.0F : kAtlasNoteCoin.width / 2.0F;
    if (at.x < middle - half || at.x > middle + half) {
      continue;
    }
    const float down = at.y - rowMiddle(row) - place.down;
    out.bar = static_cast<int32_t>(i);
    if (down > -kAtlasNoteCoin.height / 2.0F && down < kAtlasNoteCoin.height / 2.0F) {
      return true;
    }
  }
  return true;
}

} // namespace z3dmods::mm3d
