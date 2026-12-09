// The texture pack's variants in use (the core's custom_texture_variant: variants/<name>/ in the
// pack stands in for the pack's own while it is selected). Each owner picks its own, none or one,
// and the core gets them all, joined by '+': the HUD's key icons while the keyboard is in use
// (hud.cpp), the climbing vines' cleared card while they are drawn as tubes or as ivy
// (vine_host.cpp).
#pragma once

#include "common/settings.h"

#include <array>
#include <cstddef>
#include <string>

namespace z3d::app {

enum class TextureVariantOwner : std::size_t { Hud, Vines, Count };

inline void selectTextureVariant(TextureVariantOwner owner, std::string name) {
  static std::array<std::string, static_cast<std::size_t>(TextureVariantOwner::Count)> chosen;
  std::string &mine = chosen[static_cast<std::size_t>(owner)];
  if (mine == name) {
    return;
  }
  mine = std::move(name);
  std::string joined;
  for (const std::string &one : chosen) {
    if (!one.empty()) {
      joined += (joined.empty() ? "" : "+") + one;
    }
  }
  Settings::values.custom_texture_variant = joined;
}

} // namespace z3d::app
