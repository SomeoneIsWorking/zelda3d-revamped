// What the activity asks of a game that is being left (GameActivity.java).
#include "suspended_game.hpp"

#include <jni.h>

#include <chrono>

extern "C" JNIEXPORT jboolean JNICALL
Java_io_github_someoneisworking_zelda3d_1revamped_GameActivity_awaitLeave(JNIEnv * /*env*/,
                                                                          jclass /*activity*/,
                                                                          jint limitMs) {
  const std::chrono::milliseconds limit{limitMs};
  return z3d::app::SuspendedGame::awaitLeave(limit) ? JNI_TRUE : JNI_FALSE;
}
