// The Bombers' Notebook's data as the game keeps it (decomp docs/ui.md "The notebook's data"):
// the events, steps and people of schedule.scd in gScheduleData and their state in the save,
// read the way the notebook's own pages read them.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d::notebook {

inline constexpr uint32_t kDays = 3;
inline constexpr int32_t kNoMessage = -1;

// How the entry shows a step.
enum class Shows : uint8_t { Known, Failed, Heard, Unknown };
// The mark on a step: none, the stamp of one done, the failure's of one failed.
enum class Mark : uint8_t { None, Stamp, Failure };

// The game's list (ScheduleScreen.listItems): a heading or an event, by kind.
enum class ItemKind : uint8_t { Heading, Ongoing, Heard, Done };
struct Item {
  ItemKind kind;
  // The heading's message, or the event.
  int32_t value;
};

// One day's window of a step, in minutes from the day's 6:00 (the end through 5:59 is 1439).
struct Window {
  uint32_t day;
  uint32_t start;
  uint32_t end;
};
inline constexpr uint32_t kDayStartMinutes = 6 * 60;
inline constexpr uint32_t kDayMinutes = 24 * 60;

uint32_t listCount(const uint8_t *screen);
Item listItem(const uint8_t *screen, uint32_t index);

uint32_t stepCount(uint32_t event);
// The first event the step belongs to, or -1.
int32_t stepEvent(uint32_t step);
uint32_t step(uint32_t event, uint32_t index);
int32_t eventTitle(uint32_t event);
// The step the game's row shows (its face and the entry's first page): its item record's choice.
uint32_t shownStep(const uint8_t *screen, uint32_t item);

Shows shows(uint32_t step);
Mark mark(uint32_t step);
// The face's frame: the step's person once the step shows it, else no face.
uint8_t face(uint32_t step);
// The entry's texts for the step as it shows; kNoMessage where it shows none.
int32_t stepTitle(uint32_t step);
int32_t stepDescription(uint32_t step);
int32_t stepPlace(uint32_t step);
// The step's person (an index into the people), or -1.
int32_t stepPerson(uint32_t step);
// The step's windows, at most one a day; how many.
uint32_t windows(uint32_t step, Window *out);
// What the step gives: the item, or kNoReward.
inline constexpr uint8_t kNoReward = 0xFF;
uint8_t stepReward(uint32_t step);
bool isMask(uint8_t item);

uint32_t personCount();
// Whether the days' table lists the person.
bool listed(uint32_t person);
bool named(uint32_t person);
int32_t personName(uint32_t person);
// kNoMessage while the person is not named.
int32_t personDescription(uint32_t person);
uint8_t personFace(uint32_t person);
// The person's steps in the table's order, each once; how many (at most `room`).
uint32_t personSteps(uint32_t person, uint32_t *out, uint32_t room);
// Whether the table draws the step's bars: known, heard of or failed.
bool onTable(uint32_t step);
// The people the table lists, in its order; how many.
uint32_t listedPeople(uint32_t *out);
// One bar on the table: a step's window.
struct Bar {
  uint32_t step;
  Window window;
};
inline constexpr uint32_t kBarsMost = 16;
// The person's bars by day and start; how many.
uint32_t barsOf(uint32_t person, Bar *out);

// The alarm play rings (SaveData.scheduleAlarm): a person, a day from 1 and a time on the hour.
struct Alarm {
  int32_t person;
  uint32_t day;
  uint16_t time;
};
inline constexpr int32_t kNoPerson = -1;
Alarm alarm();
// The alarm for the person at the hour the window starts, as Schedule's alarm mode sets one.
Alarm alarmAt(int32_t person, const Window &window);
void setAlarm(const Alarm &alarm);
void clearAlarm();
// The minutes since 6:00 of the clock now, and the day (1 to 3; 0 before the first).
uint32_t nowMinutes();
uint32_t today();

} // namespace z3dmods::mm3d::notebook
