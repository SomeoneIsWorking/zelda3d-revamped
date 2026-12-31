// The Notebook tab. Events: the game's own list (its headings and events in its order) as rows of
// the step's face, the event's title and its steps as dots, and right of the rule the event: the
// face large, the title, the person, the step's description, the steps as a checklist, and the
// step's next time and place. Schedule: a row per person the game's table lists, the three days
// as lanes with each known step's bars, the clock's line, and the cursor's bar in a strip below.
#include "notebook_menu.hpp"

#include "../common/guest.hpp"
#include "menu_pointer.hpp"
#include "menu_text.hpp"
#include "notebook_data.hpp"
#include "notebook_page.hpp"
#include "pause_menu.hpp"
#include "symbols.hpp"

namespace z3dmods::mm3d {
namespace {

namespace nb = notebook;

enum class View : uint8_t { Events, Schedule };

// Events: the list's rows at the left.
inline constexpr uint32_t kListRows = 12;
inline constexpr float kListTop = 34.0F;
inline constexpr float kRowPitch = 14.0F;
inline constexpr float kRowLeft = 10.0F;
inline constexpr float kRowFaceX = 22.0F;
inline constexpr float kRowFaceSize = 12.0F;
inline constexpr float kRowTitleLeft = 32.0F;
inline constexpr float kRowTextSize = 9.0F;
inline constexpr float kHeadingLeft = 14.0F;
inline constexpr float kHeadingSize = 8.0F;
inline constexpr float kDotsRight = 220.0F;
inline constexpr float kDotPitch = 8.0F;
// The rule, and the event right of it.
inline constexpr float kRuleX = 228.0F;
inline constexpr float kRuleTop = 34.0F;
inline constexpr float kRuleHeight = 180.0F;
inline constexpr float kDetailLeft = 236.0F;
inline constexpr float kPortraitX = 250.0F;
inline constexpr float kPortraitY = 50.0F;
inline constexpr float kPortraitSize = 26.0F;
inline constexpr float kTitleLeft = 268.0F;
inline constexpr float kTitleMiddle = 44.0F;
inline constexpr float kTitleSize = 11.0F;
inline constexpr float kPersonMiddle = 57.0F;
inline constexpr float kSmallSize = 8.0F;
inline constexpr float kDescriptionTop = 68.0F;
inline constexpr float kStepsLabelMiddle = 116.0F;
inline constexpr float kStepsLabelSize = 7.0F;
inline constexpr float kStepsTop = 122.0F;
inline constexpr float kStepPitch = 11.0F;
inline constexpr float kStepTitleLeft = 246.0F;
inline constexpr uint32_t kStepsMost = 8;
inline constexpr float kWindowGap = 6.0F;
inline constexpr float kTimesLeft = 276.0F;
// A window's times: the clock's digits small, a dash between.
inline constexpr float kTimeScale = 0.7F;
inline constexpr float kDashGap = 3.0F;
inline constexpr float kDashWidth = 5.0F;

// Schedule: the day heads, a row per person, the strip.
inline constexpr uint32_t kTableRows = 8;
inline constexpr float kHeadTop = 33.0F;
inline constexpr float kTableTop = 48.0F;
inline constexpr float kTablePitch = 17.0F;
inline constexpr float kLaneHeight = 14.0F;
inline constexpr float kDaysLeft = 122.0F;
inline constexpr float kDayWidth = 87.0F;
inline constexpr float kDayGap = 3.0F;
inline constexpr float kTableRight = kDaysLeft + kDayWidth * 3.0F + kDayGap * 2.0F;
inline constexpr float kNameFaceX = 18.0F;
inline constexpr float kNameLeft = 27.0F;
inline constexpr float kBarMinWidth = 3.0F;
inline constexpr float kBarCursorGrow = 2.0F;
inline constexpr float kNowWidth = 1.0F;
inline constexpr float kStripTop = 190.0F;
inline constexpr float kStripHeight = 16.0F;
inline constexpr float kStripNameLeft = 16.0F;
inline constexpr float kStripDayLeft = 96.0F;
inline constexpr float kStripTimesLeft = 136.0F;
inline constexpr float kStripPlaceLeft = 208.0F;

inline constexpr int32_t kDayText[nb::kDays] = {kMenuTextDayOne, kMenuTextDayTwo,
                                                kMenuTextFinalDay};

struct EventTexts {
  MenuText rows[kListRows];
  MenuText title;
  MenuText person;
  MenuText description{TextRoom::Paragraph};
  MenuText stepsLabel;
  MenuText steps[kStepsMost];
  MenuText day;
  MenuText place;
};
struct ScheduleTexts {
  MenuText heads[nb::kDays];
  MenuText names[kTableRows];
  MenuText name;
  MenuText day;
  MenuText place;
};
constinit EventTexts eventTexts;
constinit ScheduleTexts scheduleTexts;

// What A does in Events: the alarm the event's next window would set, and whether it is set.
struct AlarmChoice {
  bool possible;
  bool set;
  nb::Alarm alarm;
};

float dayLeft(uint32_t day) {
  return kDaysLeft + (kDayWidth + kDayGap) * static_cast<float>(day);
}

float minuteX(uint32_t minutes) {
  return kDayWidth * static_cast<float>(minutes) / static_cast<float>(nb::kDayMinutes);
}

// A window's bar across its lane, never thinner than kBarMinWidth.
float barWidth(const nb::Window &window) {
  const float length = window.end > window.start ? minuteX(window.end - window.start) : 0.0F;
  return length > kBarMinWidth ? length : kBarMinWidth;
}

uint32_t clockMinutes(uint32_t fromDayStart) {
  return (fromDayStart + nb::kDayStartMinutes) % nb::kDayMinutes;
}

const AtlasPiece &dot(nb::Mark mark) {
  switch (mark) {
  case nb::Mark::Stamp:
    return kAtlasDotStamp;
  case nb::Mark::Failure:
    return kAtlasDotFailed;
  default:
    return kAtlasDotOff;
  }
}

// The step's window still to come or under way, else its first; false when it has none. `ahead`
// when it has not started.
bool nextWindow(uint32_t step, nb::Window &out, bool &ahead) {
  nb::Window windows[nb::kDays];
  const uint32_t count = nb::windows(step, windows);
  if (count == 0) {
    return false;
  }
  const uint32_t today = nb::today();
  const uint32_t now = nb::nowMinutes();
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t day = windows[i].day + 1;
    if (today == 0 || day > today || (day == today && windows[i].end > now)) {
      out = windows[i];
      ahead = today == 0 || day > today || windows[i].start > now;
      return true;
    }
  }
  out = windows[0];
  ahead = false;
  return true;
}

// "Day 1  14:10 – 16:00": the day from dayLeft, the times from timesLeft.
void drawWindow(MenuCanvas &canvas, MenuText &day, const nb::Window &window, float dayLeft,
                float timesLeft, float middle) {
  canvas.text(day, kDayText[window.day], dayLeft, middle, Align::Left, kSmallSize, Ink::Dark);
  float x = drawMenuTime(canvas, clockMinutes(window.start), timesLeft, middle, kTimeScale);
  canvas.piece(kAtlasRule, x + kDashGap, middle, kDashWidth, 1.0F);
  drawMenuTime(canvas, clockMinutes(window.end), x + kDashGap * 2.0F + kDashWidth, middle,
               kTimeScale);
}

class NotebookMenu {
public:
  void update(const uint8_t *screen, uint8_t *play) {
    const auto frame = guest::read<uint32_t>(play, kPlayFrames);
    if (frame - frame_ > 1) {
      view_ = roomMenus() ? View::Schedule : View::Events;
      item_ = -1;
      person_ = 0;
      bar_ = 0;
      mark_ = kOnFace;
    }
    frame_ = frame;
    if (gamePrompt(screen)) {
      return;
    }
    // buttonsPressed2 repeats while a button is held, which only the cursor follows.
    constexpr uint32_t kMoves = kPadMenuUp | kPadMenuDown | kPadMenuLeft | kPadMenuRight;
    const uint32_t pressed = guest::read<uint32_t>(play, kPlayInputPressed) |
                             (guest::read<uint32_t>(play, kPlayInputPressed2) & kMoves);
    MenuPoint at{};
    if (menuPress(at)) {
      takeMenuPress();
      if (view_ == View::Events) {
        clickEvents(screen, at);
      } else if (roomMenus()) {
        clickPage(at);
      } else {
        clickSchedule(at);
      }
    }
    if ((pressed & (kButtonX | kButtonY)) != 0) {
      view_ = view_ == View::Events ? View::Schedule : View::Events;
    } else if (view_ == View::Events) {
      updateEvents(screen, pressed);
    } else if (roomMenus()) {
      updatePage(pressed);
    } else {
      updateSchedule(screen, pressed);
    }
    // The notebook sees B alone, which closes it from its list.
    const uint32_t fields[] = {kPlayInputPressed, kPlayInputPressed2};
    for (const uint32_t field : fields) {
      guest::write(play, field, guest::read<uint32_t>(play, field) & kButtonB);
    }
  }

