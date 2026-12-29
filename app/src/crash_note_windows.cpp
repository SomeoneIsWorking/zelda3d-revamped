#include "crash_note.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>

#include <windows.h>

namespace z3d::app::crash_note {
namespace {

constexpr std::size_t kLine = 512;

HANDLE held = INVALID_HANDLE_VALUE;
LPTOP_LEVEL_EXCEPTION_FILTER before = nullptr;

LONG WINAPI crashed(EXCEPTION_POINTERS *raised) {
  const EXCEPTION_RECORD &record = *raised->ExceptionRecord;
  // The module the address is in, and how far into it.
  HMODULE module = nullptr;
  std::array<char, MAX_PATH> name{};
  if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                             GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                         static_cast<LPCSTR>(record.ExceptionAddress), &module) != 0) {
    GetModuleFileNameA(module, name.data(), static_cast<DWORD>(name.size() - 1));
  }
  const auto offset = reinterpret_cast<std::uintptr_t>(record.ExceptionAddress) -
                      reinterpret_cast<std::uintptr_t>(module);
  std::array<char, kLine> line{};
  std::snprintf(line.data(), line.size(),
                "a crash: exception %08lX in the thread %lu at %s+0x%llX\n", record.ExceptionCode,
                GetCurrentThreadId(), name.data(), static_cast<unsigned long long>(offset));
  write(line.data());
  return before == nullptr ? EXCEPTION_CONTINUE_SEARCH : before(raised);
}

} // namespace

std::optional<std::string> open(const std::filesystem::path &file) {
  // Nobody else writes it while this process has it.
  held = CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                     OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (held == INVALID_HANDLE_VALUE) {
    return std::nullopt;
  }
  std::string words;
  std::array<char, 4096> part{};
  for (DWORD got = 0;
       ReadFile(held, part.data(), static_cast<DWORD>(part.size()), &got, nullptr) != 0 &&
       got > 0;) {
    words.append(part.data(), got);
  }
  clear();
  return words;
}

void close() noexcept {
  if (held != INVALID_HANDLE_VALUE) {
    CloseHandle(held);
    held = INVALID_HANDLE_VALUE;
  }
}

void write(std::string_view words) noexcept {
  if (held != INVALID_HANDLE_VALUE) {
    DWORD written = 0;
    WriteFile(held, words.data(), static_cast<DWORD>(words.size()), &written, nullptr);
  }
}

void clear() noexcept {
  if (held != INVALID_HANDLE_VALUE) {
    SetFilePointer(held, 0, nullptr, FILE_BEGIN);
    SetEndOfFile(held);
  }
}

void watch() {
  before = SetUnhandledExceptionFilter(crashed);
  // An exception nobody catches ends in abort(), which no filter sees.
  std::set_terminate([] {
    write("a crash: an exception nobody caught\n");
    std::abort();
  });
}

} // namespace z3d::app::crash_note
