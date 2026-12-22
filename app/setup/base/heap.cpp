#include "base/heap.hpp"

#include <cstdlib>

#ifdef __GLIBC__
#include <malloc.h>
#endif

namespace z3d::setup {

#ifdef __GLIBC__
namespace {

constexpr int kSetupBlock = 256 * 1024;
// The free end of a heap that goes back.
constexpr int kSetupEnd = 128 * 1024;
// Where glibc's own moving size ends (DEFAULT_MMAP_THRESHOLD_MAX of a 64-bit system), and twice
// that at a heap's end, as it pairs them. A size once set no longer moves, so the game that runs
// next gets the one it would have come to.
constexpr int kUsualBlock = 32 * 1024 * 1024;

} // namespace

HeapGivenBack::HeapGivenBack() {
  mallopt(M_MMAP_THRESHOLD, kSetupBlock);
  mallopt(M_TRIM_THRESHOLD, kSetupEnd);
}

HeapGivenBack::~HeapGivenBack() {
  mallopt(M_MMAP_THRESHOLD, kUsualBlock);
  mallopt(M_TRIM_THRESHOLD, 2 * kUsualBlock);
  malloc_trim(0);
}
#else
HeapGivenBack::HeapGivenBack() = default;
HeapGivenBack::~HeapGivenBack() = default;
#endif

} // namespace z3d::setup
