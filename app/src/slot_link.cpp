#include "slot_link.hpp"

#include "emulator.hpp"
#include "link_fields.hpp"

#include <algorithm>
#include <cstring>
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
  layout_ = Layout{link->at("held"),   link->at("mode"),        link->at("items"),
                   link->at("songs"),  link->at("lanes"),       link->at("beat"),
                   link->at("charge"), link->at("look"),        link->at("options"),
                   link->at("device"), link->at("slots_drawn"), link->at("screen_up"),
                   link->at("text_up")};
  frameObservation_ = emulator_.onFrame([this] {
    update();
  });
}

SlotLink::~SlotLink() {
  pad_.setMode(PadMode::ByName);
}

void SlotLink::look(int32_t right, int32_t down) {
  look_[0] += right;
  look_[1] += down;
}

void SlotLink::update() {
  // The request comes outside play too, where nothing beats.
  if (std::array<uint8_t, 1> options{}; emulator_.read(layout_->options, options)) {
    optionsAsked_ = optionsAsked_ || (optionsCount_ && *optionsCount_ != options[0]);
    optionsCount_ = options[0];
  }
  const uint16_t held = pad_.slotsHeld();
  const std::array<uint8_t, 2> heldBytes{static_cast<uint8_t>(held),
                                         static_cast<uint8_t>(held >> 8)};
  const std::array<uint8_t, 1> device{static_cast<uint8_t>(pad_.lastDevice())};
  std::array<uint8_t, 1> mode{};
  std::array<uint8_t, kSlotCount> items{};
  std::array<uint8_t, kSlotCount> songs{};
  std::array<uint8_t, kSlotCount> lanes{};
  std::array<uint8_t, 1> beat{};
  std::array<uint8_t, kSlotCount> charge{};
  std::array<uint8_t, 1> drawn{};
  std::array<uint8_t, 1> screen{};
  std::array<uint8_t, 1> text{};
  // A process without the patch's pages (a game still loading) has no slots yet.
  if (!emulator_.write(layout_->held, heldBytes) || !emulator_.write(layout_->device, device) ||
      !emulator_.read(layout_->mode, mode) || !emulator_.read(layout_->items, items) ||
      !emulator_.read(layout_->songs, songs) || !emulator_.read(layout_->lanes, lanes) ||
      !emulator_.read(layout_->beat, beat) || !emulator_.read(layout_->charge, charge) ||
      !emulator_.read(layout_->slotsDrawn, drawn) || !emulator_.read(layout_->screenUp, screen) ||
      !emulator_.read(layout_->textUp, text) || mode[0] > static_cast<uint8_t>(PadMode::Menu)) {
    alive_.reset();
  } else if (beat[0] != beat_ || !alive_) {
    alive_ = beat[0] != beat_ ? std::optional(emulator_.framesRun()) : alive_;
    beat_ = beat[0];
  }
  if (!alive_ || emulator_.framesRun() - *alive_ >= kDeadFrames) {
    mode_ = PadMode::ByName;
    slots_ = {};
    slotsDrawn_ = false;
    screenUp_ = false;
    textUp_ = false;
  } else {
    mode_ = static_cast<PadMode>(mode[0]);
    slotsDrawn_ = drawn[0] != 0;
    screenUp_ = screen[0] != 0;
    textUp_ = text[0] != 0;
    for (size_t i = 0; i < kSlotCount; ++i) {
      slots_[i] = {items[i] != kNoItem ? std::optional(items[i]) : std::nullopt,
                   songs[i] != 0 ? std::optional(static_cast<uint8_t>(songs[i] - 1)) : std::nullopt,
                   lanes[i], static_cast<float>(charge[i]) / kCharged};
    }
  }
  pad_.setMode(mode_);
  const std::array<int32_t, 2> turn = std::exchange(look_, {});
  std::array<uint8_t, sizeof(int16_t) * 2> bytes{};
  if ((turn[0] == 0 && turn[1] == 0) || !alive_ || !emulator_.read(layout_->look, bytes)) {
    return;
  }
  std::array<int16_t, 2> pending{};
  std::memcpy(pending.data(), bytes.data(), bytes.size());
  for (size_t axis = 0; axis < pending.size(); ++axis) {
    pending[axis] =
        static_cast<int16_t>(std::clamp(pending[axis] + turn[axis], kLookMin, kLookMax));
  }
  std::memcpy(bytes.data(), pending.data(), bytes.size());
  if (!emulator_.write(layout_->look, bytes)) {
    look_ = turn;
  }
}

} // namespace z3d::app
