// What the activity asks of a game that is being left (GameActivity.java).
#include "suspended_game.hpp"

#include <jni.h>

#include <chrono>

extern "C" JNIEXPORT void JNICALL
Java_io_github_someoneisworking_zelda3d_1revamped_GameActivity_awaitLeave(JNIEnv * /*env*/,
                                                                          jclass /*activity*/) {
  // Shorter than Android waits for an activity before it calls the app hung.
  constexpr std::chrono::milliseconds kLimit{4000};
  z3d::app::SuspendedGame::awaitLeave(kLimit);
}
