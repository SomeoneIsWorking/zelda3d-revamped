#include "notebook_journal.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"
#include "ui_widget.hpp"

namespace z3dmods::mm3d {
namespace {

inline constexpr float kTitleBarHeight = 30.0F;

// A list row is 342 pixels wide; its plate drawn narrower pulls its right end in.
inline constexpr float kRowCentre = 212.0F;
inline constexpr float kRowHalfWidth = 171.0F;
inline constexpr float kNarrow = 0.8F;
inline constexpr float kEndIn = kRowHalfWidth * (1.0F - kNarrow);
inline constexpr float kNewLeft = -128.0F;
// The title's text (its group slides with the cursor) moved to the middle between the plate's
// left end and the seal.
inline constexpr float kTitleIn = -12.0F;

// The list's column: its arrows' left edge at the screen's, rows from under the title bar.
inline constexpr float kListScale = 0.62F;
inline constexpr float kArrowsLeft = 4.0F;
inline constexpr PageFrame kListFrame{2.0F - (kArrowsLeft + kEndIn) * kListScale,
                                      kTitleBarHeight + 3.0F - 32.0F * kListScale, kListScale};

// The page's column: the event's box (touch x 4 to 319) right of the list, the page's bottom at
// the screen's, where the game parks what it hides below it, with Return and Schedule; the steps'
// line raised to just under the title bar and the box under it.
inline constexpr float kBoxLeft = 4.0F;
inline constexpr float kBoxRight = 319.0F;
inline constexpr float kColumn = 200.0F;
inline constexpr float kPageScale = (kTopWidth - kColumn) / (kBoxRight - kBoxLeft);
inline constexpr PageFrame kPageFrame{kColumn - kBoxLeft * kPageScale,
                                      kTopHeight - kTopHeight * kPageScale, kPageScale};
inline constexpr float kStepsLine = 20.0F;
inline constexpr float kStepsUp = kPageFrame.y(kStepsLine) - kTitleBarHeight - 16.0F;
inline constexpr PageFrame kStepsFrame{kPageFrame.left, kPageFrame.top - kStepsUp, kPageScale};
inline constexpr float kBoxUp = 78.0F;

// Each column clipped to itself: the pages' parts slide past their edges.
inline constexpr TopRect kLeftColumn{0.0F, kTitleBarHeight, kColumn, kTopHeight};
inline constexpr TopRect kRightColumn{kColumn, kTitleBarHeight, kTopWidth, kTopHeight};

inline constexpr Arrangement kEvents{
    kListFrame, kPageFrame, kStepsFrame, true, true, true, {kLeftColumn, kRightColumn}, 2};

// Schedule: the days' table in the left column from under the title bar, down to its time
// labels, under which it parks its rows; the person's page in the right one from there too, its
// box let down and its buttons to the screen's bottom.
inline constexpr float kTableScale = 0.5F;
inline constexpr PageFrame kTableFrame{0.0F, kTitleBarHeight + 3.0F - kTitleBarHeight * kTableScale,
                                       kTableScale};
inline constexpr TopRect kTableColumn{0.0F, kTitleBarHeight, kColumn, kTableFrame.y(kTopHeight)};
inline constexpr PageFrame kPersonFrame{kPageFrame.left, kTitleBarHeight + 2.0F, kPageScale};
inline constexpr float kPersonBoxDown = 25.0F;
inline constexpr float kButtonsDown = (kTopHeight - 2.0F - kPersonFrame.y(kTopHeight)) / kPageScale;
inline constexpr Arrangement kSchedule{
    kTableFrame, kPersonFrame, kPersonFrame, true, true, true, {kTableColumn, kRightColumn}, 2};

// The list's parts beside the rows follow the rows' ends in.
inline constexpr Nudge kList[] = {
    {"direct_up", kEndIn, 0.0F, 1.0F},
    {"direct_down", kEndIn, 0.0F, 1.0F},
    {"slide_pad_g", kEndIn, 0.0F, 1.0F},
    {"scroll_bar_l", -kEndIn, 0.0F, 1.0F},
};

// An event's row: its plate narrower, the person's seal and the category's colour at its right
// end, the title in the middle and NEW at its left end. A heading row's plate.
inline constexpr Nudge kRow[] = {
    {"quest_plate_default", 0.0F, 0.0F, kNarrow},
    {"quest_plate_selected", 0.0F, 0.0F, kNarrow},
    {"char_seal_pane", -kEndIn, 0.0F, 1.0F},
    {"category_color_sheet_g", 0.0F, 0.0F, kNarrow},
    {"e_quest_title_pane", kTitleIn, 0.0F, 1.0F},
    {"e_quest_num_g", kTitleIn, 0.0F, 1.0F},
    {"e_quest_num_next_g", kTitleIn, 0.0F, 1.0F},
    {"e_quest_num_effect_g", kTitleIn, 0.0F, 1.0F},
    {"text_new", -kNewLeft * (1.0F - kNarrow), 0.0F, 1.0F},
    {"text_new_effect", -kNewLeft * (1.0F - kNarrow), 0.0F, 1.0F},
    {"category_plate_g", 0.0F, 0.0F, kNarrow},
};

inline constexpr Nudge kCursor[] = {{"all", 0.0F, 0.0F, kNarrow}};

inline constexpr Nudge kPage[] = {
    {"line_base_g", 0.0F, -kStepsUp / kPageScale, 1.0F},
    {"quest_list_detail", 0.0F, -kBoxUp, 1.0F},
    {"event_item_g", 0.0F, -kBoxUp, 1.0F},
    {"attention_effect_g", 0.0F, -kBoxUp, 1.0F},
    {"touch_rect_window00_l", 0.0F, -kBoxUp, 1.0F},
};

inline constexpr Nudge kPerson[] = {
    {"sche_quest_detail", 0.0F, kPersonBoxDown, 1.0F},
    {"touch_rect_window00_l", 0.0F, kPersonBoxDown, 1.0F},
    {"under_tub_g", 0.0F, kButtonsDown, 1.0F},
};

// The list's row places; each holds its row's own layout.
inline constexpr const char *kRowPlaces[] = {
    "null_plate00", "null_plate01", "null_plate02", "null_plate03", "null_plate04",
    "null_plate05", "null_plate06", "null_plate07", "null_plate08",
};

template <size_t N> inline constexpr size_t count(const Nudge (&)[N]) {
  return N;
}

// The rows' span across the list's column, narrowed.
inline constexpr float kRowsLeft = kListFrame.x(kRowCentre - kRowHalfWidth * kNarrow);
inline constexpr float kRowsRight = kListFrame.x(kRowCentre + kRowHalfWidth * kNarrow);

using ListShowFn = void (*)(void *screen, void *context, uint32_t parts, const char *animation);

} // namespace

const Arrangement &Journal::arrange(const uint8_t *screen, uint8_t view) {
  if (count_ == 0) {
    find(screen);
  }
  events_ = view == kScheduleViewEvents;
  void *pending = nullptr;
  bool moved = false;
  for (size_t i = 0; i < count_; ++i) {
    Target &target = targets_[i];
    if (target.layout != pending) {
      calcIf(pending, moved);
      pending = target.layout;
      moved = false;
    }
    moved = (target.events == events_ ? place(target) : putBack(target)) || moved;
  }
  calcIf(pending, moved);
  return events_ ? kEvents : kSchedule;
}

void Journal::restore() {
  for (size_t i = 0; i < count_; ++i) {
    putBack(targets_[i]);
  }
}

void Journal::readTouch(void *status) {
  if (guest::read<uint8_t>(status, kTouchStatusTouched) == 0) {
    held_ = false;
    return;
  }
  const bool pressed = !held_;
  held_ = true;
  const auto x = static_cast<float>(guest::read<uint16_t>(status, kTouchStatusX));
  const auto y = static_cast<float>(guest::read<uint16_t>(status, kTouchStatusY));
  if (!events_ || x < kRowsLeft || x > kRowsRight || y < kTitleBarHeight) {
    return;
  }
  guest::write<uint8_t>(status, kTouchStatusTouched, 0);
  if (pressed) {
    clicked_ = true;
    clickY_ = y;
  }
}

void Journal::takeClick(uint8_t *screen, void *context, const uint8_t *play) {
  if (!clicked_) {
    return;
  }
  clicked_ = false;
  if (!events_ || play == nullptr) {
    return;
  }
  const float rowY = (clickY_ - kListFrame.top) / kListFrame.scale;
  const auto place = static_cast<int32_t>((rowY - static_cast<float>(kScheduleListRowTop)) /
                                              static_cast<float>(kScheduleListRowPitch) +
                                          0.5F);
  const int32_t item = guest::read<int8_t>(screen, kScheduleListTop) + place;
  if (item < 1 || item >= guest::read<uint8_t>(screen, kScheduleListCount)) {
    return;
  }
  const auto flags = guest::read<uint16_t>(guest::read<uintptr_t>(screen, kScheduleListItems) +
                                           static_cast<uint32_t>(item) * sizeof(uint16_t));
  if ((flags & kScheduleItemEvent) == 0) {
    return;
  }
  if (item == guest::read<int8_t>(screen, kScheduleListIndex)) {
    // A pressed through the next pad update, as the ocarina's notes are (decomp docs/ocarina.md).
    auto *injected = reinterpret_cast<volatile uint32_t *>(kPadInjected);
    *injected = *injected | kButtonA;
    return;
  }
  guest::write<int8_t>(screen, kScheduleListIndex, static_cast<int8_t>(item));
  guest::function<ListShowFn>(kScheduleScreenListShow)(screen, context, kScheduleListShowAll,
                                                       nullptr);
}

// The layouts' widgets the nudges name, with their places; the layouts live as long as the game.
void Journal::find(const uint8_t *screen) {
  if (void *list = guest::read<void *>(screen, kScheduleList)) {
    for (const char *place : kRowPlaces) {
      if (const uint8_t *row = ui::child(ui::find(list, place), 0)) {
        add(guest::read<void *>(row, kUiWidgetLayout), kRow, count(kRow), true);
      }
    }
    add(list, kList, count(kList), true);
  }
  add(guest::read<void *>(screen, kScheduleListCursor), kCursor, count(kCursor), true);
  add(guest::read<void *>(screen, kScheduleEntryPage), kPage, count(kPage), true);
  add(guest::read<void *>(screen, kScheduleTouchA), kPerson, count(kPerson), false);
}

void Journal::add(void *layout, const Nudge *nudges, size_t count, bool events) {
  if (layout == nullptr) {
    return;
  }
  for (size_t i = 0; i < count && count_ < kCapacity; ++i) {
    if (uint8_t *widget = ui::find(layout, nudges[i].name)) {
      targets_[count_++] = {widget,
                            layout,
                            &nudges[i],
                            guest::read<float>(widget, kUiWidgetTranslate),
                            guest::read<float>(widget, kUiWidgetTranslate + sizeof(float)),
                            guest::read<float>(widget, kUiWidgetScale),
                            events,
                            false};
    }
  }
}

bool Journal::place(Target &target) {
  target.placed = true;
  const Nudge &nudge = *target.nudge;
  const bool movedX = ui::moveX(target.widget, target.x + nudge.dx);
  const bool movedY = ui::moveY(target.widget, target.y + nudge.dy);
  const bool scaled = ui::scaleX(target.widget, target.scaleX * nudge.scaleX);
  return movedX || movedY || scaled;
}

bool Journal::putBack(Target &target) {
  if (!target.placed) {
    return false;
  }
  target.placed = false;
  const bool movedX = ui::moveX(target.widget, target.x);
  const bool movedY = ui::moveY(target.widget, target.y);
  const bool scaled = ui::scaleX(target.widget, target.scaleX);
  return movedX || movedY || scaled;
}

// A layout whose widgets moved worked out again, so it draws them there this frame.
void Journal::calcIf(void *layout, bool moved) {
  if (layout != nullptr && moved) {
    ui::calc(layout, 0.0F);
  }
}

} // namespace z3dmods::mm3d
