// The target arrow turned at an in-between's place (decomp/oot3d "The target arrow"):
// Matrix_RotateY overridden, Target_Draw's turn of the arrow led by the in-between's fraction of a
// tick's step.
#include "../common/target_arrow.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's Matrix_RotateY, from hooks.s.
void rotateYGame(void *matrix, float radians, int32_t mode) __attribute__((pcs("aapcs-vfp")));

// Matrix_RotateY, overridden.
__attribute__((pcs("aapcs-vfp"))) void rotateY(void *matrix, float radians, int32_t mode) {
  const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
  if (caller == kTargetDraw + kArrowTurnCall + 4) {
    radians += targetArrowLead(kArrowTurnStep);
  }
  rotateYGame(matrix, radians, mode);
}

} // namespace z3dmods::oot3d
