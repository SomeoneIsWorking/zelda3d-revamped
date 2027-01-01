#include "ocarina_screen.hpp"

#include "game_window.hpp"

#include <SDL3/SDL_timer.h>
#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace z3d::app {
namespace {

using Ocarina = SlotLink::OcarinaState;

constexpr const char *kHudSet = "hud";
constexpr const char *kRing = "ring";
constexpr const char *kNote = "note";
// A button's ring while it is held or its note sounds.
constexpr uint32_t kLitTint = 0xFFD35A;

// Sizes in points where fingers press, and in 240ths of the safe area's height elsewhere.
constexpr float kScreenTall = 240.0F;
constexpr float kTouchNote = 62.0F;
constexpr float kTouchKey = 44.0F;
constexpr float kTouchEdge = 14.0F;
constexpr float kNoteSize = 26.0F;
constexpr float kPictureNote = 21.0F;
constexpr float kNoteGap = 7.0F;
constexpr float kKeyTall = 19.0F;
constexpr float kEdge = 8.0F;
// Shares of a button: the glyph in a note's ring, a key's glyph and its capitals.
constexpr float kNoteGlyph = 0.56F;
constexpr float kKeyGlyph = 0.72F;
constexpr float kKeyCapital = 0.34F;
// Where the notes are on touch, in points from the two lower corners to their middles: the two
// triggers' under the left thumb, the others as they lie on a pad under the right one.
struct Spot {
  bool right;
  float x;
  float y;
};
constexpr Spot kLeftLow{false, 56.0F, 56.0F};
constexpr Spot kLeftHigh{false, 124.0F, 92.0F};
constexpr Spot kPadTop{true, 100.0F, 148.0F};
constexpr Spot kPadLeft{true, 148.0F, 100.0F};
constexpr Spot kPadRight{true, 52.0F, 100.0F};
constexpr Spot kPadFoot{true, 100.0F, 52.0F};
constexpr float kPadRoom = 190.0F;

// The staff: the notes it has room for, how long it stays after the last one, in milliseconds, and
// shares of its height.
constexpr size_t kStaffNotes = 8;
constexpr uint64_t kStaffStays = 3000;
constexpr uint64_t kStaffFade = 400;
constexpr float kStaffTall = 42.0F;
constexpr float kStaffLong = 3.6F;
constexpr float kStaffGlyph = 0.3F;
constexpr int kStaffLines = 4;

// The instrument's picture: its height, how far it stays from the foot, and the gap between it and
// the staff.
constexpr float kInstrumentTall = 100.0F;
constexpr float kInstrumentFoot = 4.0F;
constexpr float kInstrumentGap = 3.0F;

// The list: at most this many songs in a column; a row's height and the gap under it; shares of a
// row: its width, its note, its capitals and the glyph of each of its song's notes.
constexpr size_t kColumnMost = 7;
constexpr float kRowTall = 22.0F;
constexpr float kRowGap = 3.0F;
constexpr float kRowWide = 8.6F;
constexpr float kRowNote = 0.66F;
constexpr float kRowCapital = 0.32F;
constexpr float kRowGlyph = 0.46F;

// The slots off the touch screen: those of the pad's buttons, and a second row behind its chord.
constexpr size_t kPlainSlots = 7;
constexpr size_t kKeySlots = 8;
constexpr float kSlotSize = 32.0F;
constexpr float kSlotGap = 14.0F;
constexpr float kSlotGlyph = 0.46F;

} // namespace

const OcarinaScreen::Words &OcarinaScreen::wordsOf(uint8_t language) {
  // By the 3DS's numbers for its languages, English for any other.
  constexpr uint8_t kFrench = 2;
  constexpr uint8_t kSpanish = 5;
  static constexpr Words kEnglishWords{"Songs",           "Put away", "Play",
                                       "Put on a button", "Back",     "Choose a button"};
  static constexpr Words kFrenchWords{"Chants", "Ranger",           "Jouer", "Mettre sur un bouton",
                                      "Retour", "Choisir un bouton"};
  static constexpr Words kSpanishWords{"Canciones",         "Dejar de tocar", "Tocar",
                                       "Poner en un botón", "Volver",         "Elegir un botón"};
  return language == kFrench ? kFrenchWords : language == kSpanish ? kSpanishWords : kEnglishWords;
}

