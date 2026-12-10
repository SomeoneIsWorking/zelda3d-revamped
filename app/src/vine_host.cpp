#include "vine_host.hpp"

#include "emulator.hpp"
#include "link_fields.hpp"
#include "texture_variants.hpp"

#include <array>

namespace z3d::app {

VineHost::VineHost(Emulator &emulator, const std::filesystem::path &manifest) : emulator_(emulator) {
  const auto link = LinkFields::read(manifest);
  if (!link || !link->has("vine_style")) {
    return;
  }
  linked_ = true;
  styleField_ = link->at("vine_style");
  frameObservation_ = emulator_.onFrame([this] {
    update();
  });
}

VineHost::~VineHost() {
  if (linked_) {
    selectTextureVariant(TextureVariantOwner::Vines, "");
  }
}

void VineHost::update() {
  std::array<uint8_t, 1> styleBytes{};
  // A process without the patch's pages (a game still loading) shows the card.
  if (!emulator_.read(styleField_, styleBytes)) {
    styleBytes = {};
  }
  const auto style = static_cast<VineStyle>(styleBytes[0]);
  selectTextureVariant(TextureVariantOwner::Vines, style == VineStyle::Ivy ? kIvyTextureVariant : "");
}

} // namespace z3d::app
