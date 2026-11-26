#pragma once
#include "onyx/api.h"
#include "onyx/jni.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <jni.h>
#include <vector>

namespace onyx {



class JumpCirclesSource {
    jclass access_{};
    jmethodID snapshot_{};
    std::vector<jdouble> buffer_;
    std::vector<OnyxJumpPlayer> players_;
    OnyxJumpCircles world_{};
    bool failed_{};
    int failures_{};
public:
    static constexpr jsize header = 21, stride = 6;
    static constexpr jsize player_limit = 1024;
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        snapshot_ = env->GetStaticMethodID(access_, "snapshot", "(Z)[D");
        if (env->ExceptionCheck()) { env->ExceptionClear(); snapshot_ = nullptr; }
    }
    void reset(JNIEnv* env) {
        if (env && access_) env->DeleteGlobalRef(access_);
        access_ = nullptr;
        snapshot_ = nullptr;
        failed_ = false;
        failures_ = 0;
        buffer_.clear();
        players_.clear();
        world_ = {};
    }
    const OnyxJumpCircles* frame(JNIEnv* env, bool others) {
        if (!access_ || !snapshot_ || failed_ || !env || env->ExceptionCheck()) return nullptr;
        LocalFrame locals(env, 4);
        if (!locals) return nullptr;
        auto data = static_cast<jdoubleArray>(env->CallStaticObjectMethod(
            access_, snapshot_, others ? JNI_TRUE : JNI_FALSE));
        if (env->ExceptionCheck()) return give_up(env, "jump circles snapshot call failed");
        if (!data) return nullptr;
        const jsize length = env->GetArrayLength(data);
        if (length < header || (length - header) % stride) return give_up(env, "malformed jump circles snapshot");
        buffer_.resize(static_cast<size_t>(length));
        env->GetDoubleArrayRegion(data, 0, length, buffer_.data());
        if (env->ExceptionCheck()) return give_up(env, "unreadable jump circles snapshot");
        const double reported = buffer_[0];
        if (!std::isfinite(reported) || reported < 0 || reported > (length - header) / stride)
            return give_up(env, "jump circles snapshot reported an impossible player count");
        world_ = {};
        world_.struct_size = sizeof(OnyxJumpCircles);
        for (int i = 0; i < 16; ++i) {
            if (!std::isfinite(buffer_[1 + i])) return nullptr;
            world_.view_projection[i] = static_cast<float>(buffer_[1 + i]);
        }
        for (int i = 0; i < 3; ++i) {
            if (!std::isfinite(buffer_[17 + i])) return nullptr;
            world_.camera[i] = buffer_[17 + i];
        }
        world_.level = std::isfinite(buffer_[20]) ? static_cast<int32_t>(buffer_[20]) : 0;
        const auto count = std::min(static_cast<jsize>(reported), player_limit);
        players_.clear();
        players_.reserve(static_cast<size_t>(count));
        for (jsize i = 0; i < count; ++i) {
            const double* row = buffer_.data() + header + i * stride;
            if (!std::isfinite(row[0]) || !std::isfinite(row[2]) || !std::isfinite(row[3])
                || !std::isfinite(row[4])) continue;
            players_.push_back({static_cast<int32_t>(row[0]), row[1] != 0 ? 1 : 0, row[2], row[3], row[4],
                                std::isfinite(row[5]) ? static_cast<float>(row[5]) : 0.0f});
        }
        world_.count = static_cast<uint32_t>(players_.size());
        world_.players = players_.empty() ? nullptr : players_.data();
        failures_ = 0;
        world_.valid = 1;
        return &world_;
    }
private:
    static constexpr int tolerated_failures = 60;
    const OnyxJumpCircles* give_up(JNIEnv* env, const char* reason) {
        if (env->ExceptionCheck()) {
            if (!failures_) env->ExceptionDescribe();
            env->ExceptionClear();
        }
        if (!failures_) std::fprintf(stderr, "[onyx] JumpCircles snapshot failed: %s\n", reason);
        if (++failures_ >= tolerated_failures) {
            failed_ = true;
            std::fprintf(stderr, "[onyx] JumpCircles disabled for this session: %s\n", reason);
        }
        return nullptr;
    }
};
}