OcarinaScreen::OcarinaScreen(GameWindow &window, PadInput &pad, SlotLink &link, uint8_t language,
                             std::vector<Song> songs)
    : window_(window), pad_(pad), link_(link), words_(wordsOf(language)), songs_(std::move(songs)) {
}

OcarinaScreen::~OcarinaScreen() {
  window_.setPointerPresses(false);
  if (page_ != Page::Play || letGo_) {
    pad_.assignSlots(false);
    pad_.withhold(false);
  }
}

bool OcarinaScreen::up() const {
  const Ocarina state = link_.ocarina().state;
  return state == Ocarina::Free || state == Ocarina::Asked;
}

bool OcarinaScreen::byTouch() const {
  return pad_.lastDevice() == HostDevice::Touch;
}

size_t OcarinaScreen::rows() const {
  return entries_.size() > kColumnMost ? (entries_.size() + 1) / 2 : entries_.size();
}

void OcarinaScreen::update() {
  window_.setPointerPresses(up());
  const std::optional<uint8_t> tapped = window_.touch().takeOcarina();
  const MenuPad &now = pad_.menu();
  const bool songs = pad_.songsHeld();
  if (link_.ocarina().state != Ocarina::Free && page_ != Page::Play) {
    close();
  }
  if (letGo_ && !(now.a || now.b || now.x || now.start) && !songs && pad_.slotsHeld() == 0) {
    letGo_ = false;
    pad_.withhold(false);
  }
  if (tapped && up()) {
    pressed(*tapped);
  } else if (page_ == Page::Slots) {
    readSlots(now);
  } else if (page_ == Page::List) {
    readList(now);
  } else if (!letGo_ && songs && !songsBefore_) {
    open();
  }
  before_ = now;
  songsBefore_ = songs;
  slotsBefore_ = pad_.slotsHeld();
  listen();
}

// The notes as they begin to sound, whoever plays them.
void OcarinaScreen::listen() {
  const SlotLink::Ocarina &ocarina = link_.ocarina();
  const uint64_t now = SDL_GetTicks();
  if (ocarina.state != Ocarina::Free || now - playedAt_ > kStaffStays) {
    played_.clear();
  }
  const uint32_t begun = uint32_t{ocarina.notes} & ~uint32_t{sounding_};
  sounding_ = ocarina.notes;
  if (ocarina.state != Ocarina::Free) {
    return;
  }
  for (uint8_t note = 0; note < PadInput::kNotes; ++note) {
    if (((begun >> note) & 1U) != 0) {
      if (played_.size() == kStaffNotes) {
        played_.erase(played_.begin());
      }
      played_.push_back(note);
      playedAt_ = now;
    }
  }
}

void OcarinaScreen::open() {
  const SlotLink::Ocarina &ocarina = link_.ocarina();
  const std::optional<size_t> last =
      cursor_ < entries_.size() ? std::optional(entries_[cursor_].song) : std::nullopt;
  std::vector<Entry> entries;
  for (size_t song = 0; song < songs_.size(); ++song) {
    if (((ocarina.learned >> songs_[song].row) & 1U) != 0) {
      entries.push_back({song, link_.songNotes(songs_[song].row)});
    }
  }
  if (ocarina.state != Ocarina::Free || entries.empty()) {
    return;
  }
  entries_ = std::move(entries);
  const auto at = std::ranges::find(entries_, last, [](const Entry &entry) {
    return std::optional(entry.song);
  });
  cursor_ = at != entries_.end() ? static_cast<size_t>(at - entries_.begin()) : 0;
  putting_ = false;
  pad_.withhold(true);
  showList();
  lucent::info("ocarina", "the song list, {} songs", entries_.size());
}

