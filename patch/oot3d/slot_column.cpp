// The item slots' column, drawn by the game where a screen assigns them: the item screen and the
// ocarina's song list. Its layouts are of the game's own kind, built after the item screen's: the
// item screen's column of stone at the top screen's right edge and, for each slot, the play HUD's
// ring (or the D-pad's arm) with the slot's item, its count and its label, at hud.toml's place for
// the slot on the device in use (slot_places.hpp). The ring and the labels are cells of the message
// text's prompt sheet, loaded again here, which the texture pack draws (sets/hud) and whose
// keyboard image it swaps in while the keyboard is in use. On the item screen the column replaces
// the game's own and its four buttons, whose quads go off the screen (pause_screens.cpp) with the
// items on them, their counts and their letters; the cursor stays on the grid (item_grid.cpp).
// Decomp docs/pause.md.
#include "slot_column.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "inventory_screen.hpp"
#include "item_menu_nodes.hpp"
#include "menu_layout.hpp"
#include "romfs_file.hpp"
#include "slot_link.hpp"
#include "slot_places.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's HudItemButtons_UpdateAmmo and The One Screen's Ocarina_Draw, from hooks.s.
void itemButtonsGame(void *buttons);
void topOcarinaGame();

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
    column_.create(1);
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
    column_.cell(
        0, {cells[2 * kItemMenuQuadColumn] + kColumnInset, cells[2 * kItemMenuQuadColumn + 1]},
        {sizes[2 * kItemMenuQuadColumn] - kColumnInset, sizes[2 * kItemMenuQuadColumn + 1]});
    columnWidth_ = static_cast<int32_t>(sizes[2 * kItemMenuQuadColumn]);
    columnHeight_ = static_cast<int32_t>(sizes[2 * kItemMenuQuadColumn + 1]);
    // Each ring is the ring's cell; the labels are slot n's cell, then each lone label's.
    void *slotSheet = loadRomTexture(kSlotSheet);
    rings_.sheet(slotSheet, kSlotSheetSize[0], kSlotSheetSize[1]);
    labels_.sheet(slotSheet, kSlotSheetSize[0], kSlotSheetSize[1]);
    const float cell[2] = {kSlotSheetCell, kSlotSheetCell};
    for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
      rings_.cell(kPlates + slot, {kSlotRingCell[0], kSlotRingCell[1]}, cell);
      labels_.cell(slot,
                   {static_cast<float>(kSlotLabelRow[0] + slot * kSlotSheetCell),
                    static_cast<float>(kSlotLabelRow[1])},
                   cell);
    }
    for (uint32_t plate = 0; plate < kPlates; ++plate) {
      const SlotPlate &each = kSlotPlates[plate];
      const float side[2] = {static_cast<float>(each.cell), static_cast<float>(each.cell)};
      rings_.cell(plate, {static_cast<float>(each.u), static_cast<float>(each.v)}, side);
    }
    for (uint32_t lone = 0; lone < kLoneLabels; ++lone) {
      labels_.cell(
          kSlotCount + lone,
          {static_cast<float>(kSlotLabels[lone].u), static_cast<float>(kSlotLabels[lone].v)}, cell);
    }
  }

  // Each frame of a screen it is on: every slot at its place with what it holds, at `alpha`;
  // `left` is the top screen's left edge in that screen's pixels.
  void update(float alpha, float left) {
    const volatile SlotLink &link = slotLink();
    const auto device = static_cast<HostDevice>(link.device);
    const auto offset = static_cast<int32_t>(left);
    column_.place(0, static_cast<int32_t>(left + kTopWidth) - columnWidth_, 0, columnWidth_,
                  columnHeight_);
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
      labels_.place(node, labelled ? x - label / 4 : static_cast<int32_t>(kOffScreen),
                    y - label / 4, label, label);
    }
    for (uint32_t lone = 0; lone < kLoneLabels; ++lone) {
      const SlotLabel &label = kSlotLabels[lone];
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

  // The top screen's width left of the column.
  [[nodiscard]] float spaceLeft() const {
    return kTopWidth - static_cast<float>(columnWidth_);
  }

  // Bottom to top: the column, the plates and rings, the items and their counts, the labels.
  void draw() const {
    column_.draw();
    rings_.draw();
    items_.draw();
    labels_.draw();
  }

private:
  MenuLayout column_;
  MenuLayout rings_;
  MenuLayout items_;
  MenuLayout labels_;
  int32_t columnWidth_ = 0;
  int32_t columnHeight_ = 0;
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

// The One Screen's Ocarina_Draw, overridden: its copy of the ocarina's screen on the top screen,
// and on the song list the column over it, in the top screen's pixels.
void drawTopOcarina() {
  topOcarinaGame();
  if (guest::read<int32_t>(kOcarinaScreenState) == kOcarinaScreenSongList) {
    slotColumn.update(1.0F, 0.0F);
    slotColumn.draw();
  }
}

// The One Screen's song list transform (hooks.s base_song_list_width): the list centres in the
// space left of the column rather than on the whole top screen.
float songListWidth() {
  return slotColumn.spaceLeft();
}

} // namespace z3dmods::oot3d
