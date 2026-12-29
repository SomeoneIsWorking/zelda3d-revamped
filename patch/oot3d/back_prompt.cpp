// The button on BACK where the pause screens' own is not (pause_menu.cpp drawBackGlyph): file
// select and what is said over a screen, the name entry with it. The game's B is part of BACK's
// art; our prompt for the device in use is drawn over it right after the screen, by the same pass,
// where BACK is and as faint. What it is drawn with is made when it is first needed and lasts as
// long as the game's state, whose end frees the memory.
#include "../common/guest.hpp"
#include "menu_canvas.hpp"
#include "menu_layout.hpp"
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
// A quad's four corners in a batch, x, y and z each.
inline constexpr uint32_t kQuadBytes = 4 * 3 * sizeof(float);

struct Corner {
  float x;
  float y;
};

// The top left corner of a quad, where it is drawn.
Corner cornerOf(uintptr_t batch, uint32_t quad) {
  const uintptr_t at = guest::read<uintptr_t>(batch + kQuadBatchDrawnCorners) + quad * kQuadBytes;
  return {guest::read<float>(at), guest::read<float>(at + sizeof(float))};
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
    if (alpha <= 0.0F) {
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
  fileChooseDrawGame();
  if (guest::read<uint32_t>(kFileChoose + kFileChooseActive) != 0) {
    backPrompt.draw(guest::read<uintptr_t>(kFileChoose + kFileChooseQuads),
                    kFileChooseQuadBackLit + kWordAfterLit);
  }
}

// Dialog_Draw, overridden (hooks.s dialog_draw). BACK is in its second batch.
void drawDialog() {
  dialogDrawGame();
  if (guest::read<int32_t>(kDialogState) != 0) {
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
