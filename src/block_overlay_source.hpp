#pragma once
#include "onyx/api.h"
#include "onyx/jni.hpp"
#include <cmath>
#include <cstdio>
#include <jni.h>

namespace onyx {



class BlockOverlaySource {
    jclass access_{};
    jmethodID snapshot_{}, release_{};
    OnyxBlockOverlay record_{};
    bool hiding_{};
    bool failed_{};
    int failures_{};
public:
    static constexpr jsize length = 51;
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        snapshot_ = env->GetStaticMethodID(access_, "snapshot", "(Z)[D");
        if (env->ExceptionCheck()) { env->ExceptionClear(); snapshot_ = nullptr; }
        release_ = env->GetStaticMethodID(access_, "release", "()V");
        if (env->ExceptionCheck()) { env->ExceptionClear(); release_ = nullptr; }
    }


    void reset(JNIEnv* env) {
        release(env);
        if (env && access_) env->DeleteGlobalRef(access_);
        access_ = nullptr;
        snapshot_ = release_ = nullptr;
        failed_ = false;
        failures_ = 0;
        record_ = {};
    }


    void release(JNIEnv* env) {
        if (!hiding_ || !env || !access_ || !release_) return;

        if (env->ExceptionCheck()) return;
        hiding_ = false;
        env->CallStaticVoidMethod(access_, release_);
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    }


    const OnyxBlockOverlay* frame(JNIEnv* env) {
        if (!access_ || !snapshot_ || failed_ || !env || env->ExceptionCheck()) return nullptr;
        LocalFrame locals(env, 4);
        if (!locals) return nullptr;
        hiding_ = true;
        auto data = static_cast<jdoubleArray>(env->CallStaticObjectMethod(access_, snapshot_, JNI_TRUE));
        if (env->ExceptionCheck()) return give_up(env, "block overlay snapshot call failed");
        if (!data) return nullptr;
        if (env->GetArrayLength(data) != length) return give_up(env, "malformed block overlay snapshot");
        jdouble buffer[length];
        env->GetDoubleArrayRegion(data, 0, length, buffer);
        if (env->ExceptionCheck()) return give_up(env, "unreadable block overlay snapshot");
        record_ = {};
        record_.struct_size = sizeof(OnyxBlockOverlay);
        for (int i = 0; i < 16; ++i) {
            if (!std::isfinite(buffer[i])) return nullptr;
            record_.view_projection[i] = static_cast<float>(buffer[i]);
        }
        for (int i = 0; i < 3; ++i) {
            if (!std::isfinite(buffer[16 + i])) return nullptr;
            record_.camera[i] = buffer[16 + i];
        }
        record_.has_target = buffer[19] != 0 ? 1 : 0;
        for (int i = 0; i < 3; ++i) {
            record_.min[i] = buffer[20 + i];
            record_.max[i] = buffer[23 + i];
        }
        record_.id = std::isfinite(buffer[26]) ? static_cast<int32_t>(buffer[26]) : 0;
        record_.progress = std::isfinite(buffer[27]) ? static_cast<float>(buffer[27]) : -1.0f;
        record_.scaffolding = buffer[28] == 1 ? 1 : 0;
        record_.hidden_faces=static_cast<uint32_t>(buffer[47]);

        for (int slot = 0; slot < 3; ++slot) {
            const jdouble* box = buffer + 29 + slot * 6;
            bool usable = true;
            for (int i = 0; i < 6; ++i) usable = usable && std::isfinite(box[i]);
            for (int i = 0; i < 3; ++i) usable = usable && box[3 + i] >= box[i];
            if (!usable) continue;
            const int at = record_.trail_count++;
            record_.trail_hidden_faces[at]=static_cast<uint32_t>(buffer[48+slot]);
            for (int i = 0; i < 3; ++i) {
                record_.trail_min[at][i] = box[i];
                record_.trail_max[at][i] = box[3 + i];
            }

            const auto x = static_cast<int32_t>(std::floor(box[0] + 1e-6));
            const auto y = static_cast<int32_t>(std::floor(box[1] + 1e-6));
            const auto z = static_cast<int32_t>(std::floor(box[2] + 1e-6));
            record_.trail_id[at] = static_cast<int32_t>((x * 73856093) ^ (y * 19349663) ^ (z * 83492791));
        }
        failures_ = 0;
        record_.valid = 1;
        return &record_;
    }
private:
    static constexpr int tolerated_failures = 60;
    const OnyxBlockOverlay* give_up(JNIEnv* env, const char* reason) {
        if (env->ExceptionCheck()) {
            if (!failures_) env->ExceptionDescribe();
            env->ExceptionClear();
        }
        if (!failures_) std::fprintf(stderr, "[onyx] Block overlay snapshot failed: %s\n", reason);
        if (++failures_ >= tolerated_failures) {
            failed_ = true;
            std::fprintf(stderr, "[onyx] Block overlay disabled for this session: %s\n", reason);
            release(env);
        }
        return nullptr;
    }
};
}