  void draw(void *manager, const uint8_t *screen) {
    if (roomMenus() && view_ == View::Schedule) {
      MenuCanvas &canvas = drawPage(manager);
      if (gamePrompt(screen)) {
        canvas.layout(guest::read<void *>(screen, kSchedulePromptLayout));
      }
      return;
    }
    MenuPrompt prompts[kMenuPromptsMost];
    size_t count = 0;
    if (view_ == View::Events) {
      settle(screen);
      const AlarmChoice choice = alarmChoice(screen);
      if (choice.possible) {
        prompts[count++] = {kMenuTextButtonA, choice.set ? kMenuTextClearAlarm : kMenuTextSetAlarm,
                            kButtonA};
      }
      prompts[count++] = {kMenuTextButtonX, kMenuTextNotebookSchedule, kButtonX};
    } else {
      if (barEvent(screen) >= 0) {
        prompts[count++] = {kMenuTextButtonA, kMenuTextEventDetails, kButtonA};
      }
      prompts[count++] = {kMenuTextButtonX, kMenuTextNotebookEvents, kButtonX};
    }
    prompts[count++] = kMenuClose;
    MenuCanvas &canvas = beginMenu(manager, MenuTab::Notebook, 0, prompts, count);
    if (view_ == View::Events) {
      drawEvents(canvas, screen);
    } else {
      drawSchedule(canvas);
    }
    if (gamePrompt(screen)) {
      canvas.layout(guest::read<void *>(screen, kSchedulePromptLayout));
    }
  }

private:
  // The N64 game's page as it stands, its cursor on a person the table lists; `people` holds them.
  NotePageView page(uint32_t *people) {
    const uint32_t count = nb::listedPeople(people);
    if (person_ >= count) {
      person_ = count == 0 ? 0 : count - 1;
      mark_ = kOnFace;
    }
    if (person_ < tableTop_) {
      tableTop_ = person_;
    } else if (person_ >= tableTop_ + kNotePageRows) {
      tableTop_ = person_ - kNotePageRows + 1;
    }
    return {people, count, tableTop_, person_, mark_, frame_};
  }

