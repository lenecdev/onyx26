#pragma once
#include "onyx/api.h"
#include "onyx/jni.hpp"
#include <cmath>
#include <cstdio>
#include <jni.h>
#include <vector>

namespace onyx {



class BoxesSource {
    jclass access_{};
    jmethodID snapshot_{};
    std::vector<jdouble> buffer_;
    std::vector<OnyxBoxEntity> entities_;
    OnyxWorld world_{};
    bool failed_{};


    int failures_{};
public:
    static constexpr jsize header = 17, stride = 8;
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        snapshot_ = env->GetStaticMethodID(access_, "snapshot", "(DI)[D");
        if (env->ExceptionCheck()) { env->ExceptionClear(); snapshot_ = nullptr; }
    }
    void reset(JNIEnv* env) {
        if (env && access_) env->DeleteGlobalRef(access_);
        access_ = nullptr;
        snapshot_ = nullptr;
        failed_ = false;
        failures_ = 0;
        buffer_.clear();
        entities_.clear();
        world_ = {};
    }



    const OnyxWorld* frame(JNIEnv* env, double range, int limit) {
        if (!access_ || !snapshot_ || failed_ || !env || env->ExceptionCheck()) return nullptr;
        if (!std::isfinite(range) || range <= 0 || limit <= 0) return nullptr;
        LocalFrame locals(env, 8);
        if (!locals) return nullptr;
        auto data = static_cast<jdoubleArray>(env->CallStaticObjectMethod(
            access_, snapshot_, static_cast<jdouble>(range), static_cast<jint>(limit)));
        if (env->ExceptionCheck()) return give_up(env, "world snapshot call failed");
        if (!data) return nullptr;
        const jsize length = env->GetArrayLength(data);
        if (length < header || (length - header) % stride) return give_up(env, "malformed world snapshot");
        buffer_.resize(static_cast<size_t>(header));
        env->GetDoubleArrayRegion(data, 0, header, buffer_.data());
        if (env->ExceptionCheck()) return give_up(env, "unreadable world snapshot header");
        const auto capacity = static_cast<jsize>((length - header) / stride);
        const double reported = buffer_[0];
        if (!std::isfinite(reported) || reported < 0 || reported > capacity)
            return give_up(env, "world snapshot reported an impossible entity count");
        const auto count = static_cast<jsize>(reported);
        world_ = {};
        world_.struct_size = sizeof(OnyxWorld);
        for (int i = 0; i < 16; ++i) {
            if (!std::isfinite(buffer_[static_cast<size_t>(i) + 1])) return nullptr;
            world_.view_projection[i] = static_cast<float>(buffer_[static_cast<size_t>(i) + 1]);
        }
        entities_.clear();
        if (count) {
            buffer_.resize(static_cast<size_t>(header + count * stride));
            env->GetDoubleArrayRegion(data, header, count * stride, buffer_.data() + header);
            if (env->ExceptionCheck()) return give_up(env, "unreadable world snapshot entities");
            entities_.reserve(static_cast<size_t>(count));
            for (jsize i = 0; i < count; ++i) {
                const double* row = buffer_.data() + header + i * stride;
                bool finite = true;
                for (jsize field = 0; field < stride; ++field) finite = finite && std::isfinite(row[field]);
                if (!finite) continue;
                entities_.push_back({static_cast<float>(row[0]), static_cast<float>(row[1]),
                                     static_cast<float>(row[2]), static_cast<float>(row[3]),
                                     static_cast<float>(row[4]), static_cast<float>(row[5]),
                                     static_cast<unsigned>(row[6]),
                                     static_cast<int32_t>(row[7])});
            }
        }
        world_.entity_count = static_cast<uint32_t>(entities_.size());
        world_.entities = entities_.empty() ? nullptr : entities_.data();
        failures_ = 0;
        world_.valid = 1;
        return &world_;
    }
private:






    static constexpr int tolerated_failures = 60;
    const OnyxWorld* give_up(JNIEnv* env, const char* reason) {
        if (env->ExceptionCheck()) {
            if (!failures_) env->ExceptionDescribe();
            env->ExceptionClear();
        }
        if (!failures_) std::fprintf(stderr, "[onyx] Boxes snapshot failed: %s\n", reason);
        if (++failures_ >= tolerated_failures) {
            failed_ = true;
            std::fprintf(stderr, "[onyx] Boxes disabled for this session: %s\n", reason);
        }
        return nullptr;
    }
};
}
