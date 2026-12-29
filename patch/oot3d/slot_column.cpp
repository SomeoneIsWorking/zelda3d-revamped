// The item slots' column, drawn by the game where a screen assigns them: the item screen and the
// ocarina's song list. Its layouts are of the game's own kind, built after the item screen's: the
// item screen's column of stone at the view's right edge, as tall as the view, and, for each slot,
// the play HUD's ring (or the D-pad's arm) with the slot's item, its count and its label, at
// hud.toml's place for the slot on the device in use (slot_places.hpp). The ring and the labels are
// of our own prompt sheet (prompts.hpp). On the item screen the column replaces the game's own and
// its four buttons, whose quads go off the screen (pause_screens.cpp) with the items on them, their
// counts and their letters; the cursor stays on the grid (item_grid.cpp). Decomp docs/pause.md.
#include "slot_column.hpp"

#include "../common/guest.hpp"
#include "../common/view.hpp"
#include "game.hpp"
#include "inventory_screen.hpp"
#include "item_menu_nodes.hpp"
#include "menu_layout.hpp"
#include "ocarina_pages.hpp"
#include "prompts.hpp"
#include "slot_link.hpp"
#include "slot_places.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's HudItemButtons_UpdateAmmo, from hooks.s.
void itemButtonsGame(void *buttons);

namespace {

using SetIconFn = void (*)(void *layout, int32_t node, int32_t item);
using TextureGetFn = void *(*)(int32_t slot);

// Past the top screen's right edge.
inline constexpr float kOffScreen = 1000.0F;
inline constexpr int32_t kButtonNodes[] = {kItemMenuNodeI, kItemMenuNodeX, kItemMenuNodeY,
                                           kItemMenuNodeII};
// The column's cell is sampled this far inside its left edge, in its sheet's pixels: the texture
// pack's copy carries a neighbouring sprite's edge in the cell's first texels, which drew as a
// light line down the column.
inline constexpr float kColumnInset = 0.5F;
// And this far inside its top and foot, whose neighbours' edges drew as a line where its copies
// join.
inline constexpr float kColumnJoinInset = 2.0F;
// The column goes on above and below the canvas as copies of itself, every other one mirrored, so
// that they join, and to the right, under what a cutout covers, as its stone mirrored.
inline constexpr int32_t kColumnCopies = 2;
inline constexpr uint32_t kColumnRows = 2 * kColumnCopies + 1;
inline constexpr uint32_t kColumnPieces = 2 * kColumnRows;
inline constexpr float kStoneWidth = 48.0F;
// A slot's icon in its ring, as the play HUD draws it: this percent of the ring, centred.
inline constexpr int32_t kIconPercent = 68;
// A slot's label, as wide as this percent of its ring, hangs a quarter of its side off the
// ring's top left corner.
inline constexpr int32_t kLabelPercent = 46;
inline constexpr uint32_t kLoneLabels = sizeof(kSlotLabels) / sizeof(SlotLabel);
inline constexpr uint32_t kLabelQuads = kSlotCount + kLoneLabels;
// The plates draw before the rings, in their batch.
inline constexpr uint32_t kPlates = sizeof(kSlotPlates) / sizeof(SlotPlate);

// `percent` of `size`, rounded.
int32_t share(int32_t size, int32_t percent) {
  return (size * percent + 50) / 100;
}

uintptr_t quadsOf(uintptr_t layout) {
  return guest::read<uintptr_t>(layout + kHudItemButtonsQuads);
}

// A quad of a batch drawn past the screen's edge, through the offset its batch adds each frame.
void moveOff(uintptr_t batch, int32_t quad) {
  const auto offsets = guest::read<uintptr_t>(batch + kQuadBatchOffsets);
  *reinterpret_cast<volatile float *>(offsets + quad * kVec2fSize) = kOffScreen;
}

void moveAllOff(uintptr_t batch) {
  const auto count = guest::read<int32_t>(batch + kQuadBatchCount);
  for (int32_t quad = 0; quad < count; ++quad) {
    moveOff(batch, quad);
  }
}

class SlotColumn {
public:
  // After ItemMenu_Init has built the item screen's layouts.
  void build() {
    column_.create(kColumnPieces);
    rings_.create(kPlates + kSlotCount);
    items_.create(kSlotCount, MenuLayout::Counts::With);
    labels_.create(kLabelQuads);
    // The column is the item screen's cell of it, drawn at the cell's size.
    const auto screen = guest::read<uintptr_t>(kItemMenu + kItemMenuQuads);
    const auto *screenSize =
        reinterpret_cast<const volatile float *>(screen + kQuadBatchTextureSize);
    column_.sheet(guest::function<TextureGetFn>(kMenuTextureGet)(kMenuTextureItemParts),
                  screenSize[0], screenSize[1]);
    const auto *cells = reinterpret_cast<const float *>(kItemMenuQuadUvs);
    const auto *sizes = reinterpret_cast<const float *>(kItemMenuQuadUvSizes);
    const float cellLeft = cells[2 * kItemMenuQuadColumn];
    const float cellTop = cells[2 * kItemMenuQuadColumn + 1];
    columnWidth_ = sizes[2 * kItemMenuQuadColumn];
    columnHeight_ = sizes[2 * kItemMenuQuadColumn + 1];
    for (uint32_t row = 0; row < kColumnRows; ++row) {
      const bool mirrored = row % 2 != kColumnCopies % 2;
      const float inside = columnHeight_ - 2.0F * kColumnJoinInset;
      const float top = cellTop + kColumnJoinInset + (mirrored ? inside : 0.0F);
      const float height = mirrored ? -inside : inside;
      column_.cell(row, {cellLeft + kColumnInset, top}, {columnWidth_ - kColumnInset, height});
      column_.cell(kColumnRows + row, {cellLeft + columnWidth_, top}, {-kStoneWidth, height});
    }
    void *prompts = promptSheet();
    usePromptSheet(rings_, prompts);
    usePromptSheet(labels_, prompts);
    buildOcarinaButtons(prompts);
    for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
      setPrompt(rings_, kPlates + slot, kSlotRingCell[0], kSlotRingCell[1]);
    }
    for (uint32_t plate = 0; plate < kPlates; ++plate) {
      const SlotPlate &each = kSlotPlates[plate];
      setPrompt(rings_, plate, each.u, each.v, each.cell, each.cell);
    }
  }