  void updatePage(uint32_t pressed) {
    uint32_t people[kSchedulePersonCount];
    const NotePageView at = page(people);
    if (at.count == 0) {
      return;
    }
    if ((pressed & kPadMenuUp) != 0 && person_ > 0) {
      --person_;
      mark_ = kOnFace;
    } else if ((pressed & kPadMenuDown) != 0 && person_ + 1 < at.count) {
      ++person_;
      mark_ = kOnFace;
    }
    nb::Bar bars[nb::kBarsMost];
    const auto barCount = static_cast<int32_t>(nb::barsOf(people[person_], bars));
    if ((pressed & kPadMenuLeft) != 0 && mark_ > kOnFace) {
      --mark_;
    } else if ((pressed & kPadMenuRight) != 0 && mark_ + 1 < barCount) {
      ++mark_;
    }
    if ((pressed & kButtonA) != 0) {
      turnAlarm(pageAlarm(people));
    }
  }

  void clickPage(const MenuPoint &at) {
    uint32_t people[kSchedulePersonCount];
    NotePagePlace place{};
    if (notePageAt(at, page(people), place)) {
      person_ = tableTop_ + place.row;
      mark_ = place.bar;
    }
  }

  // The alarm for the mark under the cursor, while its time is ahead.
  AlarmChoice pageAlarm(const uint32_t *people) const {
    nb::Bar bars[nb::kBarsMost];
    if (mark_ < 0 || static_cast<uint32_t>(mark_) >= nb::barsOf(people[person_], bars)) {
      return {false, false, {}};
    }
    const nb::Window &window = bars[mark_].window;
    const uint32_t today = nb::today();
    if (window.day + 1 < today || (window.day + 1 == today && window.start <= nb::nowMinutes())) {
      return {false, false, {}};
    }
    return alarmFor(static_cast<int32_t>(people[person_]), window);
  }

