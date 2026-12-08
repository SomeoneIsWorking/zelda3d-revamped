// A model the patch makes from a CMB of the install's romfs and draws once a frame after the
// actors, lit as the rooms are: a marker whose draw the z3d app's renderer recognises by its
// vertex arrays and draws its own way (lawn_grass.cpp, vine_walls.cpp).
#pragma once

#include <stdint.h>

namespace z3dmods::oot3d {

class MarkerModel {
public:
  // Makes the model from `path` (a "rom:/" path) the first time; nothing when the file is missing.
  void load(const char *path);

  [[nodiscard]] bool made() const {
    return model_ != nullptr;
  }

  // The GPU address of the model's vertex arrays, its positions first.
  [[nodiscard]] uint32_t vertices() const {
    return vertices_;
  }

  // Lights the model as the rooms are and queues it at the world's origin.
  void draw(uint8_t *play);

private:
  void *model_ = nullptr;
  void *lights_ = nullptr;
  uint32_t vertices_ = 0;
};

} // namespace z3dmods::oot3d
