#include "mouse_aim.hpp"

#include "emulator.hpp"
#include "game_window.hpp"
#include "stick_aim.hpp"

#include <lucent/json.h>
#include <lucent/log.h>

#include <SDL3/SDL_rect.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace z3d::app {
namespace {

// The HID gyroscope's units per degree a second (GetGyroscopeLowRawToDpsCoefficient).
constexpr double kUnitsPerDps = 14.375;
// The reader turns its direction by a hundredth of the rate per sample (reader +0x850).
constexpr double kSamplesPerSecond = 100.0;
// A sample's largest turn. The reader turns its direction to first order, which is exact for a
// small turn; a faster mouse is finished over the next samples.
constexpr double kMaxStep = 6.0;
// focus.rot's units per degree.
constexpr double kBinaryAngle = 65536.0 / 360.0;
// The view this far from where the 3DS points it is held at a limit of the look.
constexpr double kLimitSlack = 0.1;
// The game reads the 3DS early in a tick and moves the look later in it, so the view is behind the
// 3DS for a part of a tick: only one that stays behind for more shown frames than this is held.
constexpr uint64_t kLookLag = 3;
// Samples without a turn after which the reader has taken every sample: it takes up to 32 a read.
constexpr uint32_t kSettled = 32;
// The 3DS's refreshes a second, which the shown frames count (Azahar's BASE_CLOCK_RATE_ARM11 over
// its frame_ticks).
constexpr double kFramesPerSecond = 268111856.0 / 4481136.0;
// The most frames of a stick's turn handed over at once: a tick is two, and a load is no turn.
constexpr uint64_t kMostFrames = 6;
// A zero-drift radius that matches no sample: the reader's mean of like samples is the sample.
constexpr float kNoDriftRadius = -1.0F;

uint32_t address(const lucent::json::Value &aim, std::string_view key) {
  const lucent::json::Value *value = aim.find(key);
  const auto address = value != nullptr ? value->integer() : std::nullopt;
  if (!address) {
    throw std::runtime_error("\"aim\" wants \"" + std::string(key) + "\"");
  }
  return static_cast<uint32_t>(*address);
}

template <typename T> std::array<uint8_t, sizeof(T)> bytesOf(const T &value) {
  std::array<uint8_t, sizeof(T)> bytes{};
  std::memcpy(bytes.data(), &value, sizeof(T));
  return bytes;
}

} // namespace

MouseAim::MouseAim(GameWindow &window, Emulator &emulator, PadInput &pad, SlotLink &link,
                   const std::filesystem::path &manifest)
    : window_(window), emulator_(emulator), pad_(pad), link_(link) {
  frameObservation_ = emulator_.onFrame([this] {
    update();
  });
  std::ifstream file(manifest);
  const std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  const auto document = lucent::json::parse(json, error);
  const lucent::json::Value *aim = document ? document->find("aim") : nullptr;
  if (aim == nullptr) {
    return;
  }
  const auto at = [aim](std::string_view key) {
    return address(*aim, key);
  };
  const auto ifNamed = [aim](std::string_view key) {
    return aim->find(key) != nullptr ? address(*aim, key) : 0;
  };
  layout_ = Layout{
      .reader = at("reader"),
      .angles = at("angles"),
      .valid = at("valid"),
      .yawScale = at("yaw_scale"),
      .pitchScale = at("pitch_scale"),
      .motionOff = at("motion_off"),
      .play = at("play"),
      .player = at("player"),
      .lookFlags = at("look_flags"),
      .stateFlags = at("state_flags"),
      .itemAimed = at("item_aimed"),
      .heldAction = at("held_action"),
      .aimsFirst = at("aims_first"),
      .aimsLast = at("aims_last"),
      .aimsToo = ifNamed("aims_too"),
      .aimsTooAimed = ifNamed("aims_too_aimed"),
      .lookActive = at("look_active"),
      .lookByPad = ifNamed("look_by_pad"),
      .lookFirstPerson = at("look_first_person"),
      .mirrored = ifNamed("mirrored"),
      .lookBase = at("look_base"),
      .focusRot = at("focus_rot"),
      .direction = at("direction"),
      .historyIndex = at("history_index"),
      .filters = at("filters"),
      .driftRadius = at("drift_radius"),
      .driftBias = at("drift_bias"),
      .scale = at("scale"),
  };
  pad_.setGyroSource(this);
  pad_.listenToGyro(true);
}