void OcarinaScreen::showList() {
  page_ = Page::List;
  pad_.assignSlots(false);
}

void OcarinaScreen::close() {
  page_ = Page::Play;
  pad_.assignSlots(false);
  letGo_ = true;
  lucent::info("ocarina", "the song list closed");
}

void OcarinaScreen::choose(size_t entry) {
  const Song &song = songs_[entries_[entry].song];
  cursor_ = entry;
  lucent::info("ocarina", "playing {}", song.name);
  link_.playSong(song.row);
  close();
}

void OcarinaScreen::chooseSlots(size_t entry) {
  cursor_ = entry;
  page_ = Page::Slots;
  pad_.assignSlots(true);
  slotsBefore_ = UINT16_MAX;
}

void OcarinaScreen::put(size_t slot) {
  const Song &song = songs_[entries_[cursor_].song];
  link_.putSong(song.row, slot);
  lucent::info("ocarina", "{} put on slot {}", song.name, slot);
  putting_ = false;
  showList();
}

void OcarinaScreen::readList(const MenuPad &now) {
  const auto went = [&](bool MenuPad::*button) {
    return now.*button && !(before_.*button);
  };
  const size_t rows = this->rows();
  const size_t count = entries_.size();
  const size_t row = cursor_ % rows;
  if (went(&MenuPad::down)) {
    cursor_ = (cursor_ + 1) % count;
  } else if (went(&MenuPad::up)) {
    cursor_ = (cursor_ + count - 1) % count;
  } else if ((went(&MenuPad::right) || went(&MenuPad::left)) && rows < count) {
    cursor_ = cursor_ < rows ? std::min(rows + row, count - 1) : row;
  }
  if (went(&MenuPad::a)) {
    choose(cursor_);
  } else if (went(&MenuPad::x)) {
    chooseSlots(cursor_);
  } else if (went(&MenuPad::b) || (pad_.songsHeld() && !songsBefore_)) {
    close();
  }
}

void OcarinaScreen::readSlots(const MenuPad &now) {
  const uint16_t held = pad_.slotsHeld();
  const uint32_t begun = uint32_t{held} & ~uint32_t{slotsBefore_};
  for (size_t slot = 0; slot < kSlotCount; ++slot) {
    if (((begun >> slot) & 1U) != 0) {
      put(slot);
      return;
    }
  }
  // The pad's B is a slot here.
  const bool back = now.b && !before_.b && held == 0;
  if (back || (now.start && !before_.start)) {
    showList();
  }
}

void OcarinaScreen::pressed(uint8_t what) {
  if (page_ == Page::Play) {
    if (what == kSongs && !letGo_) {
      open();
    }
    return;
  }
  if (what == kBack) {
    if (page_ == Page::Slots) {
      showList();
    } else {
      close();
    }
  } else if (page_ == Page::Slots) {
    if (what >= kFirstSlot && what < kFirstSlot + kSlotCount) {
      put(what - kFirstSlot);
    }
  } else if (what == kPut) {
    if (byTouch()) {
      putting_ = !putting_;
    } else {
      chooseSlots(cursor_);
    }
  } else if (what >= kFirstRow && what < kFirstRow + entries_.size()) {
    if (putting_) {
      chooseSlots(what - kFirstRow);
    } else {
      choose(what - kFirstRow);
    }
  }
}

float OcarinaScreen::keyTall(const HudPen &pen) const {
  return std::round(byTouch() ? kTouchKey * pen.point : kKeyTall * pen.safe.h / kScreenTall);
}

