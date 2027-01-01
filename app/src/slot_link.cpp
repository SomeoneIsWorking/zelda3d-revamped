#include "slot_link.hpp"

#include "emulator.hpp"
#include "link_fields.hpp"

#include <algorithm>
#include <cstring>
#include <SDL3/SDL_stdinc.h>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

namespace z3d::app {
namespace {

// The patch's value for a slot without an item (kSlotEmpty in its slot_link.hpp).
constexpr uint8_t kNoItem = 0xFF;
// A slot's full charge (kSlotCharged there).
constexpr float kCharged = 255.0F;
// Frames without a beat after which nothing updates the block: the games update at 20 a second or
// more.
constexpr uint64_t kDeadFrames = 30;
// The free camera's turn the block can hold, each way.
constexpr int32_t kLookMin = -32768;
constexpr int32_t kLookMax = 32767;

// UTF-16 up to its 0 as UTF-8, without the game's own signs below the letters.
std::string words(std::span<const uint8_t> utf16) {
  std::string text;
  for (size_t at = 0; at + 1 < utf16.size(); at += 2) {
    const uint32_t letter = utf16[at] | uint32_t{utf16[at + 1]} << 8U;
    if (letter == 0) {
      break;
    }
    if (letter >= ' ') {
      std::array<char, 4> bytes{};
      text.append(bytes.data(), SDL_UCS4ToUTF8(letter, bytes.data()));
    }
  }
  const size_t first = text.find_first_not_of(' ');
  return first == std::string::npos ? std::string()
                                    : text.substr(first, text.find_last_not_of(' ') - first + 1);
}

} // namespace

SlotLink::SlotLink(Emulator &emulator, PadInput &pad, const std::filesystem::path &manifest)
    : emulator_(emulator), pad_(pad) {
  const auto link = LinkFields::read(manifest);
  if (!link) {
    return;
  }
  if (link->at("slots") != kSlotCount) {
    throw std::runtime_error(manifest.string() +
                             ": the patch's slots are not the app's; install the game's set again");
  }
  layout_ = {link->at("held"),
             link->at("mode"),
             link->at("items"),
             link->at("songs"),
             link->at("lanes"),
             link->at("beat"),
             link->at("charge"),
             link->at("look"),
             link->at("options"),
             link->at("device"),
             link->at("slots_drawn"),
             link->at("screen_up"),
             link->at("text_up"),
             link->at("ocarina"),
             link->at("ocarina_notes"),
             link->at("learned_songs"),
             link->at("song_table"),
             link->at("song_row"),
             link->at("heard_song"),
             link->at("song_put"),
             link->at("answers"),
             link->at("answer_rows"),
             link->at("answer"),
             link->at("answer_on"),
             link->at("answer_text"),
             link->at("answers_most"),
             link->at("answer_letters"),
             link->has("pad_art") ? link->at("pad_art") : 0,
             link->has("tap_skips") ? link->at("tap_skips") : 0};
  frameObservation_ = emulator_.onFrame([this] {
    update();
  });
}

SlotLink::~SlotLink() {
  pad_.setMode(PadMode::ByName);
}

void SlotLink::look(const Turn &turn) {
  look_.right += turn.right;
  look_.down += turn.down;
}

void SlotLink::updateAnswers() {
  const Layout &layout = layout_;
  std::array<uint8_t, 1> count{};
  std::array<uint8_t, 1> on{};
  std::array<uint8_t, sizeof(float) * 2> rows{};
  answers_ = {};
  if (!living_ || !textUp_ || !emulator_.read(layout.answers, count) ||
      !emulator_.read(layout.answerRows, rows) || !emulator_.read(layout.answerOn, on)) {
    answered_.reset();
    return;
  }
  std::array<float, 2> places{};
  std::memcpy(places.data(), rows.data(), rows.size());
  const auto asked = static_cast<uint8_t>(std::min<uint32_t>(count[0], layout.answersMost));
  answers_ = {asked, places[0], places[1], on[0], {}};
  std::vector<uint8_t> letters(size_t{layout.answerLetters} * sizeof(uint16_t));
  for (uint32_t i = 0; i < asked; ++i) {
    const auto at = static_cast<uint32_t>(layout.answerText + i * letters.size());
    answers_.words.push_back(emulator_.read(at, letters) ? words(letters) : std::string());
  }
  if (const auto given = std::exchange(answered_, std::nullopt); given && *given < asked) {
    (void)emulator_.write(layout.answer, std::array<uint8_t, 1>{static_cast<uint8_t>(*given + 1)});
  }
}

void SlotLink::updateOcarina() {
  std::array<uint8_t, 1> state{};
  std::array<uint8_t, 1> notes{};
  std::array<uint8_t, sizeof(uint32_t)> learned{};
  std::array<uint8_t, sizeof(uint32_t)> table{};
  ocarina_ = {};
  if (!living_ || !emulator_.read(layout_.ocarina, state) ||
      !emulator_.read(layout_.ocarinaNotes, notes) ||
      !emulator_.read(layout_.learnedSongs, learned) || !emulator_.read(layout_.songTable, table) ||
      state[0] > static_cast<uint8_t>(OcarinaState::Heard)) {
    return;
  }
  ocarina_.state = static_cast<OcarinaState>(state[0]);
  ocarina_.notes = notes[0];
  std::memcpy(&ocarina_.learned, learned.data(), learned.size());
  std::memcpy(&ocarina_.table, table.data(), table.size());
}

std::vector<uint8_t> SlotLink::songNotes(uint8_t row) const {
  std::vector<uint8_t> bytes(layout_.songRow);
  if (ocarina_.table == 0 || bytes.empty() ||
      !emulator_.read(ocarina_.table + row * layout_.songRow, bytes) || bytes[0] >= bytes.size()) {
    return {};
  }
  return {bytes.begin() + 1, bytes.begin() + 1 + bytes[0]};
}

void SlotLink::playSong(uint8_t row) {
  (void)emulator_.write(layout_.heardSong, std::array<uint8_t, 1>{static_cast<uint8_t>(row + 1)});
}

void SlotLink::putSong(uint8_t row, size_t slot) {
  (void)emulator_.write(layout_.songPut, std::array<uint8_t, 2>{static_cast<uint8_t>(row + 1),
                                                                static_cast<uint8_t>(slot)});
}

void SlotLink::update() {
  const Layout &layout = layout_;
  // The request comes outside play too, where nothing beats.
  if (std::array<uint8_t, 1> options{}; emulator_.read(layout.options, options)) {
    optionsAsked_ = optionsAsked_ || (optionsCount_ && *optionsCount_ != options[0]);
    optionsCount_ = options[0];
  }
  const uint16_t held = pad_.slotsHeld();
  const std::array<uint8_t, 2> heldBytes{static_cast<uint8_t>(held),
                                         static_cast<uint8_t>(static_cast<unsigned>(held) >> 8U)};
  const InUse use = pad_.inUse();
  const std::array<uint8_t, 1> device{static_cast<uint8_t>(use.device)};
  const std::array<uint8_t, 1> art{static_cast<uint8_t>(use.art)};
  std::array<uint8_t, 1> mode{};
  std::array<uint8_t, kSlotCount> items{};
  std::array<uint8_t, kSlotCount> songs{};
  std::array<uint8_t, kSlotCount> lanes{};
  std::array<uint8_t, 1> beat{};
  std::array<uint8_t, kSlotCount> charge{};
  std::array<uint8_t, 1> drawn{};
  std::array<uint8_t, 1> screen{};
  std::array<uint8_t, 1> text{};
  std::array<uint8_t, 1> tap{};
  // A process without the patch's pages (a game still loading) has no slots yet.
  if (!emulator_.write(layout.held, heldBytes) || !emulator_.write(layout.device, device) ||
      (layout.padArt != 0 && !emulator_.write(layout.padArt, art)) ||
      !emulator_.read(layout.mode, mode) || !emulator_.read(layout.items, items) ||
      !emulator_.read(layout.songs, songs) || !emulator_.read(layout.lanes, lanes) ||
      !emulator_.read(layout.beat, beat) || !emulator_.read(layout.charge, charge) ||
      !emulator_.read(layout.slotsDrawn, drawn) || !emulator_.read(layout.screenUp, screen) ||
      !emulator_.read(layout.textUp, text) ||
      (layout.tapSkips != 0 && !emulator_.read(layout.tapSkips, tap)) ||
      mode[0] > static_cast<uint8_t>(PadMode::Menu)) {
    alive_.reset();
  } else if (beat[0] != beat_ || !alive_) {
    alive_ = beat[0] != beat_ ? std::optional(emulator_.framesRun()) : alive_;
    beat_ = beat[0];
  }
  living_ = alive_ && emulator_.framesRun() - *alive_ < kDeadFrames;
  if (!living_) {
    mode_ = PadMode::ByName;
    slots_ = {};
    slotsDrawn_ = false;
    screenUp_ = false;
    textUp_ = false;
    tapSkips_ = false;
  } else {
    mode_ = static_cast<PadMode>(mode[0]);
    slotsDrawn_ = drawn[0] != 0;
    screenUp_ = screen[0] != 0;
    textUp_ = text[0] != 0;
    tapSkips_ = tap[0] != 0;
    for (size_t i = 0; i < kSlotCount; ++i) {
      slots_[i] = {items[i] != kNoItem ? std::optional(items[i]) : std::nullopt,
                   songs[i] != 0 ? std::optional(static_cast<uint8_t>(songs[i] - 1)) : std::nullopt,
                   lanes[i], static_cast<float>(charge[i]) / kCharged};
    }
  }
  updateAnswers();
  updateOcarina();
  pad_.setMode(mode_, ocarina_.state != OcarinaState::Away);
  const Turn turn = std::exchange(look_, {});
  std::array<uint8_t, sizeof(int16_t) * 2> bytes{};
  if ((turn.right == 0 && turn.down == 0) || !alive_ || !emulator_.read(layout.look, bytes)) {
    return;
  }
  std::array<int16_t, 2> pending{};
  std::memcpy(pending.data(), bytes.data(), bytes.size());
  pending = {static_cast<int16_t>(std::clamp(pending[0] + turn.right, kLookMin, kLookMax)),
             static_cast<int16_t>(std::clamp(pending[1] + turn.down, kLookMin, kLookMax))};
  std::memcpy(bytes.data(), pending.data(), bytes.size());
  if (!emulator_.write(layout.look, bytes)) {
    look_ = turn;
  }
}

} // namespace z3d::app
