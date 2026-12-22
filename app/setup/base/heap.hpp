// The memory a setup takes and gives back.
#pragma once

namespace z3d::setup {

// While it lives, a large block goes back to the system as soon as it is freed. glibc otherwise
// raises the size from which it does so to the largest block freed so far and keeps the smaller
// ones: a set's rooms and images left it holding three times what was in use. Nothing changes with
// another C library.
class HeapGivenBack {
public:
  HeapGivenBack();
  ~HeapGivenBack();
  HeapGivenBack(const HeapGivenBack &) = delete;
  HeapGivenBack &operator=(const HeapGivenBack &) = delete;
};

} // namespace z3d::setup
