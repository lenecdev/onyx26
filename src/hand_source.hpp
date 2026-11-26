#pragma once




#include "modules/hand.hpp"
#include <jni.h>
#include <optional>

namespace onyx {
class HandSource {
    jclass access_{};
    jmethodID configure_{}, poll_{}, sprite_{};

public:
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        configure_ = env->GetStaticMethodID(access_, "configure", "(ZFFFFFFFFFFFFFFZFFI[FZ)V");
        if (!env->ExceptionCheck() && configure_) poll_ = env->GetStaticMethodID(access_, "poll", "()[F");
        if (!env->ExceptionCheck() && poll_) sprite_ = env->GetStaticMethodID(access_, "sprite", "()[I");
        if (env->ExceptionCheck() || !configure_ || !poll_ || !sprite_) {
            env->ExceptionClear();
            reset(env);
        }
    }
    void reset(JNIEnv* env) {
        if (env && access_) {
            if (configure_) configure(env, {});
            env->DeleteGlobalRef(access_);
        }
        access_ = nullptr;
        configure_ = poll_ = sprite_ = nullptr;
    }
    void configure(JNIEnv* env, const HandSnapshot& settings) {
        if (!access_ || !configure_) return;

        jfloatArray animation = env->NewFloatArray(static_cast<jsize>(settings.animation.size()));
        if (!animation || env->ExceptionCheck()) { env->ExceptionClear(); return; }
        env->SetFloatArrayRegion(animation, 0, static_cast<jsize>(settings.animation.size()),
                                 settings.animation.data());
        const auto& m = settings.main;
        const auto& o = settings.off;
        env->CallStaticVoidMethod(access_, configure_, settings.enabled ? JNI_TRUE : JNI_FALSE,
                                  m[0], m[1], m[2], m[3], m[4], m[5], m[6],
                                  o[0], o[1], o[2], o[3], o[4], o[5], o[6],
                                  settings.capture ? JNI_TRUE : JNI_FALSE,
                                  static_cast<jfloat>(settings.outline_main), static_cast<jfloat>(settings.outline_off),
                                  static_cast<jint>(settings.outline_rgb & 0xFFFFFF), animation,
                                  settings.outline_arm ? JNI_TRUE : JNI_FALSE);
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        env->DeleteLocalRef(animation);
    }

    std::optional<hand::Sprite> sprite(JNIEnv* env) {
        if (!access_ || !sprite_) return std::nullopt;
        auto data = static_cast<jintArray>(env->CallStaticObjectMethod(access_, sprite_));
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); return std::nullopt; }
        if (!data) return std::nullopt;
        const jsize length = env->GetArrayLength(data);
        std::vector<jint> values(static_cast<size_t>(std::max<jsize>(length, 0)));
        if (length > 0) env->GetIntArrayRegion(data, 0, length, values.data());
        env->DeleteLocalRef(data);
        if (env->ExceptionCheck()) { env->ExceptionClear(); return std::nullopt; }
        if (values.empty() || values[0] <= 0 || values[0] > 64
            || static_cast<size_t>(length) != 1 + static_cast<size_t>(values[0]) * values[0]) return std::nullopt;
        hand::Sprite out;
        out.side = values[0];
        out.argb.assign(values.begin() + 1, values.end());
        return out;
    }


    std::optional<hand::Poll> poll(JNIEnv* env) {
        if (!access_ || !poll_) return std::nullopt;
        auto data = static_cast<jfloatArray>(env->CallStaticObjectMethod(access_, poll_));
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); return std::nullopt; }
        if (!data) return std::nullopt;
        jfloat values[12]{};
        const bool whole = env->GetArrayLength(data) == 12;
        if (whole) env->GetFloatArrayRegion(data, 0, 12, values);
        env->DeleteLocalRef(data);
        if (!whole || env->ExceptionCheck()) { env->ExceptionClear(); return std::nullopt; }
        hand::Poll out;
        out.drawn[0] = values[0] != 0;
        out.drawn[1] = values[1] != 0;
        out.main_right = values[2] != 0;
        out.wheel = std::isfinite(values[3]) ? std::clamp(values[3], -20.0f, 20.0f) : 0.0f;
        for (int h = 0; h < 2; ++h)
            for (int i = 0; i < 4; ++i) out.box[h][i] = values[4 + h * 4 + i];
        return out;
    }
};
}
