#include "map_sheet.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {
namespace {

using TextureGetFn = void *(*)(int32_t slot);

// menu_map_parts01.ctxb's slot in gMenuTextures (the name table at 0x4D4010) and its size.
inline constexpr int32_t kSheetSlot = 7;
inline constexpr float kSheetSize[2] = {512.0F, 256.0F};

} // namespace

void MapSheet::draw(float alpha) {
  if (!built_) {
    constexpr float kWidth = kMapShownRight - kMapShownLeft;
    constexpr float kHeight = kMapShownBottom - kMapShownTop;
    layout_.create(1);
    layout_.sheet(guest::function<TextureGetFn>(kMenuTextureGet)(kSheetSlot), kSheetSize[0],
                  kSheetSize[1]);
    layout_.cell(0, {kMapShownLeft, kMapShownTop}, {kWidth, kHeight});
    layout_.place(0, kMapShownLeft, kMapShownTop, kWidth, kHeight);
    built_ = true;
  }
  layout_.fade(alpha);
  layout_.draw();
}

} // namespace z3dmods::oot3d