  // Each frame of a screen it is on: every slot at its place with what it holds, at `alpha`;
  // `left` is the canvas's left edge in that screen's pixels. It lies in the view's right corner
  // as the canvas has it in its own.
  void update(float alpha, float left) {
    const volatile SlotLink &link = slotLink();
    const HostDevice device = deviceInUse();
    const auto offset = static_cast<int32_t>(left + view().toRight());
    placeColumn(static_cast<float>(offset) + kTopWidth);
    for (uint32_t node = 0; node < kSlotCount; ++node) {
      // A slot the device has no place for is drawn past the edge.
      const SlotPlace *place = nullptr;
      for (const SlotPlace &each : kSlotPlaces) {
        if (each.device == device && each.slot == node) {
          place = &each;
        }
      }
      const int32_t size = place != nullptr ? place->size : 0;
      const int32_t x = place != nullptr ? place->x + offset : static_cast<int32_t>(kOffScreen);
      const int32_t y = place != nullptr ? place->y : 0;
      const bool ringed = place != nullptr && place->ringed;
      rings_.place(kPlates + node, ringed ? x : static_cast<int32_t>(kOffScreen), y, size, size);
      const int32_t icon = share(size, kIconPercent);
      const int32_t inset = (size - icon) / 2;
      // A song's slot shows the ocarina that plays it: the HUD's icons have no songs.
      const uint8_t held = link.songs[node] != 0 ? inventoryItem(kSlotOcarina)
                                                 : static_cast<uint8_t>(link.items[node]);
      guest::function<SetIconFn>(kHudItemButtonsSetIcon)(reinterpret_cast<void *>(items_.address()),
                                                         static_cast<int32_t>(node), held);
      items_.place(node, x + inset, y + inset, icon, icon);
      items_.placeCount(node, static_cast<float>(x + inset + icon),
                        static_cast<float>(y + inset + icon), static_cast<float>(icon));
      const bool labelled = place != nullptr && place->labelled;
      const int32_t label = share(size, kLabelPercent);
      setPrompt(labels_, node, kSlotLabelRow[0] + static_cast<int32_t>(node) * kSlotSheetCell,
                kSlotLabelRow[1]);
      labels_.place(node, labelled ? x - label / 4 : static_cast<int32_t>(kOffScreen),
                    y - label / 4, label, label);
    }
    for (uint32_t lone = 0; lone < kLoneLabels; ++lone) {
      const SlotLabel &label = kSlotLabels[lone];
      setPrompt(labels_, kSlotCount + lone, label.u, label.v);
      labels_.place(kSlotCount + lone,
                    label.device == device ? label.x + offset : static_cast<int32_t>(kOffScreen),
                    label.y, label.size, label.size);
    }
    for (uint32_t plate = 0; plate < kPlates; ++plate) {
      const SlotPlate &each = kSlotPlates[plate];
      rings_.place(plate,
                   each.device == device ? each.x + offset : static_cast<int32_t>(kOffScreen),
                   each.y, each.size, each.size);
    }
    column_.fade(alpha);
    rings_.fade(alpha);
    items_.fade(alpha);
    labels_.fade(alpha);
  }