float OcarinaScreen::drawKey(const HudPen &pen, const Key &key, SDL_FPoint at, bool right) {
  const float tall = keyTall(pen);
  const auto capital = static_cast<int>(std::round(tall * kKeyCapital));
  const HudSprite word = pen.atlas.text(std::string(key.word), capital, HudInk::Light);
  const float side = std::round(tall * 0.3F);
  const float glyph = byTouch() ? 0.0F : std::round(tall * kKeyGlyph);
  const float lead = glyph > 0.0F ? pen.promptWide(key.by, glyph) + std::round(side / 2.0F) : 0.0F;
  const float wide = word.w + lead + 2.0F * side;
  const ViewRect box{right ? at.x - wide : at.x, at.y, wide, tall};
  pen.quad(pen.atlas.plate(static_cast<int>(wide), static_cast<int>(tall),
                           key.lit || window_.touch().pressed(key.target)),
           box, 1.0F);
  if (glyph > 0.0F) {
    pen.prompt(key.by, {box.x + side, box.y + std::round((tall - glyph) / 2.0F)}, glyph);
  }
  const float base = std::round(box.y + (tall + static_cast<float>(capital)) / 2.0F);
  pen.quad(word, {box.x + side + lead, base - word.base, word.w, word.h}, 1.0F);
  pen.zone(key.target, box);
  return wide;
}

void OcarinaScreen::draw(const HudPen &pen) {
  if (!up()) {
    return;
  }
  switch (page_) {
  case Page::Play:
    drawNotes(pen);
    break;
  case Page::List:
    drawList(pen);
    break;
  case Page::Slots:
    drawSlots(pen);
    break;
  }
}

void OcarinaScreen::drawNotes(const HudPen &pen) {
  const SDL_FRect &safe = pen.safe;
  const float unit = safe.h / kScreenTall;
  const bool touch = byTouch();
  const SlotLink::Ocarina &ocarina = link_.ocarina();
  const auto button = [&](size_t note, SDL_FPoint middle, float size) {
    const TouchTarget target{TouchUse::Button, static_cast<uint8_t>(pad_.noteButton(note))};
    const ViewRect box{std::round(middle.x - size / 2.0F), std::round(middle.y - size / 2.0F), size,
                       size};
    const bool lit =
        ((uint32_t{ocarina.notes} >> note) & 1U) != 0 || window_.touch().pressed(target);
    pen.quad(pen.atlas.svg(kHudSet, kRing, static_cast<int>(size), static_cast<int>(size),
                           lit ? kLitTint : HudAtlas::kNoTint),
             box, 1.0F);
    const float glyph = std::round(size * kNoteGlyph);
    const float in = std::round((size - glyph) / 2.0F);
    pen.prompt(pad_.notePrompt(note), {box.x + in, box.y + in}, glyph);
    pen.zone(target, box);
  };
  const float room = kPadRoom * pen.point;
  const bool free = ocarina.state == Ocarina::Free;
  const HudPen::Instrument instrument =
      free ? pen.instrument(std::round(kInstrumentTall * unit)) : HudPen::Instrument{};
  const ViewRect picture =
      free ? drawInstrument(pen, instrument, touch ? safe.w - 2.0F * room : safe.w) : ViewRect{};
  if (touch) {
    // Beside a text's box where there is room, else over it.
    const bool beside = pen.boxLeft - safe.x >= room && safe.x + safe.w - pen.boxRight >= room;
    const float foot = beside ? safe.y + safe.h : pen.foot;
    const auto spotOf = [&](size_t note) {
      const Prompt by = pad_.notePrompt(note);
      if (by.trigger) {
        return *by.trigger == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? kLeftLow : kLeftHigh;
      }
      switch (by.pad.value_or(SDL_GAMEPAD_BUTTON_SOUTH)) {
      case SDL_GAMEPAD_BUTTON_NORTH:
        return kPadTop;
      case SDL_GAMEPAD_BUTTON_WEST:
        return kPadLeft;
      case SDL_GAMEPAD_BUTTON_EAST:
        return kPadRight;
      default:
        return kPadFoot;
      }
    };
    for (size_t note = 0; note < PadInput::kNotes; ++note) {
      const Spot spot = spotOf(note);
      const float in = spot.x * pen.point;
      button(note, {spot.right ? safe.x + safe.w - in : safe.x + in, foot - spot.y * pen.point},
             std::round(kTouchNote * pen.point));
    }
  } else if (picture.h > 0.0F) {
    for (size_t note = 0; note < PadInput::kNotes; ++note) {
      const SDL_FPoint at = instrument.notes[note];
      button(note, {picture.x + at.x * picture.w, picture.y + at.y * picture.h},
             std::round(kPictureNote * unit));
    }
  } else {
    const float size = std::round(kNoteSize * unit);
    const float pitch = size + std::round(kNoteGap * unit);
    const float first = safe.x + safe.w / 2.0F - pitch * (PadInput::kNotes - 1) / 2.0F;
    const float middle = pen.foot - kEdge * unit - size / 2.0F;
    for (size_t note = 0; note < PadInput::kNotes; ++note) {
      button(note, {first + pitch * static_cast<float>(note), middle}, size);
    }
  }
  const float edge = std::round(touch ? kTouchEdge * pen.point : kEdge * unit);
  const float head = std::round(safe.y + edge);
  drawKey(
      pen,
      {{TouchUse::Button, static_cast<uint8_t>(pad_.awayButton())}, pad_.awayPrompt(), words_.away},
      {std::round(safe.x + edge), head}, false);
  if (!free) {
    return;
  }
  if (ocarina.learned != 0) {
    drawKey(pen, {{TouchUse::Ocarina, kSongs}, PadInput::songsPrompt(), words_.songs},
            {std::round(safe.x + safe.w - edge), head}, true);
  }
  drawStaff(pen, picture.y - std::round(kInstrumentGap * unit));
}

