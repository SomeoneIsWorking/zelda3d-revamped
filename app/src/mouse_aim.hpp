// The mouse, or a finger dragged on the free side, in play, and the pad's sticks and the gyroscope
// in the player's hands while the game's look follows the 3DS's own (first person, an aimed item).
// There the app turns the 3DS for them, so a mouse count turns the view by kDegreesPerCount times
// the game's mouse sensitivity (PadInput::mouseScale), a stick at its own rate (stick_aim.hpp), and
// a gyroscope by the angle it turned (gyro_aim.hpp), all at once. The game adds the SDK gyroscope
// reader's direction to the look (decomp docs/motion.md); here the reader is set to integrate our
// samples as they are, and each sample is one turn around the 3DS's x (pitch) or around world up
// (yaw). Otherwise in play the mouse turns the patch's free camera by the same angle per count,
// through the slot link.
//
// The game takes the 3DS's turn once a tick, and a tick holds three samples or four, so a stick's
// turn is not a rate per sample: each tick gets the turn for its time whole, as the game has read
// the one before, and so it gets a gyroscope's. The game's circle pad is centred meanwhile: off
// centre it takes a new base for the look every tick and drops what the 3DS turned.
#pragma once

#include "emulator.hpp"
#include "pad_input.hpp"
#include "slot_link.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>

namespace z3d::app {

class GameWindow;

class MouseAim final : public GyroSource {
public:
  // View degrees per mouse count, both axes, at a sensitivity of 1.
  static constexpr double kDegreesPerCount = 0.05;

  // Mouse counts a point (GameWindow::point) of a finger's drag stands for: a third of a degree
  // for the camera, half that for an aim.
  static constexpr float kCountsPerPoint = 6.0F;
  static constexpr float kAimCountsPerPoint = 3.0F;

  // `manifest` is the game's z3d-options.json; without its "aim" the mouse stays the stylus.
  MouseAim(GameWindow &window, Emulator &emulator, PadInput &pad, SlotLink &link,
           const std::filesystem::path &manifest);
  ~MouseAim() override;
  MouseAim(const MouseAim &) = delete;
  MouseAim &operator=(const MouseAim &) = delete;
  MouseAim(MouseAim &&) = delete;
  MouseAim &operator=(MouseAim &&) = delete;

  // The mouse moved by this many counts, x right and y down: the aim while the look is active,
  // else the free camera in play; dropped otherwise.
  void move(double dx, double dy);
  // The game's look follows the gyroscope as of the last frame.
  [[nodiscard]] bool active() const {
    return active_;
  }
  // The mouse turns the free camera as of the last frame.
  [[nodiscard]] bool looking() const {
    return looking_;
  }

  std::array<float, 3> takeSample() override;

private:
  // The frames without a job after which the window lets the mouse go.
  static constexpr uint64_t kHandover = 6;

  // Guest addresses from the decomp (tools/z3dmods/aim.py).
  struct Layout {
    uint32_t reader = 0;
    // MotionState.pitch, then yaw.
    uint32_t angles = 0;
    uint32_t valid = 0;
    uint32_t yawScale = 0;
    uint32_t pitchScale = 0;
    uint32_t motionOff = 0;
    uint32_t play = 0;
    uint32_t player = 0;
    uint32_t lookFlags = 0;
    // The player's state flags, and the bit of them set while an item is aimed.
    uint32_t stateFlags = 0;
    uint32_t itemAimed = 0;
    // What the player's hands hold, a number a kind of item (the decomp's ITEM_ACTION_*), the
    // first and last of those that aim, and the one that is aimed over the shoulder for as long as
    // its button is held and goes as it is let go (Ocarina's boomerang); 0 where there is none.
    uint32_t heldAction = 0;
    uint32_t aimsFirst = 0;
    uint32_t aimsLast = 0;
    uint32_t aimsToo = 0;
    // Its bits of the state flags, all set while it is aimed.
    uint32_t aimsTooAimed = 0;
    // The bits of the look's flags that are all set while the gyroscope sets a first-person view.
    uint32_t lookActive = 0;
    // Any of these in the state flags: only the circle pad turns the look; 0 where the game has
    // none.
    uint32_t lookByPad = 0;
    // The one of them set in every first-person view, motion aiming on or off.
    uint32_t lookFirstPerson = 0;
    // The game's own option for the look's sticks, and its bits that turn each way around.
    uint32_t lookInvert = 0;
    uint32_t invertX = 0;
    uint32_t invertY = 0;
    // A byte that is set while the world is mirrored (Master Quest), which turns the 3DS's yaw
    // around; 0 where the game has none.
    uint32_t mirrored = 0;
    uint32_t lookBase = 0;
    uint32_t focusRot = 0;
    // Offsets in the reader.
    uint32_t direction = 0;
    uint32_t historyIndex = 0;
    uint32_t filters = 0;
    uint32_t driftRadius = 0;
    uint32_t driftBias = 0;
    uint32_t scale = 0;
  };

