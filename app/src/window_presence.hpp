// Whether the app's window has a surface to present to. Android takes it away with the app and
// gives another when the app comes back; between the two the event pump waits. A desktop's never
// leaves.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <utility>

namespace z3d::app {

class WindowPresence {
public:
  // Told while its watch lives: true as the surface goes, false once there is another.
  using Changed = std::function<void(bool away)>;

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

  void set(bool away) const {
    for (const auto &[id, changed] : watches_) {
      changed(away);
    }
  }

private:
  std::map<uint64_t, Changed> watches_;
  uint64_t next_ = 0;
};

} // namespace z3d::app
