// The button on BACK where the pause screens' own is not (pause_menu.cpp drawBackGlyph): file
// select and what is said over a screen, the name entry with it. The game's B is part of BACK's
// art; our prompt for the device in use is drawn over it right after the screen, by the same pass,
// where BACK is and as faint. What it is drawn with is made when it is first needed and lasts as
// long as the game's state, whose end frees the memory.
#include "../common/guest.hpp"
#include "menu_canvas.hpp"
#include "menu_layout.hpp"
#include "menu_quads.hpp"
#include "one_screen.hpp"
#include "prompts.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The game's own, from hooks.s.
void fileChooseDrawGame();
void dialogDrawGame();
void gameStateDestroyGame(void *state);
void drawFileChoose();
void drawDialog();
void destroyGameState(void *state);

namespace {

// BACK's word and arrow, with the game's B, are one quad, lit or not: two after the lit plate's
// first.
inline constexpr uint32_t kWordAfterLit = 2;

struct Corner {
  float x;
  float y;
};

uintptr_t drawnCorners(uintptr_t batch, uint32_t quad) {
  return guest::read<uintptr_t>(batch + kQuadBatchDrawnCorners) + quad * kQuadCornersSize;
}

// The top left corner of a quad, where it is drawn.
Corner cornerOf(uintptr_t batch, uint32_t quad) {
  const uintptr_t at = drawnCorners(batch, quad);
  return {guest::read<float>(at), guest::read<float>(at + sizeof(float))};
}

// Whether a quad was taken away, all its corners in one place (menu_quads.cpp hideParked).
bool takenAway(uintptr_t batch, uint32_t quad) {
  const uintptr_t at = drawnCorners(batch, quad);
  return guest::read<float>(at) == guest::read<float>(at + kCornerSize);
}

class BackPrompt {
public:
  void forget() {
    built_ = false;
  }

  // `word` is the quad of `batch` that BACK's word is.
  void draw(uintptr_t batch, uint32_t word) {
    if (batch == 0) {
      return;
    }
    const float alpha = quadAlpha(batch, word);
    if (alpha <= 0.0F || takenAway(batch, word)) {
      return;
    }
    if (!built_) {
      layout_.create(1);
      usePromptSheet(layout_, promptSheet());
      built_ = true;
    }
    const Corner corner = cornerOf(batch, word);
    setPrompt(layout_, 0, kIconBack.u, kIconBack.v);
    layout_.place(0, corner.x + kBackButtonX - kBackButton / 2.0F,
                  corner.y + kBackButtonY - kBackButton / 2.0F, kBackButton, kBackButton);
    layout_.fade(alpha);
    layout_.draw();
  }

private:
  MenuLayout layout_;
  bool built_ = false;
};

constinit BackPrompt backPrompt;

} // namespace

// FileChoose_Draw, overridden (hooks.s file_choose_draw).
void drawFileChoose() {
  const bool up = guest::read<uint32_t>(kFileChoose + kFileChooseActive) != 0;
  if (up) {
    followFileChooseBack();
  }
  fileChooseDrawGame();
  if (up) {
    backPrompt.draw(guest::read<uintptr_t>(kFileChoose + kFileChooseQuads),
                    kFileChooseQuadBackLit + kWordAfterLit);
  }
}

// Dialog_Draw, overridden (hooks.s dialog_draw). BACK is in its second batch.
void drawDialog() {
  const int32_t state = guest::read<int32_t>(kDialogState);
  // Held there with nothing made yet while the app asks for a name (asked_name.cpp).
  if (state == kDialogStateOpens) {
    return;
  }
  const bool up = state != 0;
  if (up) {
    followDialogBack();
  }
  dialogDrawGame();
  if (up) {
    backPrompt.draw(guest::read<uintptr_t>(kDialogBatches + sizeof(uint32_t)),
                    kDialogQuadBackLit + kWordAfterLit);
  }
}

// GameState_Destroy, overridden (hooks.s state_destroy).
void destroyGameState(void *state) {
  backPrompt.forget();
  gameStateDestroyGame(state);
}

} // namespace z3dmods::oot3d
