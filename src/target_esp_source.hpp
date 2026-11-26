#pragma once
#include "onyx/api.h"
#include "onyx/jni.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <jni.h>

namespace onyx {






class TargetEspSource {
    jclass access_{};
    jmethodID geometry_{};
    bool failed_{};


    int failures_{};
public:
    static constexpr jsize bands = 16;
    static constexpr jsize length = 23 + 2 + bands;



    struct Geometry {
        bool valid{};
        int32_t id{};
        float x{}, y{}, z{};
        float width{}, height{};
        float matrix[16]{};


        float model_bottom{}, model_top{};
        float model_reach[bands]{};
    };
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        geometry_ = env->GetStaticMethodID(access_, "geometry", "(Ljava/lang/Object;)[D");
        if (env->ExceptionCheck()) { env->ExceptionClear(); geometry_ = nullptr; }
    }
    void reset(JNIEnv* env) {
        if (env && access_) env->DeleteGlobalRef(access_);
        access_ = nullptr;
        geometry_ = nullptr;
        failed_ = false;
        failures_ = 0;
    }




    bool frame(JNIEnv* env, jobject entity, Geometry& out) {
        if (!access_ || !geometry_ || failed_ || !env || env->ExceptionCheck()) return false;
        LocalFrame locals(env, 4);
        if (!locals) return false;
        auto data = static_cast<jdoubleArray>(
            env->CallStaticObjectMethod(access_, geometry_, entity));
        if (env->ExceptionCheck()) return give_up(env, "target geometry call failed");
        if (!data) return false;
        if (env->GetArrayLength(data) != length) return give_up(env, "malformed target geometry");
        jdouble values[length]{};
        env->GetDoubleArrayRegion(data, 0, length, values);
        if (env->ExceptionCheck()) return give_up(env, "unreadable target geometry");
        for (jsize i = 0; i < length; ++i)
            if (!std::isfinite(values[i])) return give_up(env, "target geometry is not finite");
        out = {};
        out.valid = values[0] != 0;
        out.id = static_cast<int32_t>(values[1]);
        out.x = static_cast<float>(values[2]);
        out.y = static_cast<float>(values[3]);
        out.z = static_cast<float>(values[4]);
        out.width = static_cast<float>(values[5]);
        out.height = static_cast<float>(values[6]);
        for (int i = 0; i < 16; ++i) out.matrix[i] = static_cast<float>(values[7 + i]);
        out.model_bottom = static_cast<float>(values[23]);
        out.model_top = static_cast<float>(values[24]);
        for (int i = 0; i < bands; ++i) out.model_reach[i] = static_cast<float>(values[25 + i]);
        failures_ = 0;
        return true;
    }
private:



    static constexpr int tolerated_failures = 60;
    bool give_up(JNIEnv* env, const char* reason) {
        if (env->ExceptionCheck()) {
            if (!failures_) env->ExceptionDescribe();
            env->ExceptionClear();
        }
        if (!failures_) std::fprintf(stderr, "[onyx] Target ESP geometry failed: %s\n", reason);
        if (++failures_ >= tolerated_failures) {
            failed_ = true;
            std::fprintf(stderr, "[onyx] Target ESP geometry disabled for this session: %s\n", reason);
        }
        return false;
    }
};
}
