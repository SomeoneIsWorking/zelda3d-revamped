#include "prompts.hpp"

#include "../common/guest.hpp"
#include "romfs_file.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
namespace {

// Where the setup puts it (app/setup/imaging/prompt_sheet.cpp).
inline constexpr char kSheetPath[] = "rom:/prompts/sheet.ctxb";
// A Texture of the game's.
alignas(4) constinit uint8_t sheetTexture[kTextureSize] = {};
constinit bool sheetLoaded = false;

uint8_t namedCell(int32_t u, int32_t v) {
  const int32_t column = u / kPromptSheetCell;
  const int32_t row = v / kPromptSheetCell;
  return u >= 0 && v >= 0 && column < kPromptNameColumns && row < kPromptNameRows
             ? kPromptCells[row * kPromptNameColumns + column]
             : kPromptNone;
}

} // namespace

HostDevice deviceInUse() {
  return static_cast<HostDevice>(slotLink().device);
}

int32_t promptColumn() {
  const HostDevice device = deviceInUse();
  return device == HostDevice::Pad && static_cast<PadArt>(slotLink().pad_art) == PadArt::PlayStation
             ? kPromptPlayStation
             : static_cast<int32_t>(device);
}

bool hasPrompt(int32_t u, int32_t v) {
  return namedCell(u, v) != kPromptNone;
}

PromptCorner promptCorner(int32_t u, int32_t v) {
  int32_t cell = namedCell(u, v);
  if (cell < kPromptShared) {
    cell += promptColumn();
  }
  return {static_cast<float>(cell % kPromptSheetColumns * kPromptSheetCell),
          static_cast<float>(cell / kPromptSheetColumns * kPromptSheetCell)};
}

void *promptSheet() {
  if (!sheetLoaded) {
    makeTextureAt(sheetTexture, kSheetPath);
    sheetLoaded = true;
  }
  return sheetTexture;
}

void usePromptSheet(const MenuLayout &layout, void *sheet) {
  layout.sheet(sheet, kPromptSheetSize[0], kPromptSheetSize[1]);
}

void setPrompt(const MenuLayout &layout, uint32_t quad, int32_t u, int32_t v, float width,
               float height) {
  const PromptCorner corner = promptCorner(u, v);
  layout.cell(quad, {corner.u, corner.v}, {width, height});
}

} // namespace z3dmods::oot3d