  // Its left edge, on the canvas.
  [[nodiscard]] float edge() const {
    return kTopWidth + view().toRight() - columnWidth_;
  }

  // Bottom to top: the column, the plates and rings, the items and their counts, the labels.
  void draw() const {
    column_.draw();
    rings_.draw();
    items_.draw();
    labels_.draw();
  }

private:
  // `right` is the column's right edge.
  void placeColumn(float right) const {
    // The view past it; the pixel more is what the slots' whole pixels leave.
    const float covered = view().marginX() - view().toRight() + 1.0F;
    for (uint32_t row = 0; row < kColumnRows; ++row) {
      const float top =
          static_cast<float>(static_cast<int32_t>(row) - kColumnCopies) * columnHeight_;
      column_.place(row, right - columnWidth_, top, columnWidth_, columnHeight_);
      column_.place(kColumnRows + row, right, top, covered, columnHeight_);
    }
  }

  MenuLayout column_;
  MenuLayout rings_;
  MenuLayout items_;
  MenuLayout labels_;
  float columnWidth_ = 0.0F;
  float columnHeight_ = 0.0F;
};

constinit SlotColumn slotColumn;

} // namespace

void buildSlotColumn() {
  slotColumn.build();
}

// HudItemButtons_UpdateAmmo, overridden. On the item screen's grid its button nodes go off the
// screen: the icons take their offsets in the rebuild, and a count sets its digits' own offsets
// there, so they go after it.
void updateItemButtons(void *buttons) {
  const auto layout = reinterpret_cast<uintptr_t>(buttons);
  if (layout != guest::read<uintptr_t>(kItemMenu + kItemMenuItems)) {
    itemButtonsGame(buttons);
    return;
  }
  for (const int32_t node : kButtonNodes) {
    moveOff(quadsOf(layout), node);
  }
  const auto letters = guest::read<uintptr_t>(kItemMenu + kItemMenuButtonLetters);
  moveAllOff(letters + kItemButtonLettersBatch);
  itemButtonsGame(buttons);
  for (const int32_t node : kButtonNodes) {
    const auto count =
        guest::read<uintptr_t>(layout + kHudItemButtonsCounts + node * sizeof(uint32_t));
    if (count != 0) {
      moveAllOff(guest::read<uintptr_t>(count + kHudCountQuads));
    }
  }
  // The inventory and the column fade with the screen: its Gear tab's alpha, a quad always drawn.
  const auto screen = guest::read<uintptr_t>(kItemMenu + kItemMenuQuads);
  const float alpha = quadAlpha(screen, kItemMenuQuadTabs);
  updateInventoryScreen(alpha);
  slotColumn.update(alpha, -kWideMargin);
}

void drawSlotColumn() {
  slotColumn.draw();
}

void drawSongListSlots() {
  slotColumn.update(1.0F, 0.0F);
  slotColumn.draw();
}

float songListRight() {
  return slotColumn.edge();
}

} // namespace z3dmods::oot3d
