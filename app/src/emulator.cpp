#include "emulator.hpp"

#include "game_window.hpp"

#include "audio_core/dsp_interface.h"
#include "audio_core/sink_details.h"
#include "common/settings.h"
#include "core/arm/arm_interface.h"
#include "core/core.h"
#include "core/frontend/applets/default_applets.h"
#include "core/frontend/framebuffer_layout.h"
#include "core/frontend/image_interface.h"
#include "core/hle/kernel/kernel.h"
#include "core/hle/kernel/process.h"
#include "core/hle/kernel/thread.h"
#include "core/hle/service/cfg/cfg.h"
#include "core/loader/loader.h"
#include "core/memory.h"
#include "core/section_replay.h"
#include "video_core/gpu.h"
#include "video_core/renderer_base.h"

#include <lucent/log.h>
#include <lucent/text.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <format>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <string>

namespace z3d::app {
namespace {

// The longest a savestate waits on the guest's file I/O before giving up.
constexpr auto kAsyncDrainLimit = std::chrono::seconds(5);
std::shared_ptr<Kernel::Process> runningProcess(Core::System &system) {
  if (!system.IsPoweredOn()) {
    return nullptr;
  }
  return system.Kernel().GetCurrentProcess();
}

bool mapped(Core::System &system, const Kernel::Process &process, uint32_t address, uint32_t size) {
  if (size == 0 || address + size < address) {
    return false;
  }
  for (uint64_t page = address & ~Memory::CITRA_PAGE_MASK; page < uint64_t{address} + size;
       page += Memory::CITRA_PAGE_SIZE) {
    if (!system.Memory().IsValidVirtualAddress(process, static_cast<VAddr>(page))) {
      return false;
    }
  }
  return true;
}

// The top screen's picture alone, `scale` pixels to one of the top screen's.
Layout::FramebufferLayout topLayout(const ViewSize &view, float scale) {
  Layout::FramebufferLayout layout = Layout::SingleFrameLayout(
      static_cast<uint32_t>(std::lround(view.width * scale)),
      static_cast<uint32_t>(std::lround(view.height * scale)), false, false);
  // The core fits a 5:3 picture into it; the view takes all of it.
  layout.top_screen = {0, 0, layout.width, layout.height};
  return layout;
}

} // namespace

// Guest stores to watched ranges, through the fork's memory write observer.
class WriteWatches {
public:
  explicit WriteWatches(Core::System &system) : system_(system) {
  }
  ~WriteWatches() {
    clear();
  }
  WriteWatches(const WriteWatches &) = delete;
  WriteWatches &operator=(const WriteWatches &) = delete;
  WriteWatches(WriteWatches &&) = delete;
  WriteWatches &operator=(WriteWatches &&) = delete;

  bool add(uint32_t address, uint32_t size) {
    const auto process = runningProcess(system_);
    if (!process || size == 0) {
      return false;
    }
    system_.Memory().RegisterWatchpoint(*process, address, size);
    ranges_.push_back({address, size});
    system_.Memory().SetWriteObserver([this](VAddr vaddr, u32 width, u64 value) {
      onWrite(vaddr, width, value);
    });
    return true;
  }

  void clear() {
    if (const auto process = runningProcess(system_)) {
      for (const Range &range : ranges_) {
        system_.Memory().UnregisterWatchpoint(*process, range.start, range.size);
      }
    }
    ranges_.clear();
    system_.Memory().SetWriteObserver({});
  }

  std::vector<WriteHit> take() {
    return std::exchange(hits_, {});
  }

private:
  struct Range {
    uint32_t start;
    uint32_t size;
  };

  void onWrite(VAddr vaddr, u32 width, u64 value) {
    for (const Range &range : ranges_) {
      if (vaddr < range.start + range.size && range.start < vaddr + width) {
        auto &cpu = system_.GetRunningCore();
        hits_.push_back({vaddr, width, value, cpu.GetPC(), cpu.GetReg(14)});
        return;
      }
    }
  }