  MenuCanvas &drawPage(void *manager) {
    uint32_t people[kSchedulePersonCount];
    const NotePageView view = page(people);
    MenuCanvas &canvas = beginSheet(manager);
    drawNotePage(canvas, view);
    MenuPrompt prompts[kMenuPromptsMost];
    size_t count = 0;
    const AlarmChoice choice = view.count == 0 ? AlarmChoice{false, false, {}} : pageAlarm(people);
    if (choice.possible) {
      prompts[count++] = {kMenuTextButtonA, choice.set ? kMenuTextClearAlarm : kMenuTextSetAlarm,
                          kButtonA};
    }
    prompts[count++] = {kMenuTextButtonX, kMenuTextNotebookEvents, kButtonX};
    prompts[count++] = kMenuClose;
    drawSheetPrompts(prompts, count);
    return canvas;
  }

  static AlarmChoice alarmFor(int32_t person, const nb::Window &window) {
    const nb::Alarm alarm = nb::alarmAt(person, window);
    const nb::Alarm now = nb::alarm();
    return {true, now.person == alarm.person && now.day == alarm.day && now.time == alarm.time,
            alarm};
  }

  static void turnAlarm(const AlarmChoice &choice) {
    if (choice.possible && choice.set) {
      nb::clearAlarm();
    } else if (choice.possible) {
      nb::setAlarm(choice.alarm);
    }
  }

  // The notebook's own message (a new entry, a stamp) waits for its buttons.
  static bool gamePrompt(const uint8_t *screen) {
    return guest::read<int32_t>(screen, kSchedulePrompt) != kSchedulePromptNone;
  }

  static bool isEvent(const uint8_t *screen, int32_t item) {
    return item >= 0 && static_cast<uint32_t>(item) < nb::listCount(screen) &&
           nb::listItem(screen, static_cast<uint32_t>(item)).kind != nb::ItemKind::Heading;
  }

  // The cursor on an event of the list as it is now, and the rows scrolled to show it with its
  // heading.
  void settle(const uint8_t *screen) {
    const auto count = static_cast<int32_t>(nb::listCount(screen));
    if (!isEvent(screen, item_)) {
      item_ = -1;
      for (int32_t i = 0; i < count && item_ < 0; ++i) {
        if (isEvent(screen, i)) {
          item_ = i;
        }
      }
    }
    if (item_ < 0) {
      listTop_ = 0;
      return;
    }
    int32_t first = item_;
    if (item_ > 0 && !isEvent(screen, item_ - 1)) {
      first = item_ - 1;
    }
    if (first < listTop_) {
      listTop_ = first;
    } else if (item_ >= listTop_ + static_cast<int32_t>(kListRows)) {
      listTop_ = item_ - static_cast<int32_t>(kListRows) + 1;
    }
  }

