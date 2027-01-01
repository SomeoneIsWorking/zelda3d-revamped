// Azahar's core as the app runs it (settings: core_settings.hpp): a game loaded on the window in an
// emulated system of its own, frames run on this thread, and
// the tools' reach into guest memory, savestates and frames.
#pragma once

#include "app_config.hpp"
#include "frame.hpp"
#include "state_stream.hpp"
#include "window_presence.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace Core {
class SectionReplay;
class System;
} // namespace Core
namespace Frontend {
class SoftwareKeyboard;
}
namespace VideoCore {
class GPU;
}

namespace z3d::app {

class GameWindow;
class WriteWatches;

// A guest store to a watched range.
struct WriteHit {
  uint32_t address;
  uint32_t size;
  uint64_t value;
  uint32_t pc;
  uint32_t lr;
};

// The emulated vblanks, the game's frame submissions (its logic ticks) and the presents to the
// window (those that showed an in-between apart) per second of real time since the last
// measurement, and real time over emulated time.
struct Pacing {
  double seconds = 0.0;
  double vblanksPerSecond = 0.0;
  double ticksPerSecond = 0.0;
  double flipsPerSecond = 0.0;
  double inBetweenFlipsPerSecond = 0.0;
  // Flips more than 1.5 and more than 2 vblanks after the one before, and the longest wait for one.
  uint32_t lateFlips = 0;
  uint32_t veryLateFlips = 0;
  double longestFlipMs = 0.0;
  // What the longest took, in milliseconds: the thread's own processor time, the wait for the
  // clock, the in-between, drawing, presenting, and draws' waits for their pipelines.
  struct Spent {
    double processor = 0.0;
    double limiter = 0.0;
    double inBetween = 0.0;
    double drawing = 0.0;
    double presenting = 0.0;
    double pipelines = 0.0;
  } longestFlip;
  // Draws that waited for a pipeline to be built, and the longest such wait.
  uint32_t pipelineWaits = 0;
  double longestPipelineWaitMs = 0.0;
  // The same of the images as the window system took them, after the queue the core hands them to.
  uint32_t lateShown = 0;
  uint32_t veryLateShown = 0;
  double longestShownMs = 0.0;
  double speed = 0.0;

  // `key=value` pairs, ticks a vblank and a flip among them.
  [[nodiscard]] std::string text() const;
};

class Emulator {
public:
  // The core's log (core_log.hpp) outlives every Emulator.
  // `language`: the console's system language as the game reads it; the user folder's own without.
  Emulator(const std::filesystem::path &rom, GameWindow &window,
           std::optional<uint8_t> language = std::nullopt);
  ~Emulator();
  Emulator(const Emulator &) = delete;
  Emulator &operator=(const Emulator &) = delete;
  Emulator(Emulator &&) = delete;
  Emulator &operator=(Emulator &&) = delete;

  // What answers when the game opens the console's keyboard; the core's own stand-in, which gives
  // the console's user name, until one is set.
  void setKeyboard(std::shared_ptr<Frontend::SoftwareKeyboard> keyboard);

  // What runFrames keeps of the last frame in frame(): nothing, both screens at the render scale,
  // or the top screen alone.
  enum class Capture : uint8_t { None, Screens, Top };
  // Runs until the renderer has ended `count` more frames.
  void runFrames(uint64_t count, Capture capture);
  [[nodiscard]] uint64_t framesRun() const;
  // An observer of frames, removed when its observation goes.
  class Observation {
  public:
    Observation() = default;
    Observation(Emulator &emulator, uint64_t id) : emulator_(&emulator), id_(id) {
    }
    ~Observation() {
      reset();
    }
    Observation(const Observation &) = delete;
    Observation &operator=(const Observation &) = delete;
    Observation(Observation &&other) noexcept
        : emulator_(std::exchange(other.emulator_, nullptr)), id_(other.id_) {
    }
    Observation &operator=(Observation &&other) noexcept {
      if (this != &other) {
        reset();
        emulator_ = std::exchange(other.emulator_, nullptr);
        id_ = other.id_;
      }
      return *this;
    }

  private:
    void reset();

    Emulator *emulator_ = nullptr;
    uint64_t id_ = 0;
  };
  // Each is called as runFrames goes, at least once a frame, in the order they were added, while
  // its observation lives.
  [[nodiscard]] Observation onFrame(std::function<void()> observer);
  // The same, but once for each frame shown, right after it: for what only the next one shows.
  [[nodiscard]] Observation onFrameShown(std::function<void()> observer);