  Core::System &system_;
  std::vector<Range> ranges_;
  std::vector<WriteHit> hits_;
};

Emulator::Emulator(const std::filesystem::path &rom, GameWindow &window,
                   std::optional<uint8_t> language)
    : owned_(std::make_unique<Core::System>()), system_(*owned_), window_(window),
      presence_(window.presence().watch([this](SurfaceChange change) {
        if (change == SurfaceChange::Away || change == SurfaceChange::Back) {
          setAway(change == SurfaceChange::Away);
        }
      })) {
  window_.awaitSurface();
  makeCurrent();
  Frontend::RegisterDefaultApplets(system_);
  system_.RegisterImageInterface(std::make_shared<Frontend::ImageInterface>());
  const Core::System::ResultStatus status = system_.Load(window_, lucent::text::utf8(rom));
  if (status != Core::System::ResultStatus::Success) {
    const std::string details = system_.GetStatusDetails();
    throw std::runtime_error("cannot load " + rom.string() + " (status " +
                             std::to_string(static_cast<int>(status)) + ") " + details);
  }
  if (language) {
    // Before the game's first instruction; not written to the NAND.
    Service::CFG::GetModule(system_)->SetSystemLanguage(
        static_cast<Service::CFG::SystemLanguage>(*language));
  }
  system_.RegisterCoreLoopThreadId();
  watches_ = std::make_unique<WriteWatches>(system_);
}

void Emulator::setKeyboard(std::shared_ptr<Frontend::SoftwareKeyboard> keyboard) {
  system_.RegisterSoftwareKeyboard(std::move(keyboard));
}

uint8_t Emulator::systemLanguage() const {
  return static_cast<uint8_t>(Service::CFG::GetModule(system_)->GetSystemLanguage());
}

Emulator::~Emulator() {
  makeCurrent();
  watches_.reset();
  system_.Shutdown();
  Core::System::MakeCurrent(nullptr);
}

void Emulator::makeCurrent() {
  Core::System::MakeCurrent(&system_);
}

void Emulator::setAway(bool away) {
  if (!system_.IsPoweredOn()) {
    return;
  }
  VideoCore::RendererBase &renderer = system_.GPU().Renderer();
  if (away) {
    renderer.ReleaseWindow();
    system_.DSP().SetSink(AudioCore::SinkType::Null, "");
    return;
  }
  renderer.NotifySurfaceChanged(false);
  setSound();
}

void Emulator::setSound() {
  system_.DSP().SetSink(Settings::values.output_type.GetValue(),
                        Settings::values.output_device.GetValue());
}

void Emulator::stretchSound(bool faster) {
  system_.DSP().EnableStretching(faster || Settings::values.enable_audio_stretching.GetValue());
}

void Emulator::step() {
  const Core::System::ResultStatus status = system_.RunLoop();
  if (status != Core::System::ResultStatus::Success) {
    throw std::runtime_error("core stopped (status " + std::to_string(static_cast<int>(status)) +
                             ") " + system_.GetStatusDetails());
  }
}

void Emulator::runFrames(uint64_t count, Capture capture) {
  makeCurrent();
  const uint64_t target = window_.framesShown() + count;
  while (window_.framesShown() < target) {
    if (capture != Capture::None && window_.framesShown() + 1 == target) {
      const uint32_t scale = system_.GPU().Renderer().GetResolutionScaleFactor();
      const Layout::FramebufferLayout layout =
          capture == Capture::Top ? topLayout(window_.view(), static_cast<float>(scale))
                                  : Layout::FrameLayoutFromResolutionScale(scale);
      captureRows_.assign(static_cast<size_t>(layout.width) * layout.height, 0);
      system_.GPU().Renderer().RequestScreenshot(
          captureRows_.data(),
          [this, layout](bool) {
            frame_.storeRows(std::move(captureRows_), {layout.width, layout.height});
          },
          layout);
      capture = Capture::None;
    }
    const uint64_t shown = window_.framesShown();
    step();
    const bool showed = window_.framesShown() != shown;
    if (showed) {
      window_.pumpGame();
    }
    for (const auto &[id, observer] : frameObservers_) {
      if (showed || !observer.shownOnly) {
        observer.call();
      }
    }
  }
}

Emulator::Observation Emulator::onFrame(std::function<void()> observer) {
  return observe({std::move(observer), false});
}

Emulator::Observation Emulator::onFrameShown(std::function<void()> observer) {
  return observe({std::move(observer), true});
}

Emulator::Observation Emulator::observe(FrameObserver observer) {
  const uint64_t id = nextObserver_++;
  frameObservers_.emplace(id, std::move(observer));
  return {*this, id};
}

void Emulator::Observation::reset() {
  if (emulator_ != nullptr) {
    emulator_->frameObservers_.erase(id_);
    emulator_ = nullptr;
  }
}

uint64_t Emulator::framesRun() const {
  return window_.framesShown();
}

bool Emulator::read(uint32_t address, std::span<uint8_t> out) const {
  const auto process = runningProcess(system_);
  const auto size = static_cast<uint32_t>(out.size());
  if (!process || !mapped(system_, *process, address, size)) {
    return false;
  }
  system_.Memory().ReadBlock(*process, address, out.data(), size);
  return true;
}

bool Emulator::write(uint32_t address, std::span<const uint8_t> data) {
  const auto process = runningProcess(system_);
  const auto size = static_cast<uint32_t>(data.size());
  if (!process || !mapped(system_, *process, address, size)) {
    return false;
  }
  system_.Memory().WriteBlock(*process, address, data.data(), size);
  return true;
}

std::vector<uint8_t> Emulator::unpatchedImage() const {
  std::vector<uint8_t> image;
  const auto process = runningProcess(system_);
  if (!process || system_.GetAppLoader().ReadCode(image) != Loader::ResultStatus::Success) {
    return {};
  }
  uint32_t end = kImageBase;
  while (mapped(system_, *process, end, Memory::CITRA_PAGE_SIZE)) {
    end += Memory::CITRA_PAGE_SIZE;
  }
  image.resize(std::max<size_t>(image.size(), end - kImageBase));
  return image;
}

void Emulator::codeChanged(uint32_t address, size_t size) {
  system_.InvalidateCacheRange(address, size);
}

void Emulator::codeChanged() {
  for (uint32_t core = 0; core < system_.GetNumCores(); ++core) {
    system_.GetCore(core).ClearInstructionCache();
  }
}

// Savestates are unsafe while kernel async operations (file I/O) are in flight or a draw section
// runs inside a replay window.
bool Emulator::settle() {
  return settle(std::chrono::steady_clock::now() + kAsyncDrainLimit);
}

bool Emulator::settle(std::chrono::steady_clock::time_point until) {
  makeCurrent();
  while (system_.KernelRunning() &&
         (system_.Kernel().AreAsyncOperationsPending() || system_.Replay().WindowOpen())) {
    if (std::chrono::steady_clock::now() > until) {
      lucent::warn("emulator", "guest file I/O still pending");
      return false;
    }
    step();
  }
  return true;
}

std::optional<std::vector<uint8_t>> Emulator::saveState() {
  if (!settle()) {
    return std::nullopt;
  }
  return serializeState();
}

std::optional<std::vector<uint8_t>> Emulator::serializeState() {
  makeCurrent();
  const std::lock_guard lock(serializing_);
  try {
    return system_.SaveStateBuffer();
  } catch (const std::exception &error) {
    lucent::warn("emulator", "savestate failed: {}", error.what());
    return std::nullopt;
  }
}

bool Emulator::loadState(std::vector<uint8_t> state) {
  if (!settle()) {
    return false;
  }
  watches_->clear();
  ++loads_;
  try {
    return system_.LoadStateBuffer(std::move(state));
  } catch (const std::exception &error) {
    lucent::warn("emulator", "loadstate failed: {}", error.what());
    return false;
  }
}

void Emulator::writeState(PutBytes put) {
  makeCurrent();
  const std::lock_guard lock(serializing_);
  PutStream bytes(std::move(put));
  std::ostream out(&bytes);
  system_.WriteState(out);
  bytes.flush();
}

bool Emulator::readState(GetBytes get) {
  if (!settle()) {
    return false;
  }
  watches_->clear();
  ++loads_;
  GetStream bytes(std::move(get));
  std::istream in(&bytes);
  try {
    return system_.ReadState(in);
  } catch (const std::exception &error) {
    lucent::warn("emulator", "loadstate failed: {}", error.what());
    return false;
  }
}

Core::SectionReplay &Emulator::sectionReplay() {
  return system_.Replay();
}

uint32_t Emulator::runningThreadTls() const {
  const Kernel::Thread *thread = system_.Kernel().GetCurrentThreadManager().GetCurrentThread();
  return thread != nullptr ? thread->GetTLSAddress() : 0;
}

VideoCore::GPU &Emulator::gpu() {
  return system_.GPU();
}

WindowLoan::WindowLoan(Emulator &emulator) {
  Settings::values.present_to_window = false;
  emulator.gpu().Renderer().ReleaseWindow();
}

WindowLoan::~WindowLoan() {
  // The game's next frame makes its swapchain again.
  Settings::values.present_to_window = true;
}

std::string Pacing::text() const {
  const auto per = [](double part, double whole) {
    return whole > 0.0 ? part / whole : 0.0;
  };
  return std::format(
      "seconds={:.3f} vblanks_per_second={:.3f} ticks_per_second={:.3f} "
      "ticks_per_vblank={:.3f} flips_per_second={:.3f} in_between_flips_per_second={:.3f} "
      "ticks_per_flip={:.3f} late_flips={} very_late_flips={} longest_flip_ms={:.1f} "
      "late_shown={} very_late_shown={} longest_shown_ms={:.1f} speed={:.3f} "
      "pipeline_waits={} longest_pipeline_wait_ms={:.1f} longest_flip_processor_ms={:.1f} "
      "longest_flip_limiter_ms={:.1f} longest_flip_in_between_ms={:.1f} "
      "longest_flip_drawing_ms={:.1f} longest_flip_presenting_ms={:.1f} "
      "longest_flip_pipelines_ms={:.1f}",
      seconds, vblanksPerSecond, ticksPerSecond, per(ticksPerSecond, vblanksPerSecond),
      flipsPerSecond, inBetweenFlipsPerSecond, per(ticksPerSecond, flipsPerSecond), lateFlips,
      veryLateFlips, longestFlipMs, lateShown, veryLateShown, longestShownMs, speed, pipelineWaits,
      longestPipelineWaitMs, longestFlip.processor, longestFlip.limiter, longestFlip.inBetween,
      longestFlip.drawing, longestFlip.presenting, longestFlip.pipelines);
}

void Emulator::restartFlips() {
  system_.perf_stats->RestartPresentIntervals();
}

Pacing Emulator::takePacing() {
  constexpr double kMsPerSecond = 1000.0;
  const auto now = std::chrono::steady_clock::now();
  const Core::PerfStats::Results stats = system_.GetAndResetPerfStats();
  const auto ms = [](auto spent) {
    return std::chrono::duration<double, std::milli>(spent).count();
  };
  Pacing pacing{
      .seconds = std::chrono::duration<double>(now - pacedSince_).count(),
      .vblanksPerSecond = stats.system_fps,
      .ticksPerSecond = stats.game_fps,
      .flipsPerSecond = stats.window_present_fps,
      .inBetweenFlipsPerSecond = stats.in_between_present_fps,
      .lateFlips = stats.late_presents,
      .veryLateFlips = stats.very_late_presents,
      .longestFlipMs = stats.longest_present_interval * kMsPerSecond,
      .longestFlip = {.processor = ms(stats.longest_present.processor),
                      .limiter = ms(stats.longest_present.limiter),
                      .inBetween = ms(stats.longest_present.replay),
                      .drawing = ms(stats.longest_present.gpu),
                      .presenting = ms(stats.longest_present.swap),
                      .pipelines = ms(stats.longest_present.pipelines)},
      .pipelineWaits = stats.pipeline_waits,
      .longestPipelineWaitMs = stats.longest_pipeline_wait * kMsPerSecond,
      .lateShown = stats.late_shown,
      .veryLateShown = stats.very_late_shown,
      .longestShownMs = stats.longest_shown_interval * kMsPerSecond,
      .speed = stats.emulation_speed,
  };
  pacedSince_ = now;
  return pacing;
}

std::span<const uint8_t> Emulator::physical(uint32_t address, uint32_t size) {
  const uint8_t *first = system_.Memory().GetPhysicalPointer(address);
  const uint8_t *last = system_.Memory().GetPhysicalPointer(address + size - 1);
  if (first == nullptr || last != first + size - 1) {
    return {};
  }
  return {first, size};
}

bool Emulator::watchWrites(uint32_t address, uint32_t size) {
  return watches_->add(address, size);
}

void Emulator::clearWatches() {
  watches_->clear();
}

std::vector<WriteHit> Emulator::takeHits() {
  return watches_->take();
}

} // namespace z3d::app