ViewRect OcarinaScreen::drawInstrument(const HudPen &pen, const HudPen::Instrument &instrument,
                                       float room) {
  const float unit = pen.safe.h / kScreenTall;
  const HudSprite &art = instrument.art;
  const float foot = pen.foot - std::round(kInstrumentFoot * unit);
  if (art.w <= 0.0F || room <= 0.0F) {
    return {pen.safe.x, foot, 0.0F, 0.0F};
  }
  const float share = std::min(1.0F, room / art.w);
  const float wide = std::round(art.w * share);
  const float tall = std::round(art.h * share);
  const ViewRect box{std::round(pen.safe.x + (pen.safe.w - wide) / 2.0F), foot - tall, wide, tall};
  pen.quad(art, box, 1.0F);
  return box;
}

void OcarinaScreen::drawStaff(const HudPen &pen, float foot) {
  if (played_.empty()) {
    return;
  }
  const uint64_t left = kStaffStays - std::min(kStaffStays, SDL_GetTicks() - playedAt_);
  const float shown = std::min(1.0F, static_cast<float>(left) / static_cast<float>(kStaffFade));
  const float tall = std::round(kStaffTall * pen.safe.h / kScreenTall);
  const float wide = std::round(tall * kStaffLong);
  const ViewRect box{std::round(pen.safe.x + (pen.safe.w - wide) / 2.0F), std::round(foot - tall),
                     wide, tall};
  pen.quad(pen.atlas.plate(static_cast<int>(wide), static_cast<int>(tall)), box, shown);
  const float glyph = std::round(tall * kStaffGlyph);
  const float in = std::round(tall * 0.25F);
  // A line between each two notes' middles, the lowest note under the lowest line.
  const float pitch = (tall - 2.0F * in) / static_cast<float>(PadInput::kNotes - 1);
  const float line = std::max(1.0F, std::round(tall / 46.0F));
  const HudSprite ink = pen.atlas.bar(static_cast<int>(wide - 2.0F * in), static_cast<int>(line));
  for (int i = 0; i < kStaffLines; ++i) {
    pen.quad(ink,
             {box.x + in, std::round(box.y + in + pitch * (static_cast<float>(i) + 0.5F)),
              wide - 2.0F * in, line},
             shown);
  }
  const float step = (wide - 2.0F * in) / static_cast<float>(kStaffNotes);
  for (size_t i = 0; i < played_.size(); ++i) {
    const float x = box.x + in + step * (static_cast<float>(i) + 0.5F);
    const float y = box.y + tall - in - pitch * static_cast<float>(played_[i]);
    pen.prompt(pad_.notePrompt(played_[i]),
               {std::round(x - glyph / 2.0F), std::round(y - glyph / 2.0F)}, glyph);
  }
}

