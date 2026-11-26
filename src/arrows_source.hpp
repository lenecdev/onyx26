#pragma once
#include "onyx/api.h"
#include "onyx/jni.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <jni.h>
#include <vector>

namespace onyx {


class ArrowsSource {
    jclass access_{};
    jmethodID snapshot_{};
    std::vector<jdouble> buffer_;
    std::vector<OnyxArrowPlayer> players_;
    OnyxArrows world_{};
    bool failed_{};
    int failures_{};
public:
    static constexpr jsize header = 5, stride = 3;
    static constexpr jsize player_limit = 1024;
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        snapshot_ = env->GetStaticMethodID(access_, "snapshot", "(D)[D");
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
    const OnyxArrows* frame(JNIEnv* env, double range) {
        if (!access_ || !snapshot_ || failed_ || !env || env->ExceptionCheck()) return nullptr;
        if (!std::isfinite(range) || range <= 0) return nullptr;
        LocalFrame locals(env, 8);
        if (!locals) return nullptr;
        auto data = static_cast<jdoubleArray>(env->CallStaticObjectMethod(
            access_, snapshot_, static_cast<jdouble>(range)));
        if (env->ExceptionCheck()) return give_up(env, "arrows snapshot call failed");
        if (!data) return nullptr;
        const jsize length = env->GetArrayLength(data);
        if (length < header || (length - header) % stride) return give_up(env, "malformed arrows snapshot");
        buffer_.resize(static_cast<size_t>(length));
        env->GetDoubleArrayRegion(data, 0, length, buffer_.data());
        if (env->ExceptionCheck()) return give_up(env, "unreadable arrows snapshot");
        const double reported = buffer_[0];
        if (!std::isfinite(reported) || reported < 0 || reported > (length - header) / stride)
            return give_up(env, "arrows snapshot reported an impossible player count");
        if (!std::isfinite(buffer_[3]) || !std::isfinite(buffer_[4]) || buffer_[4] < 1) return nullptr;
        const auto count = std::min(static_cast<jsize>(reported), player_limit);
        world_ = {};
        world_.struct_size = sizeof(OnyxArrows);
        world_.first_person = buffer_[1] != 0 ? 1 : 0;
        world_.inventory = buffer_[2] != 0 ? 1 : 0;
        world_.yaw = static_cast<float>(buffer_[3]);
        world_.gui_scale = static_cast<float>(buffer_[4]);
        players_.clear();
        players_.reserve(static_cast<size_t>(count));
        for (jsize i = 0; i < count; ++i) {
            const double* row = buffer_.data() + header + i * stride;
            if (!std::isfinite(row[0]) || !std::isfinite(row[1])) continue;
            players_.push_back({static_cast<float>(row[0]), static_cast<float>(row[1]),
                                row[2] != 0 ? ONYX_BOX_FRIEND : 0u});
        }
        world_.count = static_cast<uint32_t>(players_.size());
        world_.players = players_.empty() ? nullptr : players_.data();
        failures_ = 0;
        world_.valid = 1;
        return &world_;
    }
private:
    static constexpr int tolerated_failures = 60;
    const OnyxArrows* give_up(JNIEnv* env, const char* reason) {
        if (env->ExceptionCheck()) {
            if (!failures_) env->ExceptionDescribe();
            env->ExceptionClear();
        }
        if (!failures_) std::fprintf(stderr, "[onyx] Arrows snapshot failed: %s\n", reason);
        if (++failures_ >= tolerated_failures) {
            failed_ = true;
            std::fprintf(stderr, "[onyx] Arrows disabled for this session: %s\n", reason);
        }
        return nullptr;
    }
};
}
