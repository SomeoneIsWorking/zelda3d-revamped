#include "notebook_data.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

namespace z3dmods::mm3d::notebook {
namespace {

const uint8_t *save() {
  return reinterpret_cast<const uint8_t *>(kCommonData) + kCommonSave;
}

const uint8_t *table(uint32_t field, uint32_t size, uint32_t index) {
  return guest::read<const uint8_t *>(reinterpret_cast<const uint8_t *>(kScheduleData), field) +
         size * index;
}

const uint8_t *eventAt(uint32_t event) {
  return table(kScheduleDataEvents, kScheduleEventSize, event);
}

const uint8_t *stepAt(uint32_t step) {
  return table(kScheduleDataSteps, kScheduleStepSize, step);
}

const uint8_t *personAt(uint32_t person) {
  return table(kScheduleDataPeople, kSchedulePersonSize, person);
}

uint16_t stepState(uint32_t step) {
  return guest::read<uint16_t>(save(), kSaveScheduleSteps + step * sizeof(uint16_t));
}

uint16_t personState(uint32_t person) {
  return guest::read<uint16_t>(save(), kSaveSchedulePeople + person * sizeof(uint16_t));
}

uint32_t outcome(uint32_t step) {
  return stepState(step) & kScheduleStepOutcome;
}

int32_t message(const uint8_t *at, uint32_t field) {
  return static_cast<int32_t>(guest::read<uint32_t>(at, field));
}

// SaveData.time's turn of the day from midnight.
inline constexpr uint32_t kDayTicks = 0x10000;
inline constexpr uint32_t kHours = 24;

using SetAlarmFn = void (*)(void *data, uint32_t person, uint32_t day, uint32_t time);
using ClearAlarmFn = void (*)(void *data);

uint32_t minutes(uint16_t time) {
  const uint32_t clock = (time >> 8) * 60 + (time & 0xFF);
  return (clock + kDayMinutes - kDayStartMinutes) % kDayMinutes;
}

} // namespace

uint32_t listCount(const uint8_t *screen) {
  return guest::read<uint8_t>(screen, kScheduleListCount);
}

Item listItem(const uint8_t *screen, uint32_t index) {
  const auto item =
      guest::read<uint16_t>(guest::read<const uint8_t *>(screen, kScheduleListItems), index * 2);
  const int32_t event = item & 0xFF;
  switch (item & 0xF000) {
  case kScheduleItemOngoing:
    return {ItemKind::Ongoing, event};
  case kScheduleItemHeard:
    return {ItemKind::Heard, event};
  case kScheduleItemDone:
    return {ItemKind::Done, event};
  default:
    break;
  }
  const uint32_t heading = (item >> 12) & 0xF;
  const int32_t text = heading == (kScheduleItemOngoing >> 12) - 1 ? kMessageScheduleOngoing
                       : heading == (kScheduleItemHeard >> 12) - 1 ? kMessageScheduleHeard
                                                                   : kMessageScheduleDone;
  return {ItemKind::Heading, text};
}

uint32_t stepCount(uint32_t event) {
  return guest::read<uint8_t>(eventAt(event), kScheduleEventStepCount);
}

int32_t stepEvent(uint32_t step) {
  const uint8_t *links = table(kScheduleDataLinks, kScheduleStepLinksSize, step);
  const uint8_t first = guest::read<uint8_t>(links, kScheduleLinkEvents);
  return first == 0 ? -1 : first - 1;
}

uint32_t step(uint32_t event, uint32_t index) {
  return guest::read<uint16_t>(eventAt(event), kScheduleEventSteps + index * sizeof(uint16_t));
}

int32_t eventTitle(uint32_t event) {
  return message(eventAt(event), kScheduleEventTitle);
}

uint32_t shownStep(const uint8_t *screen, uint32_t item) {
  const uint8_t *record = guest::read<const uint8_t *>(screen, kScheduleScreenItemSteps) +
                          item * kScheduleItemStepsSize;
  return guest::read<uint8_t>(record, 2 + guest::read<uint8_t>(record, 1) * 2);
}

Shows shows(uint32_t step) {
  const uint16_t state = stepState(step);
  if ((state & kScheduleStepShown) != 0) {
    return Shows::Known;
  }
  if (outcome(step) == kScheduleStepFailed && (state & kScheduleStepFailedShown) != 0) {
    return Shows::Failed;
  }
  if ((state & kScheduleStepHeard) != 0 && (state & kScheduleStepHeardShown) != 0) {
    return Shows::Heard;
  }
  return Shows::Unknown;
}

Mark mark(uint32_t step) {
  const uint16_t state = stepState(step);
  if (outcome(step) == kScheduleStepDone && (state & kScheduleStepStamped) != 0) {
    return Mark::Stamp;
  }
  if (outcome(step) == kScheduleStepFailed && (state & kScheduleStepFailedShown) != 0) {
    return Mark::Failure;
  }
  return Mark::None;
}

uint8_t face(uint32_t step) {
  if ((stepState(step) & kScheduleStepFace) == 0) {
    return kScheduleFaceNone;
  }
  return guest::read<uint8_t>(stepAt(step), kScheduleStepPerson) - kSchedulePersonCodeFirst;
}

int32_t stepTitle(uint32_t step) {
  switch (shows(step)) {
  case Shows::Known:
    return message(stepAt(step), kScheduleStepTitle);
  case Shows::Failed:
    return message(stepAt(step), kScheduleStepFailedTitle);
  default:
    return kMessageScheduleUnknown;
  }
}

int32_t stepDescription(uint32_t step) {
  switch (shows(step)) {
  case Shows::Known:
    return message(stepAt(step), kScheduleStepDescription);
  case Shows::Failed:
    return message(stepAt(step), kScheduleStepFailedDescription);
  case Shows::Heard:
    return message(stepAt(step), kScheduleStepHeardDescription);
  default:
    return kNoMessage;
  }
}

int32_t stepPlace(uint32_t step) {
  switch (shows(step)) {
  case Shows::Known:
  case Shows::Failed:
    return message(stepAt(step), kScheduleStepPlace);
  case Shows::Heard:
    return (guest::read<uint8_t>(stepAt(step), kScheduleStepFlags) & kScheduleStepDataHeardPlace) !=
                   0
               ? message(stepAt(step), kScheduleStepPlace)
               : kNoMessage;
  default:
    return kNoMessage;
  }
}

int32_t stepPerson(uint32_t step) {
  const uint8_t code = guest::read<uint8_t>(stepAt(step), kScheduleStepPerson);
  for (uint32_t person = 0; person < kSchedulePersonCount; ++person) {
    if (guest::read<uint8_t>(personAt(person), kSchedulePersonCode) == code) {
      return static_cast<int32_t>(person);
    }
  }
  return -1;
}

uint32_t windows(uint32_t step, Window *out) {
  uint32_t count = 0;
  for (uint32_t day = 0; day < kDays; ++day) {
    const auto start = guest::read<uint16_t>(stepAt(step), kScheduleStepStart + day * 2);
    const auto end = guest::read<uint16_t>(stepAt(step), kScheduleStepEnd + day * 2);
    if (start == 0 && end == 0) {
      continue;
    }
    out[count++] = {day, minutes(start), minutes(end)};
  }
  return count;
}

uint8_t stepReward(uint32_t step) {
  return guest::read<uint8_t>(stepAt(step), kScheduleStepRewards);
}

bool isMask(uint8_t item) {
  return item >= kItemMaskDeku && item <= kItemMaskGiant;
}

uint32_t personCount() {
  return kSchedulePersonCount;
}

bool listed(uint32_t person) {
  const uint16_t state = personState(person);
  return (state & kSchedulePersonListed) > 1 || (state & kSchedulePersonListedToo) != 0;
}

bool named(uint32_t person) {
  return (personState(person) & kSchedulePersonNamed) != 0;
}

int32_t personName(uint32_t person) {
  return named(person) ? message(personAt(person), kSchedulePersonName) : kMessageScheduleUnknown;
}

int32_t personDescription(uint32_t person) {
  return named(person) ? message(personAt(person), kSchedulePersonDescription) : kNoMessage;
}

uint8_t personFace(uint32_t person) {
  if (!named(person)) {
    return kScheduleFaceNone;
  }
  return guest::read<uint8_t>(personAt(person), kSchedulePersonCode) - kSchedulePersonCodeFirst;
}

uint32_t personSteps(uint32_t person, uint32_t *out, uint32_t room) {
  uint32_t count = 0;
  for (uint32_t i = 0; i < 8 && count < room; ++i) {
    const uint8_t *entry = personAt(person) + kSchedulePersonSteps + i * kSchedulePersonStepSize;
    const uint8_t step = guest::read<uint8_t>(entry, kSchedulePersonStepStep);
    if (step == kScheduleStepNone) {
      break;
    }
    bool seen = false;
    for (uint32_t j = 0; j < count; ++j) {
      seen = seen || out[j] == step;
    }
    if (!seen) {
      out[count++] = step;
    }
  }
  return count;
}

bool onTable(uint32_t step) {
  return shows(step) != Shows::Unknown;
}

uint32_t listedPeople(uint32_t *out) {
  uint32_t count = 0;
  for (uint32_t person = 0; person < personCount(); ++person) {
    if (listed(person)) {
      out[count++] = person;
    }
  }
  return count;
}

uint32_t barsOf(uint32_t person, Bar *out) {
  constexpr uint32_t kStepsMost = 8;
  uint32_t steps[kStepsMost];
  const uint32_t stepCount = personSteps(person, steps, kStepsMost);
  uint32_t count = 0;
  for (uint32_t i = 0; i < stepCount; ++i) {
    if (!onTable(steps[i])) {
      continue;
    }
    Window found[kDays];
    const uint32_t windowCount = windows(steps[i], found);
    for (uint32_t w = 0; w < windowCount && count < kBarsMost; ++w) {
      const Bar bar{steps[i], found[w]};
      uint32_t at = count++;
      while (at > 0 && (out[at - 1].window.day > bar.window.day ||
                        (out[at - 1].window.day == bar.window.day &&
                         out[at - 1].window.start > bar.window.start))) {
        out[at] = out[at - 1];
        --at;
      }
      out[at] = bar;
    }
  }
  return count;
}

Alarm alarm() {
  const uint8_t *at = save() + kSaveScheduleAlarm;
  const uint8_t person = guest::read<uint8_t>(at, kScheduleAlarmPerson);
  if (person == kScheduleAlarmNone) {
    return {kNoPerson, 0, 0};
  }
  return {person, guest::read<uint8_t>(at, kScheduleAlarmDay),
          guest::read<uint16_t>(at, kScheduleAlarmTime)};
}

// The alarm mode's hours (the table at 0x620F90) are each hour's turn of the day, rounded down.
Alarm alarmAt(int32_t person, const Window &window) {
  const uint32_t hour = (window.start / 60 + kDayStartMinutes / 60) % kHours;
  return {person, window.day + 1, static_cast<uint16_t>(hour * kDayTicks / kHours)};
}

void setAlarm(const Alarm &alarm) {
  guest::function<SetAlarmFn>(kScheduleDataSetAlarm)(reinterpret_cast<void *>(kScheduleData),
                                                     static_cast<uint32_t>(alarm.person), alarm.day,
                                                     alarm.time);
}

void clearAlarm() {
  guest::function<ClearAlarmFn>(kScheduleDataClearAlarm)(reinterpret_cast<void *>(kScheduleData));
}

uint32_t nowMinutes() {
  const uint32_t clock = guest::read<uint16_t>(save(), kSaveTime) * kDayMinutes / kDayTicks;
  return (clock + kDayMinutes - kDayStartMinutes) % kDayMinutes;
}

uint32_t today() {
  const auto day = guest::read<int32_t>(save(), kSaveDay);
  return day < 0 ? 0 : static_cast<uint32_t>(day);
}

} // namespace z3dmods::mm3d::notebook