void OcarinaScreen::drawList(const HudPen &pen) {
  const SDL_FRect &safe = pen.safe;
  const float unit = safe.h / kScreenTall;
  const bool touch = byTouch();
  const float edge = std::round(touch ? kTouchEdge * pen.point : kEdge * unit);
  const float key = keyTall(pen);
  const float gap = std::round(kRowGap * unit);
  const size_t rows = this->rows();
  const size_t filled = (entries_.size() + rows - 1) / rows;
  const auto columns = static_cast<float>(filled);
  const float room = safe.h - 3.0F * edge - key;
  const float tall = std::floor(
      std::min(touch ? std::max(kTouchKey * pen.point, kRowTall * unit) : kRowTall * unit,
               (room + gap) / static_cast<float>(rows) - gap));
  const float wide =
      std::floor(std::min(tall * kRowWide, (safe.w - 2.0F * edge + gap) / columns - gap));
  const float left = std::round(safe.x + (safe.w - columns * (wide + gap) + gap) / 2.0F);
  const float top =
      std::round(safe.y + edge +
                 std::max(0.0F, (room - static_cast<float>(rows) * (tall + gap) + gap) / 2.0F));
  for (size_t i = 0; i < entries_.size(); ++i) {
    const Song &song = songs_[entries_[i].song];
    const size_t column = i / rows;
    const ViewRect box{left + static_cast<float>(column) * (wide + gap),
                       top + static_cast<float>(i % rows) * (tall + gap), wide, tall};
    const TouchTarget target{TouchUse::Ocarina, static_cast<uint8_t>(kFirstRow + i)};
    pen.quad(pen.atlas.plate(static_cast<int>(wide), static_cast<int>(tall),
                             (!touch && i == cursor_) || window_.touch().pressed(target)),
             box, 1.0F);
    pen.zone(target, box);
    const float mark = std::round(tall * kRowNote);
    const float in = std::round((tall - mark) / 2.0F);
    pen.quad(
        pen.atlas.svg(kHudSet, kNote, static_cast<int>(mark), static_cast<int>(mark), song.colour),
        {box.x + in, box.y + in, mark, mark}, 1.0F);
    // The notes end at the row's right side, and the name has what is left.
    const float glyph = std::round(tall * kRowGlyph);
    const float step = std::round(glyph * 1.06F);
    const std::vector<uint8_t> &notes = entries_[i].notes;
    const float first = box.x + wide - in * 2.0F - step * static_cast<float>(notes.size());
    for (size_t n = 0; n < notes.size(); ++n) {
      if (notes[n] < PadInput::kNotes) {
        pen.prompt(
            pad_.notePrompt(notes[n]),
            {first + step * static_cast<float>(n), box.y + std::round((tall - glyph) / 2.0F)},
            glyph);
      }
    }
    const float from = box.x + in * 2.0F + mark;
    const float capital = std::round(tall * kRowCapital);
    const HudSprite name = pen.atlas.text(song.name, static_cast<int>(capital), HudInk::Light);
    const float share = name.w > 0.0F ? std::min(1.0F, (first - in - from) / name.w) : 1.0F;
    pen.quad(name,
             {from, std::round(box.y + (tall + capital * share) / 2.0F - name.base * share),
              name.w * share, name.h * share},
             1.0F);
  }
  const float foot = std::round(safe.y + safe.h - edge - key);
  drawKey(pen, {{TouchUse::Ocarina, kBack}, PadInput::menuPrompt(&MenuPad::b), words_.back},
          {std::round(safe.x + edge), foot}, false);
  float right = std::round(safe.x + safe.w - edge);
  right -=
      drawKey(pen,
              {{TouchUse::Ocarina, kPut}, PadInput::menuPrompt(&MenuPad::x), words_.put, putting_},
              {right, foot}, true) +
      gap;
  if (!touch) {
    drawKey(pen,
            {{TouchUse::Ocarina, static_cast<uint8_t>(kFirstRow + cursor_)},
             PadInput::menuPrompt(&MenuPad::a),
             words_.play},
            {right, foot}, true);
  }
}