  void updateEvents(const uint8_t *screen, uint32_t pressed) {
    settle(screen);
    if (item_ < 0) {
      return;
    }
    const int32_t step = (pressed & kPadMenuUp) != 0 ? -1 : (pressed & kPadMenuDown) != 0 ? 1 : 0;
    if (step != 0) {
      for (int32_t i = item_ + step; i >= 0 && i < static_cast<int32_t>(nb::listCount(screen));
           i += step) {
        if (isEvent(screen, i)) {
          item_ = i;
          break;
        }
      }
      settle(screen);
    }
    if ((pressed & kButtonA) != 0) {
      turnAlarm(alarmChoice(screen));
    }
  }

  // A click on a row of the list puts the cursor on its event.
  void clickEvents(const uint8_t *screen, const MenuPoint &at) {
    if (at.x < kRowLeft || at.x >= kRuleX || at.y < kListTop) {
      return;
    }
    const auto row = static_cast<int32_t>((at.y - kListTop) / kRowPitch);
    if (row < static_cast<int32_t>(kListRows) && isEvent(screen, listTop_ + row)) {
      item_ = listTop_ + row;
    }
  }

  // A click on a person's row puts the cursor on them, and on the bar under it if there is one.
  void clickSchedule(const MenuPoint &at) {
    const float top = kTableTop - 1.0F;
    if (at.x < kRowLeft || at.x >= kTableRight || at.y < top) {
      return;
    }
    const auto row = static_cast<uint32_t>((at.y - top) / kTablePitch);
    uint32_t people[kSchedulePersonCount];
    const uint32_t count = nb::listedPeople(people);
    if (row >= kTableRows || tableTop_ + row >= count) {
      return;
    }
    if (person_ != tableTop_ + row) {
      person_ = tableTop_ + row;
      bar_ = 0;
    }
    nb::Bar bars[nb::kBarsMost];
    const uint32_t barCount = nb::barsOf(people[person_], bars);
    for (uint32_t i = 0; i < barCount; ++i) {
      const float left = dayLeft(bars[i].window.day) + minuteX(bars[i].window.start);
      const float end = left + barWidth(bars[i].window);
      if (at.x >= left - kBarCursorGrow && at.x < end + kBarCursorGrow) {
        bar_ = i;
      }
    }
  }

  // The alarm for the described step's person at the start of its next window, while it is ahead.
  [[nodiscard]] AlarmChoice alarmChoice(const uint8_t *screen) const {
    if (item_ < 0) {
      return {false, false, {}};
    }
    const auto index = static_cast<uint32_t>(item_);
    const auto event = static_cast<uint32_t>(nb::listItem(screen, index).value);
    const uint32_t step = described(event, nb::shownStep(screen, index));
    const int32_t person = nb::stepPerson(step);
    nb::Window window{};
    bool ahead = false;
    if (person < 0 || nb::shows(step) == nb::Shows::Unknown || !nextWindow(step, window, ahead) ||
        !ahead) {
      return {false, false, {}};
    }
    return alarmFor(person, window);
  }

  void updateSchedule(const uint8_t *screen, uint32_t pressed) {
    uint32_t people[kSchedulePersonCount];
    const uint32_t count = nb::listedPeople(people);
    if (count == 0) {
      return;
    }
    if ((pressed & kPadMenuUp) != 0 && person_ > 0) {
      --person_;
      bar_ = 0;
    } else if ((pressed & kPadMenuDown) != 0 && person_ + 1 < count) {
      ++person_;
      bar_ = 0;
    }
    nb::Bar bars[nb::kBarsMost];
    const uint32_t barCount = nb::barsOf(people[person_], bars);
    if ((pressed & kPadMenuLeft) != 0 && bar_ > 0) {
      --bar_;
    } else if ((pressed & kPadMenuRight) != 0 && bar_ + 1 < barCount) {
      ++bar_;
    }
    if ((pressed & kButtonA) != 0) {
      const int32_t item = barEvent(screen);
      if (item >= 0) {
        item_ = item;
        view_ = View::Events;
      }
    }
  }

