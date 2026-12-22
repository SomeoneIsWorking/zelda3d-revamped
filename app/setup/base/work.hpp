// Setup work spread over the machine's cores. A set's rooms and scenes are made independently of
// each other, each seeded by its own path, so the set is the same however they are spread.
#pragma once

#include <cstddef>
#include <functional>
#include <iterator>
#include <future>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace z3d::setup {

// Thrown out of work the app has abandoned.
struct Abandoned : std::runtime_error {
  Abandoned() : std::runtime_error("the app is leaving") {
  }
};

// The app is leaving: work under way ends with Abandoned at its next item, and none begins again.
void abandonWork();
// Throws Abandoned once it has been.
void checkAbandoned();

// Calls work(0) to work(count - 1), each once, on every core, and returns when all are done. The
// first exception is thrown here. A call from inside such work runs its own work itself.
void forEach(size_t count, const std::function<void(size_t)> &work);

// work(item) for each item, in the items' order.
template <typename Items, typename Work> auto each(const Items &items, const Work &work) {
  using Result = std::invoke_result_t<const Work &, decltype(*std::begin(items))>;
  std::vector<Result> results(std::size(items));
  forEach(std::size(items), [&](size_t index) {
    results[index] = work(*std::next(std::begin(items), static_cast<std::ptrdiff_t>(index)));
  });
  return results;
}

// work() begun on a thread of its own; get() waits for what it returned. What it refers to must
// outlive it.
template <typename Work> auto later(Work &&work) {
  return std::async(std::launch::async, std::forward<Work>(work));
}

} // namespace z3d::setup
