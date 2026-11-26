#pragma once




#include <array>
#include <jni.h>
#include <optional>

namespace onyx {
class HudLayoutSource {
    jclass access_{};
    jmethodID configure_{}, poll_{};

public:
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        configure_ = env->GetStaticMethodID(access_, "configure", "(FFFF)V");
        poll_ = env->GetStaticMethodID(access_, "poll", "()[F");
        if (env->ExceptionCheck() || !configure_ || !poll_) {
            env->ExceptionClear();
            reset(env);
        }
    }
    void reset(JNIEnv* env) {
        if (env && access_) env->DeleteGlobalRef(access_);
        access_ = nullptr;
        configure_ = poll_ = nullptr;
    }

    std::optional<std::array<float, 4>> poll(JNIEnv* env) {
        if (!access_ || !poll_) return std::nullopt;
        auto result = static_cast<jfloatArray>(env->CallStaticObjectMethod(access_, poll_));
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); return std::nullopt; }
        if (!result) return std::nullopt;
        std::optional<std::array<float, 4>> out;
        if (env->GetArrayLength(result) >= 4) {
            out.emplace();
            env->GetFloatArrayRegion(result, 0, 4, out->data());
            if (env->ExceptionCheck()) { env->ExceptionClear(); out.reset(); }
        }
        env->DeleteLocalRef(result);
        return out;
    }
    void configure(JNIEnv* env, const std::array<float, 4>& offsets) {
        if (!access_ || !configure_) return;
        env->CallStaticVoidMethod(access_, configure_, offsets[0], offsets[1], offsets[2], offsets[3]);
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    }
};
}