  // The list's item of the cursor bar's event, or -1.
  [[nodiscard]] int32_t barEvent(const uint8_t *screen) const {
    nb::Bar bar{};
    if (!cursorBar(bar)) {
      return -1;
    }
    const int32_t event = nb::stepEvent(bar.step);
    for (uint32_t i = 0; event >= 0 && i < nb::listCount(screen); ++i) {
      const nb::Item item = nb::listItem(screen, i);
      if (item.kind != nb::ItemKind::Heading && item.value == event) {
        return static_cast<int32_t>(i);
      }
    }
    return -1;
  }

  [[nodiscard]] bool cursorBar(nb::Bar &out) const {
    uint32_t people[kSchedulePersonCount];
    const uint32_t count = nb::listedPeople(people);
    if (person_ >= count) {
      return false;
    }
    nb::Bar bars[nb::kBarsMost];
    const uint32_t barCount = nb::barsOf(people[person_], bars);
    if (barCount == 0) {
      return false;
    }
    out = bars[bar_ < barCount ? bar_ : barCount - 1];
    return true;
  }

  void drawEvents(MenuCanvas &canvas, const uint8_t *screen) const {
    const uint32_t count = nb::listCount(screen);
    for (uint32_t row = 0; row < kListRows; ++row) {
      const uint32_t index = static_cast<uint32_t>(listTop_) + row;
      if (index >= count) {
        break;
      }
      const float top = kListTop + kRowPitch * static_cast<float>(row);
      const float middle = top + kAtlasRowOn.height / 2.0F;
      const nb::Item item = nb::listItem(screen, index);
      MenuText &text = eventTexts.rows[row];
      if (item.kind == nb::ItemKind::Heading) {
        canvas.text(text, item.value, kHeadingLeft, middle, Align::Left, kHeadingSize, Ink::Faded);
        continue;
      }
      if (static_cast<int32_t>(index) == item_) {
        canvas.piece(kAtlasRowOn, kRowLeft, top);
      }
      const auto event = static_cast<uint32_t>(item.value);
      canvas.face(nb::face(nb::shownStep(screen, index)), 0, false, kRowFaceX, middle,
                  kRowFaceSize);
      canvas.text(text, kMenuTextEventTitle + item.value, kRowTitleLeft, middle, Align::Left,
                  kRowTextSize, item.kind == nb::ItemKind::Done ? Ink::Faded : Ink::Dark);
      const uint32_t steps = nb::stepCount(event);
      for (uint32_t i = 0; i < steps; ++i) {
        canvas.piece(dot(nb::mark(nb::step(event, i))),
                     kDotsRight - kDotPitch * static_cast<float>(steps - i),
                     middle - kAtlasDotOff.height / 2.0F);
      }
    }
    canvas.piece(kAtlasRule, kRuleX, kRuleTop, 1.0F, kRuleHeight);
    if (item_ < 0) {
      canvas.text(eventTexts.rows[0], kMenuTextNotebookEmpty, kHeadingLeft,
                  kListTop + kAtlasRowOn.height / 2.0F, Align::Left, kRowTextSize, Ink::Faded);
    }
    if (item_ >= 0) {
      drawEvent(canvas, screen);
    }
  }

  // The alarm is set for the person, as the game's table marks it.
  static bool alarmed(int32_t person) {
    return person >= 0 && nb::alarm().person == person;
  }

  // The step the detail tells of: the list's shown step, or while that is unknown the event's
  // latest step the player knows something of.
  static uint32_t described(uint32_t event, uint32_t shown) {
    for (uint32_t i = nb::stepCount(event); nb::shows(shown) == nb::Shows::Unknown && i > 0; --i) {
      if (nb::shows(nb::step(event, i - 1)) != nb::Shows::Unknown) {
        shown = nb::step(event, i - 1);
      }
    }
    return shown;
  }

