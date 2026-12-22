#include "base/work.hpp"

#include <algorithm>
#include <atomic>
#include <exception>
#include <mutex>
#include <thread>

namespace z3d::setup {
namespace {

thread_local bool working = false;
std::atomic<bool> abandoned = false;

} // namespace

void abandonWork() {
  abandoned = true;
}

void checkAbandoned() {
  if (abandoned) {
    throw Abandoned();
  }
}

void forEach(size_t count, const std::function<void(size_t)> &work) {
  const size_t cores = std::max<size_t>(std::thread::hardware_concurrency(), 1);
  if (working || count < 2 || cores < 2) {
    for (size_t index = 0; index < count; ++index) {
      checkAbandoned();
      work(index);
    }
    return;
  }
  std::atomic<size_t> next = 0;
  std::mutex failing;
  std::exception_ptr failure;
  const auto run = [&] {
    working = true;
    for (size_t index = next++; index < count; index = next++) {
      try {
        checkAbandoned();
        work(index);
      } catch (...) {
        const std::scoped_lock lock(failing);
        if (!failure) {
          failure = std::current_exception();
        }
        next = count;
      }
    }
    working = false;
  };
  {
    // Leaving the scope waits for each.
    std::vector<std::future<void>> threads;
    threads.reserve(std::min(cores, count));
    for (size_t thread = 0; thread < std::min(cores, count); ++thread) {
      threads.push_back(std::async(std::launch::async, run));
    }
  }
  if (failure) {
    std::rethrow_exception(failure);
  }
}

} // namespace z3d::setup
