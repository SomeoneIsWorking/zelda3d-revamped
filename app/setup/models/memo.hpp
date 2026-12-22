// Values made once each, by key, whichever threads ask: rooms share their textures, and are made
// beside each other.
#pragma once

#include <map>
#include <memory>
#include <mutex>
#include <optional>

namespace z3d::setup {

template <typename Key, typename Value> class Memo {
public:
  // The key's value, made by make() when it is asked for first. It stays where it is.
  template <typename Make> const Value &get(const Key &key, const Make &make) {
    Slot *slot = nullptr;
    {
      const std::scoped_lock lock(mutex_);
      auto &held = slots_[key];
      if (!held) {
        held = std::make_unique<Slot>();
      }
      slot = held.get();
    }
    std::call_once(slot->once, [&] {
      slot->value.emplace(make());
    });
    return *slot->value;
  }

private:
  struct Slot {
    std::once_flag once;
    std::optional<Value> value;
  };
  std::mutex mutex_;
  std::map<Key, std::unique_ptr<Slot>> slots_;
};

} // namespace z3d::setup
