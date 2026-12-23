// The end of the app when the display server it is shown by goes away.
#pragma once

#include <thread>

namespace z3d::app {

// SDL asks the app to quit when its Wayland connection is gone, and the core tells the window when
// it can present no more; both need the app's threads to go on, and the libraries on the
// connection do not all let them. This ends the app where they do not.
class DisplayLoss {
public:
  DisplayLoss() = default;
  ~DisplayLoss();
  DisplayLoss(const DisplayLoss &) = delete;
  DisplayLoss &operator=(const DisplayLoss &) = delete;
  DisplayLoss(DisplayLoss &&) = delete;
  DisplayLoss &operator=(DisplayLoss &&) = delete;

  // From here on a lost display ends the app, successfully. X11: as soon as any connection of the
  // process is found dead, the window's, SDL's second one or a Vulkan layer's: Xlib would call
  // exit() from inside whatever thread found it, and crash under the others. Wayland, whose
  // wl_display is given: once the app has had a while to quit by itself.
  void watch(void *waylandDisplay);

private:
  void watchWayland(void *display);

  std::thread thread_;
  // A pipe whose writing end closes to end the thread.
  int stop_ = -1;
};

} // namespace z3d::app