MouseAim::~MouseAim() {
  if (layout_) {
    pad_.setGyroSource(nullptr);
    pad_.listenToGyro(false);
  }
  pad_.aimItem(false);
  pad_.aimByMouse(false, false, false);
  pad_.useCirclePad(CirclePadUse::Game);
  window_.captureMouse(false);
}

template <typename T> std::optional<T> MouseAim::read(uint32_t address) const {
  std::array<uint8_t, sizeof(T)> bytes{};
  if (!emulator_.read(address, bytes)) {
    return std::nullopt;
  }
  T value{};
  std::memcpy(&value, bytes.data(), sizeof(T));
  return value;
}

std::string_view MouseAim::job() const {
  if (active_) {
    return "aim";
  }
  return looking_ ? "camera" : "stylus";
}

double MouseAim::degreesPerCount() const {
  return kDegreesPerCount * pad_.mouseScale();
}

void MouseAim::move(double dx, double dy) {
  travel_ = {travel_[0] + std::abs(dx), travel_[1] + std::abs(dy)};
  if (looking_) {
    // Right and down, as the mouse went.
    const std::array<double, 2> wanted{lookCarry_[0] + dx * degreesPerCount() * kBinaryAngle,
                                       lookCarry_[1] + dy * degreesPerCount() * kBinaryAngle};
    const std::array<double, 2> whole{std::trunc(wanted[0]), std::trunc(wanted[1])};
    lookCarry_ = {wanted[0] - whole[0], wanted[1] - whole[1]};
    link_.look({static_cast<int32_t>(whole[0]), static_cast<int32_t>(whole[1])});
    return;
  }
  if (!active_) {
    return;
  }
  turnView({dx * degreesPerCount(), dy * degreesPerCount()});
}

void MouseAim::turnView(const std::array<double, 2> &degrees) {
  // A turn on y looks left and a turn on x looks down.
  const double pitch = degrees[1] / pitchScale_;
  const double yaw = -degrees[0] / yawScale_;
  // The view does not follow a turn further past a limit, so the 3DS does not make it.
  if (pitch * past_[0] <= 0.0) {
    pitch_ += pitch;
  }
  if (yaw * past_[1] <= 0.0) {
    yaw_ += yaw;
  }
}

void MouseAim::turnByPad(const Layout &layout, uint32_t reader) {
  const std::optional<uint32_t> readTo = read<uint32_t>(reader + layout.historyIndex);
  if (!readTo || readTo == readTo_) {
    return;
  }
  const uint64_t frame = window_.framesShown();
  const uint64_t frames = readTo_ ? std::min(frame - readFrame_, kMostFrames) : 0;
  readTo_ = readTo;
  readFrame_ = frame;
  turnView(std::exchange(gyroTurn_, {}));
  const double seconds = static_cast<double>(frames) / kFramesPerSecond;
  const InvertedLook &invert = pad_.invertedLooks().aim;
  const double across = invert.x ? -seconds : seconds;
  const double down = invert.y ? seconds : -seconds;
  for (const auto stick : {Settings::NativeAnalog::CirclePad, Settings::NativeAnalog::CStick}) {
    const std::array<double, 2> rate = stickTurnRate(pad_.state().sticks[stick]);
    turnView({rate[0] * across, rate[1] * down});
  }
}

std::array<float, 3> MouseAim::takeSample() {
  std::array<double, 3> turn{};
  // The larger first: the game may read before a second sample, and what is left waits a tick.
  const bool pitchNow = pitch_ != 0.0 && std::abs(pitch_) >= std::abs(yaw_);
  if (pitchNow) {
    const double step = std::clamp(pitch_, -kMaxStep, kMaxStep);
    pitch_ -= step;
    turn[0] = step;
    // The 3DS turns around its x, so world up turns the other way on its axes.
    const double angle = -step * std::numbers::pi / 180.0;
    up_ = {up_[0], up_[1] * std::cos(angle) - up_[2] * std::sin(angle),
           up_[1] * std::sin(angle) + up_[2] * std::cos(angle)};
  } else if (yaw_ != 0.0) {
    const double step = std::clamp(yaw_, -kMaxStep, kMaxStep);
    yaw_ -= step;
    turn = {up_[0] * step, up_[1] * step, up_[2] * step};
  }
  std::array<float, 3> rate{};
  bool turned = false;
  for (size_t axis = 0; axis < turn.size(); ++axis) {
    const double wanted = carry_[axis] + turn[axis] * kSamplesPerSecond * kUnitsPerDps;
    const double units = std::clamp(std::round(wanted), -32767.0, 32767.0);
    carry_[axis] = wanted - units;
    rate[axis] = static_cast<float>(units / kUnitsPerDps);
    turned = turned || units != 0.0;
  }
  still_ = turned ? 0 : still_ + 1;
  ++pastFor_;
  return rate;
}

