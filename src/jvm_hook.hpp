#pragma once
#include <jni.h>
#include <jvmti.h>
#include <atomic>

namespace onyx {


class JvmHook {
public:


    static constexpr int max_targets = 64;


    struct Target { const char* name; jclass klass; };

    bool install(JavaVM* vm, JNIEnv* env, const Target* targets, int count,
                 const JNINativeMethod* natives, int native_count, bool activate = true);



    void uninstall(JNIEnv* env);
    void set_enabled(JNIEnv* env, bool enabled);
    bool installed() const { return installed_; }
    bool enabled() const { return enabled_.load(); }
    jclass bridge() const { return bridge_; }
private:
    static void JNICALL transform(jvmtiEnv*, JNIEnv*, jclass, jobject, const char*, jobject,
                                   jint, const unsigned char*, jint*, unsigned char**);
    bool retransform(int expected);
    jvmtiEnv* ti_{};
    jclass bridge_{};
    Target targets_[max_targets]{};
    int target_count_{};
    jmethodID transform_{};
    jfieldID enabled_field_{};
    std::atomic<bool> enabled_{false};
    std::atomic<bool> restoring_{false};
    std::atomic<int> transforms_{0};
    bool installed_{};
};
}
