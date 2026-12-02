// A whole romfs file read the way MenuTextures_Load reads the menu's (decomp z3D.hpp).
#pragma once

namespace z3dmods::oot3d {

// The file at `path` ("rom:/..."), in the system arena: the caller frees it with freeRomFile.
void *readRomFile(const char *path);
void freeRomFile(void *data);

} // namespace z3dmods::oot3d
