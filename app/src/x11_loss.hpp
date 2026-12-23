// What the app does when an X server it is connected to goes away.
#pragma once

namespace z3d::app {

// From here on the app ends, quietly and successfully, once any of its X connections breaks: the
// window's, SDL's second one or a Vulkan layer's, whichever is used first. Xlib would end the
// program from inside a call on whatever thread made it, whose exit crashes under the others.
void endWithXServer();

} // namespace z3d::app
