// What becomes of the surface the app's window presents to. Android takes it away with the app and
// gives another when the app comes back; between the two the event pump waits. A desktop's never
// leaves.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <utility>

namespace z3d::app {

enum class SurfaceChange : uint8_t {
  // It goes: nothing may present until there is another.
  Away,
  // It is gone for everyone, and the sound is off: what is to be kept is written now, since the
  // system may end the app from here on.
  Left,
  Back,
  // An SDL renderer on the window was made again, and every texture it had is gone.
  RendererRemade,
};

class WindowPresence {
public:
  // Told while its watch lives.
  using Changed = std::function<void(SurfaceChange change)>;

  class Watch {
  public:
    Watch(WindowPresence &presence, uint64_t id) : presence_(presence), id_(id) {
    }
    ~Watch() {
      presence_.watches_.erase(id_);
    }
    Watch(const Watch &) = delete;
    Watch &operator=(const Watch &) = delete;
    Watch(Watch &&) = delete;
    Watch &operator=(Watch &&) = delete;

  private:
    WindowPresence &presence_;
    uint64_t id_;
  };
  [[nodiscard]] Watch watch(Changed changed) {
    const uint64_t id = next_++;
    watches_.emplace(id, std::move(changed));
    return {*this, id};
  }

  void tell(SurfaceChange change) const {
    for (const auto &[id, changed] : watches_) {
      changed(change);
    }
  }

private:
  std::map<uint64_t, Changed> watches_;
  uint64_t next_ = 0;
};

} // namespace z3d::app