void OcarinaScreen::drawSlots(const HudPen &pen) {
  const SDL_FRect &safe = pen.safe;
  const float unit = safe.h / kScreenTall;
  const bool touch = byTouch();
  const float edge = std::round(touch ? kTouchEdge * pen.point : kEdge * unit);
  const Song &song = songs_[entries_[cursor_].song];
  const auto capital = static_cast<int>(std::round(10.0F * unit));
  float line = std::round(safe.y + safe.h * 0.2F);
  for (const std::string &text : {song.name, std::string(words_.choose)}) {
    const HudSprite words = pen.atlas.text(text, capital, HudInk::Light);
    pen.quad(words,
             {std::round(safe.x + (safe.w - words.w) / 2.0F), line - words.base, words.w, words.h},
             1.0F);
    line += std::round(static_cast<float>(capital) * 2.0F);
  }
  const auto draw = [&](size_t slot, const ViewRect &box) {
    const TouchTarget target{TouchUse::Ocarina, static_cast<uint8_t>(kFirstSlot + slot)};
    pen.quad(pen.atlas.svg(kHudSet, kRing, static_cast<int>(box.w), static_cast<int>(box.h),
                           window_.touch().pressed(target) ? kLitTint : HudAtlas::kNoTint),
             box, 1.0F);
    pen.slot(slot, box);
    pen.zone(target, box);
    if (!touch) {
      const float glyph = std::round(box.w * kSlotGlyph);
      Prompt by = PadInput::slotPrompt(slot);
      pen.prompt(by, {box.x - std::round(glyph / 4.0F), box.y - std::round(glyph / 4.0F)}, glyph);
    }
  };
  if (touch) {
    // Where they are in play.
    for (size_t slot = 0; slot < kSlotCount; ++slot) {
      if (const std::optional<ViewRect> box = pen.slotPlace(slot)) {
        draw(slot, *box);
      }
    }
  } else {
    const bool keys = pad_.lastDevice() == HostDevice::Keyboard;
    const float size = std::round(kSlotSize * unit);
    const float pitch = size + std::round(kSlotGap * unit);
    struct Row {
      size_t first;
      size_t count;
      float y;
    };
    const auto row = [&](const Row &of) {
      const auto [first, count, y] = of;
      const float wide = pitch * static_cast<float>(count) - (pitch - size);
      const float x = std::round(safe.x + (safe.w - wide) / 2.0F);
      for (size_t i = 0; i < count; ++i) {
        draw(first + i, {x + pitch * static_cast<float>(i), y, size, size});
      }
      return x;
    };
    const float y = std::round(safe.y + safe.h * 0.42F);
    (void)row({0, keys ? kKeySlots : kPlainSlots, y});
    if (!keys) {
      const float below = y + std::round(pitch * 1.25F);
      const float x = row({kPlainSlots, kSlotCount - kPlainSlots, below});
      Prompt chord;
      chord.pad = PadInput::kChord;
      const float glyph = std::round(size * kSlotGlyph * 1.3F);
      pen.prompt(chord, {x - pitch, below + std::round((size - glyph) / 2.0F)}, glyph);
    }
  }
  const float foot = std::round(safe.y + safe.h - edge - keyTall(pen));
  // The pad's B is a slot here; the keys have Backspace for both.
  Prompt back = PadInput::menuPrompt(&MenuPad::start);
  back.key = PadInput::menuPrompt(&MenuPad::b).key;
  drawKey(pen, {{TouchUse::Ocarina, kBack}, back, words_.back}, {std::round(safe.x + edge), foot},
          false);
}

} // namespace z3d::app