  void drawEvent(MenuCanvas &canvas, const uint8_t *screen) const {
    const auto index = static_cast<uint32_t>(item_);
    const auto event = static_cast<uint32_t>(nb::listItem(screen, index).value);
    const uint32_t shown = described(event, nb::shownStep(screen, index));
    canvas.face(nb::face(shown), 0, alarmed(nb::stepPerson(shown)), kPortraitX, kPortraitY,
                kPortraitSize);
    canvas.text(eventTexts.title, kMenuTextEventTitle + static_cast<int32_t>(event), kTitleLeft,
                kTitleMiddle, Align::Left, kTitleSize, Ink::Dark);
    const int32_t person = nb::stepPerson(shown);
    if (person >= 0 && nb::shows(shown) != nb::Shows::Unknown) {
      canvas.text(eventTexts.person, nb::personName(static_cast<uint32_t>(person)), kTitleLeft,
                  kPersonMiddle, Align::Left, kSmallSize, Ink::Faded);
    }
    if (const int32_t description = nb::stepDescription(shown); description != nb::kNoMessage) {
      canvas.text(eventTexts.description, description, kDetailLeft, kDescriptionTop, Align::Left,
                  kSmallSize, Ink::Dark);
    }
    canvas.text(eventTexts.stepsLabel, kMenuTextNotebookSteps, kDetailLeft, kStepsLabelMiddle,
                Align::Left, kStepsLabelSize, Ink::Faded);
    const uint32_t steps = nb::stepCount(event) < kStepsMost ? nb::stepCount(event) : kStepsMost;
    float middle = kStepsTop;
    for (uint32_t i = 0; i < steps; ++i) {
      const uint32_t step = nb::step(event, i);
      middle = kStepsTop + kStepPitch * (static_cast<float>(i) + 0.5F);
      canvas.piece(dot(nb::mark(step)), kDetailLeft + 1.0F, middle - kAtlasDotOff.height / 2.0F);
      canvas.text(eventTexts.steps[i], nb::stepTitle(step), kStepTitleLeft, middle, Align::Left,
                  kSmallSize, nb::shows(step) == nb::Shows::Unknown ? Ink::Faded : Ink::Dark);
    }
    nb::Window window{};
    bool ahead = false;
    if (nb::shows(shown) == nb::Shows::Unknown || !nextWindow(shown, window, ahead)) {
      return;
    }
    middle += kStepPitch / 2.0F + kWindowGap;
    drawWindow(canvas, eventTexts.day, window, kDetailLeft, kTimesLeft, middle);
    if (const int32_t place = nb::stepPlace(shown); place != nb::kNoMessage) {
      canvas.text(eventTexts.place, place, kDetailLeft, middle + kStepPitch, Align::Left,
                  kSmallSize, Ink::Faded);
    }
  }

