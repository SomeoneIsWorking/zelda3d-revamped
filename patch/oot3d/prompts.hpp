// Our sheet of button prompts (sets/hud/oot3d-prompts.json): each prompt once a device, drawn by
// the setup (app/setup/imaging/prompt_sheet.hpp) and picked here by the device in use. What the
// game draws a prompt with is overridden to use it (message_prompts.cpp, ocarina_letters.cpp,
// back_prompt.cpp), and our own screens draw from it, so no texture is swapped.
#pragma once

#include "menu_layout.hpp"
#include "prompt_sheet.hpp"
#include "slot_link.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// A place in our sheet, in its pixels.
struct PromptCorner {
  float u;
  float v;
};

HostDevice deviceInUse();
// The cell of a prompt's that shows what is in use, from its first: whose pictures are drawn now.
int32_t promptColumn();
// Our prompt for the one that the message text's sheet (message/parts.ctxb) has at (u, v), whose
// places are the prompts' names, for the device in use; a cell of nothing where ours has none.
PromptCorner promptCorner(int32_t u, int32_t v);
// Whether our sheet has one for it.
bool hasPrompt(int32_t u, int32_t v);
// Our sheet as a texture: one for everything that draws from it, read from the game's files at the
// first asking and kept.
void *promptSheet();
// `layout`'s quads drawn from `sheet`, promptSheet().
void usePromptSheet(const MenuLayout &layout, void *sheet);
// Quad `quad` of a layout that has the sheet: the prompt at (u, v), `width` by `height` of its
// pixels.
void setPrompt(const MenuLayout &layout, uint32_t quad, int32_t u, int32_t v,
               float width = kPromptSheetCell, float height = kPromptSheetCell);

} // namespace z3dmods::oot3d