std::optional<uint32_t> MouseAim::exactReader(const Layout &layout) {
  const std::optional<uint32_t> reader = read<uint32_t>(layout.reader);
  if (!reader || *reader == 0) {
    return std::nullopt;
  }
  // Zero play, zero drift, the accelerometer's revise and axis rotation: one byte each.
  const std::optional<uint32_t> filters = read<uint32_t>(*reader + layout.filters);
  const std::optional<float> radius = read<float>(*reader + layout.driftRadius);
  if (!filters || !radius) {
    return std::nullopt;
  }
  if (*filters != 0 || *radius != kNoDriftRadius) {
    const std::array<double, 3> scale{1.0, 1.0, 1.0};
    const bool written =
        emulator_.write(*reader + layout.filters, bytesOf(uint32_t{0})) &&
        emulator_.write(*reader + layout.driftRadius, bytesOf(kNoDriftRadius)) &&
        emulator_.write(*reader + layout.driftBias, bytesOf(std::array<float, 3>{})) &&
        emulator_.write(*reader + layout.scale, bytesOf(scale));
    if (!written) {
      return std::nullopt;
    }
  }
  return reader;
}

std::optional<uint32_t> MouseAim::playerActor(const Layout &layout) const {
  const std::optional<uint32_t> play = read<uint32_t>(layout.play);
  if (!play || *play == 0) {
    return std::nullopt;
  }
  const std::optional<uint32_t> player = read<uint32_t>(*play + layout.player);
  return player && *player != 0 ? player : std::nullopt;
}

MouseAim::Look MouseAim::lookOf(const Layout &layout, uint32_t player, bool overShoulder) const {
  const uint32_t flags = read<uint32_t>(player + layout.lookFlags).value_or(0);
  const uint32_t state = read<uint32_t>(player + layout.stateFlags).value_or(0);
  if ((flags & layout.lookFirstPerson) == 0 && !overShoulder) {
    return Look::None;
  }
  if (read<uint8_t>(layout.motionOff).value_or(1) != 0 || (state & layout.lookByPad) != 0) {
    return Look::ByPad;
  }
  const uint32_t active =
      overShoulder ? layout.lookActive & ~layout.lookFirstPerson : layout.lookActive;
  const bool follows = (flags & active) == active;
  return follows && read<uint8_t>(layout.valid).value_or(0) != 0 ? Look::ByMotion : Look::None;
}

std::array<double, 2> MouseAim::pastLimits(const Layout &layout, uint32_t player) {
  const auto angles = read<std::array<float, 2>>(layout.angles);
  const auto base = read<std::array<int16_t, 2>>(player + layout.lookBase);
  const auto focus = read<std::array<int16_t, 2>>(player + layout.focusRot);
  if (!angles || !base || !focus) {
    return {};
  }
  const bool mirrored = layout.mirrored != 0 && read<uint8_t>(layout.mirrored).value_or(0) != 0;
  const std::array<double, 2> scales{pitchScale_, mirrored ? -yawScale_ : yawScale_};
  const uint64_t frame = window_.framesShown();
  std::array<double, 2> past{};
  for (size_t axis = 0; axis < past.size(); ++axis) {
    // The look is the base plus the 3DS's angle times the scale, held inside its limits.
    const double asked = (*base)[axis] + (*angles)[axis] * scales[axis] * kBinaryAngle;
    const double held = std::remainder(asked - (*focus)[axis], 65536.0) / kBinaryAngle;
    if (std::abs(held) <= kLimitSlack) {
      followed_[axis] = frame;
    } else if (frame - followed_[axis] > kLookLag) {
      past[axis] = held / scales[axis];
    }
  }
  return past;
}