  // Once a frame: the reader's settings, whether the look is active, the window's mouse.
  void update();
  // What the mouse does now, for the log.
  [[nodiscard]] std::string_view job() const;
  // The reader's address once it integrates samples as they are.
  [[nodiscard]] std::optional<uint32_t> exactReader(const Layout &layout);
  // How a first-person view turns now, if there is one.
  enum class Look : uint8_t { None, ByMotion, ByPad };
  [[nodiscard]] Look lookOf(const Layout &layout, uint32_t player, bool overShoulder) const;
  [[nodiscard]] std::optional<uint32_t> playerActor(const Layout &layout) const;
  // Turns the view by degrees, right and down, for the 3DS's next samples.
  void turnView(const std::array<double, 2> &degrees);
  // Once the game has read the 3DS: both sticks' turn for the time since it last did, and the
  // gyroscope's.
  void turnByPad(const Layout &layout, uint32_t reader);
  // View degrees per mouse count now.
  [[nodiscard]] double degreesPerCount() const;
  // How far the 3DS has turned past each of the look's limits, in its own degrees: pitch, yaw.
  [[nodiscard]] std::array<double, 2> pastLimits(const Layout &layout, uint32_t player);
  template <typename T> [[nodiscard]] std::optional<T> read(uint32_t address) const;

  GameWindow &window_;
  Emulator &emulator_;
  PadInput &pad_;
  SlotLink &link_;
  std::optional<Layout> layout_;
  bool active_ = false;
  bool looking_ = false;
  // The shown frame the window lets the mouse go at: the game may show neither view for a few
  // frames between two.
  uint64_t heldUntil_ = 0;
  // How far the mouse went, each way counted, since it last took another job.
  std::array<double, 2> travel_{};
  // The free camera's turn rounding to whole binary angles left over: right, down.
  std::array<double, 2> lookCarry_{};
  // View degrees per degree of the 3DS, the game's own.
  double yawScale_ = 1.0;
  double pitchScale_ = 1.0;
  // Degrees the 3DS has yet to turn: around its x, and around world up.
  double pitch_ = 0.0;
  double yaw_ = 0.0;
  // pastLimits() as of the last frame, and the samples it has read the same for: a motion reset
  // leaves the game's angles a frame behind the look's base.
  std::array<double, 2> past_{};
  uint32_t pastFor_ = 0;
  // The shown frame the view was last where the 3DS pointed it: pitch, yaw.
  std::array<uint64_t, 2> followed_{};
  // World up on the 3DS's axes.
  std::array<double, 3> up_{0.0, 1.0, 0.0};
  // What rounding to the gyroscope's unit left over, per axis, in that unit.
  std::array<double, 3> carry_{};
  // The reader's place in its samples as last seen, which moves as the game reads them, and the
  // shown frame that was at.
  std::optional<uint32_t> readTo_;
  uint64_t readFrame_ = 0;
  // The gyroscope's turn of the view not handed to the 3DS yet: degrees right and down.
  std::array<double, 2> gyroTurn_{};
  // Samples since the last one that turned the 3DS.
  uint32_t still_ = 0;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