  // False when any page of the range is unmapped in the running process.
  [[nodiscard]] bool read(uint32_t address, std::span<uint8_t> out) const;
  [[nodiscard]] bool write(uint32_t address, std::span<const uint8_t> data);

  // Where the process image (code, data, .bss) starts.
  static constexpr uint32_t kImageBase = 0x00100000;
  // The game's code as its loader reads it (a set's code.bin included) before any code patch,
  // padded with zeros to the size of the running process image.
  [[nodiscard]] std::vector<uint8_t> unpatchedImage() const;
  // After code was written: the CPU drops what it translated.
  void codeChanged();
  void codeChanged(uint32_t address, size_t size);

  // The console's system language as the game reads it (the CFG module's number: 1 English,
  // 2 French, 5 Spanish).
  [[nodiscard]] uint8_t systemLanguage() const;

  [[nodiscard]] std::optional<std::vector<uint8_t>> saveState();
  // saveState in two halves: settle() steps until a state is safe to take, on the window's
  // thread; serializeState() then takes it on any thread, while nothing else steps this emulator.
  [[nodiscard]] bool settle();
  [[nodiscard]] bool settle(std::chrono::steady_clock::time_point until);
  [[nodiscard]] std::optional<std::vector<uint8_t>> serializeState();
  [[nodiscard]] bool loadState(std::vector<uint8_t> state);
  // The state, once settled, as it is made and not compressed: a few hundred megabytes, mostly
  // zeros, that are held nowhere. Throws what `put` throws.
  void writeState(PutBytes put);
  // Loads what writeState gave. False when this core refuses it, and whenever it fails; the
  // emulator may then no longer be run.
  [[nodiscard]] bool readState(GetBytes get);
  // How many states were loaded, or tried: each leaves a new renderer, without what the old one was
  // given to draw.
  [[nodiscard]] uint32_t loads() const {
    return loads_;
  }

  [[nodiscard]] const Frame &frame() const {
    return frame_;
  }

  // The core's draw-section replay owner (frame_interpolation.hpp).
  [[nodiscard]] Core::SectionReplay &sectionReplay();
  // The TLS address of the guest thread running now (in a section's handler, the section's), or 0.
  [[nodiscard]] uint32_t runningThreadTls() const;
  [[nodiscard]] VideoCore::GPU &gpu();
  [[nodiscard]] Pacing takePacing();
  // The sound goes where the core's settings say from now on.
  void setSound();
  // The sound pressed together at its own pitch, for a game that runs faster; else as the core's
  // settings say.
  void stretchSound(bool faster);
  // The next flip is counted from nothing: the game was held.
  void restartFlips();
  // Physical memory (FCRAM, VRAM) as the GPU path reads and writes it; empty where unbacked.
  [[nodiscard]] std::span<const uint8_t> physical(uint32_t address, uint32_t size);

  [[nodiscard]] bool watchWrites(uint32_t address, uint32_t size);
  void clearWatches();
  // Hits since the last call, oldest first.
  [[nodiscard]] std::vector<WriteHit> takeHits();

private:
  // The core reaches the system it works on through Core::System::GetInstance.
  void makeCurrent();
  void step();
  // Gives up the window's surface and the sound while the app is away, and takes them again.
  void setAway(bool away);

  std::chrono::steady_clock::time_point pacedSince_ = std::chrono::steady_clock::now();
  std::unique_ptr<Core::System> owned_;
  Core::System &system_;
  GameWindow &window_;
  Frame frame_;
  std::vector<uint32_t> captureRows_;
  std::unique_ptr<WriteWatches> watches_;
  // By the order they were added.
  struct FrameObserver {
    std::function<void()> call;
    bool shownOnly;
  };
  [[nodiscard]] Observation observe(FrameObserver observer);
  std::map<uint64_t, FrameObserver> frameObservers_;
  uint64_t nextObserver_ = 0;
  uint32_t loads_ = 0;
  // One state is made at a time: a bug report's is made on a thread of its own.
  std::mutex serializing_;
  WindowPresence::Watch presence_;
};

// The window lent to a screen drawn over a running game: until the loan ends the core neither
// presents to it nor holds a swapchain on it, so the screen's renderer is its only presenter.
class WindowLoan {
public:
  explicit WindowLoan(Emulator &emulator);
  ~WindowLoan();
  WindowLoan(const WindowLoan &) = delete;
  WindowLoan &operator=(const WindowLoan &) = delete;
  WindowLoan(WindowLoan &&) = delete;
  WindowLoan &operator=(WindowLoan &&) = delete;
};

} // namespace z3d::app
