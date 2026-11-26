#pragma once



#include "modules/gui_animations.hpp"
#include <jni.h>

namespace onyx {
class GuiAnimationsSource {
    jclass access_{};
    jmethodID configure_{};

public:
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        configure_ = env->GetStaticMethodID(access_, "configure", "(ZIFZZZFZFIZZZ)V");
        if (env->ExceptionCheck() || !configure_) {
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
        configure_ = nullptr;
    }
    void configure(JNIEnv* env, const GuiAnimationsSnapshot& settings) {
        if (!access_ || !configure_) return;
        env->CallStaticVoidMethod(access_, configure_, settings.open ? JNI_TRUE : JNI_FALSE,
                                  static_cast<jint>(settings.duration), static_cast<jfloat>(settings.from),
                                  settings.fade ? JNI_TRUE : JNI_FALSE, settings.glide ? JNI_TRUE : JNI_FALSE,
                                  settings.pop ? JNI_TRUE : JNI_FALSE, static_cast<jfloat>(settings.dim),
                                  settings.chat ? JNI_TRUE : JNI_FALSE, static_cast<jfloat>(settings.lift),
                                  static_cast<jint>(settings.chat_duration), settings.status ? JNI_TRUE : JNI_FALSE,
                                  settings.animate ? JNI_TRUE : JNI_FALSE, settings.trail ? JNI_TRUE : JNI_FALSE);
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    }
};
}
