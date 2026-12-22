#include "chosen_folders.hpp"

#include "base/player_storage.hpp"

#include <SDL3/SDL_system.h>
#include <common/android_utils.h>
#include <jni.h>
#include <lucent/log.h>

#include <stdexcept>
#include <string>
#include <vector>

namespace z3d::app {
namespace {

// The Java methods' own names for the folders.
const char *name(ChosenFolders::Which which) {
  return which == ChosenFolders::Which::Dumps ? "dumps" : "mods";
}

// SDL attaches the calling thread to Java and lets it go when the thread ends.
JNIEnv *environment() {
  return static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv());
}

// The local references made while it lives.
class References {
public:
  explicit References(JNIEnv *env) : env_(env) {
    constexpr jint kCount = 8;
    if (env_->PushLocalFrame(kCount) != 0) {
      throw std::runtime_error("no room for JNI references");
    }
  }
  ~References() {
    env_->PopLocalFrame(nullptr);
  }
  References(const References &) = delete;
  References &operator=(const References &) = delete;
  References(References &&) = delete;
  References &operator=(References &&) = delete;

private:
  JNIEnv *env_;
};

// A method of GameActivity's.
struct ActivityMethod {
  ActivityMethod(JNIEnv *env, const char *method, const char *signature)
      : activity(static_cast<jobject>(SDL_GetAndroidActivity())),
        id(env->GetMethodID(env->GetObjectClass(activity), method, signature)) {
    if (id == nullptr) {
      throw std::runtime_error(std::string("GameActivity has no ") + method);
    }
  }
  jobject activity;
  jmethodID id;
};

// ChosenFolders.java's files, for the setup.
class JavaStorage : public setup::ChosenStorage {
public:
  explicit JavaStorage(JNIEnv *env, jclass type)
      : type_(type), open_(env->GetStaticMethodID(type, "openContentUri",
                                                  "(Ljava/lang/String;Ljava/lang/String;)I")),
        files_(env->GetStaticMethodID(type, "files", "(Ljava/lang/String;)[Ljava/lang/String;")) {
    if (open_ == nullptr || files_ == nullptr) {
      throw std::runtime_error("ChosenFolders.java lacks a method");
    }
  }

  [[nodiscard]] int open(const std::string &file) const override {
    JNIEnv *const env = environment();
    const References references(env);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
    return env->CallStaticIntMethod(type_, open_, env->NewStringUTF(file.c_str()),
                                    env->NewStringUTF("r"));
  }

  [[nodiscard]] std::vector<std::string> files(const std::string &folder) const override {
    JNIEnv *const env = environment();
    const References references(env);
    const auto found = static_cast<jobjectArray>(
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
        env->CallStaticObjectMethod(type_, files_, env->NewStringUTF(folder.c_str())));
    std::vector<std::string> files;
    const jsize count = env->GetArrayLength(found);
    for (jsize index = 0; index < count; ++index) {
      const auto file = static_cast<jstring>(env->GetObjectArrayElement(found, index));
      const char *chars = env->GetStringUTFChars(file, nullptr);
      files.emplace_back(chars);
      env->ReleaseStringUTFChars(file, chars);
      env->DeleteLocalRef(file);
    }
    return files;
  }

private:
  jclass type_;
  jmethodID open_;
  jmethodID files_;
};

} // namespace

void ChosenFolders::open() {
  JNIEnv *const env = environment();
  const References references(env);
  const jclass found = env->FindClass("io/github/someoneisworking/zelda3d_revamped/ChosenFolders");
  if (found == nullptr) {
    throw std::runtime_error("the app has no ChosenFolders");
  }
  // Kept for the process, as the storage and the core keep it.
  const auto type = static_cast<jclass>(env->NewGlobalRef(found));
  static const JavaStorage storage(env, type);
  setup::useChosenStorage(storage);
  AndroidUtils::InitJNI(env, type);
}

void ChosenFolders::ask(Which which) {
  JNIEnv *const env = environment();
  const References references(env);
  const ActivityMethod method(env, "askFolder", "(Ljava/lang/String;)V");
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
  env->CallVoidMethod(method.activity, method.id, env->NewStringUTF(name(which)));
}

std::optional<bool> ChosenFolders::takeAnswer() {
  JNIEnv *const env = environment();
  const References references(env);
  const ActivityMethod method(env, "takeFolderAnswer", "()I");
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
  const int answer = env->CallIntMethod(method.activity, method.id);
  if (answer < 0) {
    return std::nullopt;
  }
  lucent::info("menu", "folders: the picker gave {}", answer == 1 ? "one" : "none");
  return answer == 1;
}

std::filesystem::path ChosenFolders::folder(Which which) {
  return std::string(setup::kChosen) + "chosen/" + name(which);
}

} // namespace z3d::app