  void drawSchedule(MenuCanvas &canvas) {
    for (uint32_t day = 0; day < nb::kDays; ++day) {
      canvas.piece(kAtlasDayHeads[day], dayLeft(day), kHeadTop, kDayWidth,
                   kAtlasDayHeads[day].height);
      canvas.text(scheduleTexts.heads[day], kDayText[day], dayLeft(day) + kDayWidth / 2.0F,
                  kHeadTop + kAtlasDayHeads[day].height / 2.0F, Align::Centre, kSmallSize,
                  Ink::Paper);
    }
    uint32_t people[kSchedulePersonCount];
    const uint32_t count = nb::listedPeople(people);
    if (person_ >= count) {
      person_ = count == 0 ? 0 : count - 1;
    }
    if (person_ < tableTop_) {
      tableTop_ = person_;
    } else if (person_ >= tableTop_ + kTableRows) {
      tableTop_ = person_ - kTableRows + 1;
    }
    for (uint32_t row = 0; row < kTableRows && tableTop_ + row < count; ++row) {
      drawPerson(canvas, people[tableTop_ + row], row, tableTop_ + row == person_);
    }
    const uint32_t today = nb::today();
    if (today >= 1 && today <= nb::kDays) {
      canvas.piece(kAtlasNow, dayLeft(today - 1) + minuteX(nb::nowMinutes()), kTableTop - 2.0F,
                   kNowWidth, kTablePitch * static_cast<float>(kTableRows));
    }
    const float middle = kStripTop + kStripHeight / 2.0F;
    if (count == 0) {
      canvas.text(scheduleTexts.name, kMenuTextNotebookEmpty, kStripNameLeft, middle, Align::Left,
                  kSmallSize, Ink::Faded);
      return;
    }
    canvas.piece(kAtlasRowOn, kRowLeft, kStripTop, kTableRight - kRowLeft, kStripHeight);
    nb::Bar bar{};
    if (!cursorBar(bar)) {
      return;
    }
    canvas.text(scheduleTexts.name, nb::personName(people[person_]), kStripNameLeft, middle,
                Align::Left, kSmallSize, Ink::Dark);
    drawWindow(canvas, scheduleTexts.day, bar.window, kStripDayLeft, kStripTimesLeft, middle);
    if (const int32_t place = nb::stepPlace(bar.step); place != nb::kNoMessage) {
      canvas.text(scheduleTexts.place, place, kStripPlaceLeft, middle, Align::Left, kSmallSize,
                  Ink::Dark);
    }
  }

  void drawPerson(MenuCanvas &canvas, uint32_t person, uint32_t row, bool cursor) const {
    const float top = kTableTop + kTablePitch * static_cast<float>(row);
    const float middle = top + kLaneHeight / 2.0F;
    if (cursor) {
      canvas.piece(kAtlasRowOn, kRowLeft, top - 1.0F, kTableRight - kRowLeft, kLaneHeight + 2.0F);
    }
    canvas.face(nb::personFace(person), 0, alarmed(static_cast<int32_t>(person)), kNameFaceX,
                middle, kRowFaceSize);
    canvas.text(scheduleTexts.names[row], nb::personName(person), kNameLeft, middle, Align::Left,
                kSmallSize, nb::named(person) ? Ink::Dark : Ink::Faded);
    for (uint32_t day = 0; day < nb::kDays; ++day) {
      canvas.piece(kAtlasLanes[day], dayLeft(day), top, kDayWidth, kLaneHeight);
    }
    nb::Bar bars[nb::kBarsMost];
    const uint32_t count = nb::barsOf(person, bars);
    const float barTop = middle - kAtlasBar.height / 2.0F;
    for (uint32_t i = 0; i < count; ++i) {
      const nb::Window &window = bars[i].window;
      const float left = dayLeft(window.day) + minuteX(window.start);
      const float width = barWidth(window);
      canvas.piece(kAtlasBar, left, barTop, width, kAtlasBar.height);
      if (cursor && i == (bar_ < count ? bar_ : count - 1)) {
        canvas.piece(kAtlasBarCursor, left - kBarCursorGrow, barTop - kBarCursorGrow,
                     width + kBarCursorGrow * 2.0F, kAtlasBar.height + kBarCursorGrow * 2.0F);
      }
    }
  }

  View view_ = View::Events;
  uint32_t frame_ = 0;
  int32_t item_ = -1;
  int32_t listTop_ = 0;
  uint32_t person_ = 0;
  uint32_t tableTop_ = 0;
  uint32_t bar_ = 0;
  // The same on the N64 game's page, or kOnFace.
  int32_t mark_ = kOnFace;
};

constinit NotebookMenu menu;

} // namespace

void updateNotebookMenu(const uint8_t *screen, uint8_t *play) {
  menu.update(screen, play);
}

void drawNotebookMenu(void *manager, const uint8_t *screen) {
  menu.draw(manager, screen);
}

} // namespace z3dmods::mm3d