void MouseAim::update() {
  std::optional<uint32_t> reader;
  std::optional<float> yawScale;
  std::optional<float> pitchScale;
  std::optional<uint32_t> player;
  Look look = Look::None;
  bool aimed = false;
  bool aims = false;
  bool holds = false;
  if (layout_) {
    const Layout &layout = *layout_;
    reader = exactReader(layout);
    yawScale = read<float>(layout.yawScale);
    pitchScale = read<float>(layout.pitchScale);
    player = playerActor(layout);
    if (player) {
      const uint32_t inHand = read<uint8_t>(*player + layout.heldAction).value_or(0);
      holds = inHand != 0 && inHand == layout.aimsToo;
      aims = holds || (inHand >= layout.aimsFirst && inHand <= layout.aimsLast);
      // Aimed in the look, or ready to fire while targeting, where the view stays behind Link.
      const uint32_t state = read<uint32_t>(*player + layout.stateFlags).value_or(0);
      const bool overShoulder = holds && (state & layout.aimsTooAimed) == layout.aimsTooAimed;
      aimed = overShoulder || (state & layout.itemAimed) != 0;
      look = lookOf(layout, *player, overShoulder);
    }
  }
  const std::string_view before = job();
  active_ = reader && yawScale && *yawScale > 0.0F && pitchScale && *pitchScale > 0.0F && player &&
            look == Look::ByMotion;
  pad_.aimItem(aimed);
  pad_.aimByMouse(look != Look::None, aims && look == Look::None, holds);
  // The sticks are the menus' while one is up over the look, and a text box's: they choose its
  // answer, and the shooting galleries ask for another round without leaving the look.
  const bool play = link_.mode() == PadMode::Play;
  const bool sticks = active_ && play && !link_.textUp();
  if (sticks) {
    pad_.useCirclePad(CirclePadUse::Aimed);
  } else {
    pad_.useCirclePad(play && look == Look::ByPad ? CirclePadUse::Both : CirclePadUse::Game);
  }
  looking_ = !active_ && link_.looks() && play;
  if (job() != before) {
    lucent::info("z3d", "mouse {}: {} took {} by {} counts", job(), before, travel_[0], travel_[1]);
    travel_ = {};
  }
  // This runs several times a frame, so the wait is in frames shown.
  const uint64_t frame = window_.framesShown();
  if (active_ || looking_) {
    heldUntil_ = frame + kHandover;
  }
  // Fingers need no mouse, and it is free to take over with a click.
  window_.captureMouse(frame < heldUntil_ && pad_.lastDevice() != HostDevice::Touch);
  SDL_FPoint moved = window_.takeMouseMotion();
  const SDL_FPoint dragged = window_.touch().takeLook();
  // Taken on every call, so that a look does not start with what was turned before it.
  const std::array<double, 2> turned = pad_.takeGyroTurn();
  const float counts = active_ ? kAimCountsPerPoint : kCountsPerPoint;
  // A finger is the touch player's right stick, so it is inverted with the sticks.
  const InvertedLook &invert = active_ ? pad_.invertedLooks().aim : pad_.invertedLooks().camera;
  moved.x += invert.x ? -dragged.x * counts : dragged.x * counts;
  moved.y += invert.y ? -dragged.y * counts : dragged.y * counts;
  if (!looking_) {
    lookCarry_ = {};
  }
  if (!active_ || !layout_) {
    pitch_ = 0.0;
    yaw_ = 0.0;
    past_ = {};
    pastFor_ = 0;
    followed_ = {frame, frame};
    gyroTurn_ = {};
    readTo_.reset();
    move(moved.x, moved.y);
    return;
  }
  const Layout &layout = *layout_;
  yawScale_ = *yawScale;
  pitchScale_ = *pitchScale;
  const std::array<double, 2> past = pastLimits(layout, *player);
  if (std::abs(past[0] - past_[0]) > kLimitSlack || std::abs(past[1] - past_[1]) > kLimitSlack) {
    pastFor_ = 0;
  }
  past_ = past;
  if (still_ >= kSettled) {
    // Rows are the 3DS's axes in the world, whose up is y.
    if (const auto rows = read<std::array<float, 9>>(*reader + layout.direction)) {
      up_ = {(*rows)[1], (*rows)[4], (*rows)[7]};
    }
    // The game has read every sample: the 3DS comes back to the limits it went past, once.
    if (pastFor_ >= kSettled && (past_[0] != 0.0 || past_[1] != 0.0)) {
      pitch_ -= past_[0];
      yaw_ -= past_[1];
      still_ = 0;
    }
  }
  move(moved.x, moved.y);
  if (sticks) {
    gyroTurn_ = {gyroTurn_[0] + turned[0], gyroTurn_[1] + turned[1]};
    turnByPad(layout, *reader);
  } else {
    gyroTurn_ = {};
    readTo_.reset();
  }
}

} // namespace z3d::app
