// A whole romfs file read the way MenuTextures_Load reads the menu's (decomp z3D.hpp).
#pragma once

namespace z3dmods::oot3d {

// The file at `path` ("rom:/..."), in the system arena: the caller frees it with freeRomFile.
void *readRomFile(const char *path);
void freeRomFile(void *data);

// A texture made from a ctxb file in memory, or from the romfs at `path`, as MenuTextures_Load
// makes the menu's: in gGfxAllocator's memory, for as long as the screens it is built with.
void *makeTexture(const void *ctxb);
void *loadRomTexture(const char *path);
// The same in `texture`, kTextureSize bytes of the patch's own, for as long as the game runs.
void makeTextureAt(void *texture, const char *path);

} // namespace z3dmods::oot3d
