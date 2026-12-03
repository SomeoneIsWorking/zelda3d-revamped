// The pause menus' header: the game's QuestCategoryPlate made once for each tab (decomp docs/ui.md
// "Making layouts"), our tab names (menu_text.toml) in its text pane, along the title bar.
#include "pause_menu.hpp"

#include "../common/guest.hpp"
#include "menu_text.hpp"
#include "options.hpp"
#include "symbols.hpp"
#include "ui_widget.hpp"

namespace z3dmods::mm3d {
namespace {

using FindIdFn = uint32_t (*)(uintptr_t names, const char *name);
using CreateFn = void *(*)(uintptr_t manager, uint32_t id, uint32_t flags);
using SetMessageFn = int32_t (*)(void *unused, uint8_t *pane, int32_t message, int32_t, int32_t,
                                 int32_t, int32_t);
using LayoutDrawFn = void (*)(void *manager, void *layout, int32_t queue, int32_t order);

// options.toml's menu_layout choices, in order.
inline constexpr uint8_t kSingleScreen = 1;
inline constexpr const char *kTabLayout = "Joker.Main.Play.SubMenu.QuestCategoryPlate";
inline constexpr int32_t kTabText[kMenuTabCount] = {kMenuTextTabItems, kMenuTextTabMasks,
                                                    kMenuTextTabSongs, kMenuTextTabMap,
                                                    kMenuTextTabNotebook};
// The tabs' middles along the title bar, left of its day and clock; a root is its plate's middle.
inline constexpr float kTabsLeft = 28.0F;
inline constexpr float kTabPitch = 50.0F;
inline constexpr float kTabsY = 15.0F;
inline constexpr float kTabScale = 0.6F;
// The plate's width against the notebook's list, where it spans the list.
inline constexpr float kPlateScaleX = 0.22F;
// Over the title bar, which the screens queue on top queue 3.
inline constexpr int32_t kHeaderOrder = 1;

class Header {
public:
  void draw(void *manager, MenuTab selected, void *titleBar) {
    const bool shown = singleScreenMenus();
    ui::setVisible(ui::find(titleBar, "title_text_pane"), !shown);
    ui::calc(titleBar, 0.0F);
    if (!shown) {
      return;
    }
    if (!tried_) {
      tried_ = true;
      made_ = make();
    }
    if (!made_) {
      return;
    }
    for (size_t i = 0; i < kMenuTabCount; ++i) {
      ui::setVisible(plates_[i], i == static_cast<size_t>(selected));
      ui::place(ui::root(tabs_[i]), kTabsLeft + kTabPitch * static_cast<float>(i), kTabsY,
                kTabScale);
      ui::calc(tabs_[i], 0.0F);
      guest::function<LayoutDrawFn>(kLayoutDrawManagerDraw)(manager, tabs_[i], kDrawQueueTop3,
                                                            kHeaderOrder);
    }
  }

private:
  bool make() {
    const uint32_t id = guest::function<FindIdFn>(kLayoutManagerFindId)(kLayoutManager + 4,
                                                                          kTabLayout);
    if (id == kLayoutIdNone) {
      return false;
    }
    for (size_t i = 0; i < kMenuTabCount; ++i) {
      tabs_[i] = guest::function<CreateFn>(kLayoutManagerCreate)(kLayoutManager, id,
                                                                  kLayoutCreateFlags);
      if (tabs_[i] == nullptr) {
        return false;
      }
      guest::function<SetMessageFn>(kUiWidgetSetMessage)(
          nullptr, ui::find(tabs_[i], "e_category_text_pane"), kTabText[i], 0, 1, 0, 0);
      ui::setVisible(ui::find(tabs_[i], "e_category_text_g"), true);
      ui::scaleX(ui::find(tabs_[i], "category_plate_g"), kPlateScaleX);
      plates_[i] = ui::find(tabs_[i], "plate_g");
    }
    return true;
  }

  void *tabs_[kMenuTabCount] = {};
  // The plate's fill, shown on the selected tab; the others show its frame alone.
  uint8_t *plates_[kMenuTabCount] = {};
  bool tried_ = false;
  bool made_ = false;
};

constinit Header header;

} // namespace

bool singleScreenMenus() {
  return options().menuLayout == kSingleScreen;
}

void drawMenuHeader(void *manager, MenuTab selected, void *titleBar) {
  header.draw(manager, selected, titleBar);
}

} // namespace z3dmods::mm3d
