#include "crash_note.hpp"

#include <array>
#include <cerrno>
#include <csignal>
#include <cstddef>

#include <fcntl.h>
#include <pthread.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef __ANDROID__
#include <execinfo.h>
#endif

namespace z3d::app::crash_note {
namespace {

struct Kind {
  int signal;
  std::string_view words;
};
constexpr std::array kKinds{Kind{SIGSEGV, "a crash: SIGSEGV"}, Kind{SIGBUS, "a crash: SIGBUS"},
                            Kind{SIGILL, "a crash: SIGILL"}, Kind{SIGFPE, "a crash: SIGFPE"},
                            Kind{SIGABRT, "a crash: SIGABRT"}};
constexpr int kReadable = 0644;
// A thread that ran out of its stack has none to say so on; the main thread gets one apart.
constexpr std::size_t kStackBytes = 65536;
#ifndef __ANDROID__
constexpr std::size_t kCalls = 48;
#endif
constexpr std::size_t kThreadName = 64;

int held = -1;
std::array<struct sigaction, kKinds.size()> before{};
alignas(std::max_align_t) std::array<std::byte, kStackBytes> stack{};

// Only what may be called inside a signal, but for the names of the calls, which come last.
void crashed(int signal, siginfo_t *info, void * /*context*/) {
  for (std::size_t i = 0; i < kKinds.size(); ++i) {
    if (kKinds.at(i).signal != signal) {
      continue;
    }
    // Whoever had the signal before gets it next: the system's own report, a core file.
    sigaction(signal, &before.at(i), nullptr);
    write(kKinds.at(i).words);
  }
  std::array<char, kThreadName> thread{};
  if (pthread_getname_np(pthread_self(), thread.data(), thread.size()) == 0) {
    write(" in the thread ");
    write(thread.data());
  }
  write("\n");
#ifndef __ANDROID__
  if (held >= 0) {
    std::array<void *, kCalls> calls{};
    backtrace_symbols_fd(calls.data(), backtrace(calls.data(), static_cast<int>(calls.size())),
                         held);
  }
#endif
  // A fault comes again by itself when this returns; a signal that was sent does not.
  if (info == nullptr || info->si_code <= 0) {
    raise(signal);
  }
}

} // namespace

std::optional<std::string> open(const std::filesystem::path &file) {
  const int opened = ::open(file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_APPEND, kReadable);
  if (opened < 0) {
    return std::nullopt;
  }
  if (flock(opened, LOCK_EX | LOCK_NB) != 0 && errno == EWOULDBLOCK) {
    ::close(opened);
    return std::nullopt;
  }
  std::string words;
  std::array<char, 4096> part{};
  for (ssize_t got = 0; (got = read(opened, part.data(), part.size())) > 0;) {
    words.append(part.data(), static_cast<std::size_t>(got));
  }
  held = opened;
  clear();
  return words;
}

void close() noexcept {
  const int opened = held;
  held = -1;
  if (opened >= 0) {
    ::close(opened);
  }
}

void write(std::string_view words) noexcept {
  if (held >= 0) {
    static_cast<void>(!::write(held, words.data(), words.size()));
  }
}

void clear() noexcept {
  if (held >= 0) {
    static_cast<void>(!ftruncate(held, 0));
  }
}

void watch() {
#ifndef __ANDROID__
  // Its first call loads a library, which a crash cannot.
  std::array<void *, 1> call{};
  backtrace(call.data(), static_cast<int>(call.size()));
#endif
  // Field by field: their order is not the same on every system.
  stack_t apart{};
  apart.ss_sp = stack.data();
  apart.ss_size = stack.size();
  sigaltstack(&apart, nullptr);
  struct sigaction action{};
  action.sa_sigaction = crashed;
  action.sa_flags = SA_SIGINFO | SA_ONSTACK;
  sigemptyset(&action.sa_mask);
  for (std::size_t i = 0; i < kKinds.size(); ++i) {
    sigaction(kKinds.at(i).signal, &action, &before.at(i));
  }
}

} // namespace z3d::app::crash_note
