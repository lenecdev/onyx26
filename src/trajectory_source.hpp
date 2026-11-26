#pragma once
#include "onyx/api.h"
#include "onyx/jni.hpp"
#include "modules/trajectory.hpp"
#include <cmath>
#include <cstdio>
#include <vector>

namespace onyx {
class TrajectorySource {
    jclass access_{};
    jmethodID snapshot_{};
    int failures_{};
    std::vector<double> buffer_;
    std::vector<OnyxTrajectoryPoint> points_;
    std::vector<OnyxTrajectoryPath> paths_;
    OnyxTrajectory record_{};
public:
    void reset(JNIEnv* env) {
        if (env && access_) env->DeleteGlobalRef(access_);
        access_ = nullptr; snapshot_ = nullptr; failures_ = 0;
        buffer_.clear(); points_.clear(); paths_.clear(); record_ = {};
    }
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!env->ExceptionCheck() && access_)
            snapshot_ = env->GetStaticMethodID(access_, "snapshot", "(ZZID)[D");
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); reset(env); }
    }
    const OnyxTrajectory* frame(JNIEnv* env, const TrajectorySnapshot& config) {
        if (!env || !access_ || !snapshot_ || failures_ >= 60 || env->ExceptionCheck()) return nullptr;
        LocalFrame local(env, 4);
        if (!local) return nullptr;
        auto array = static_cast<jdoubleArray>(env->CallStaticObjectMethod(access_, snapshot_,
            static_cast<jboolean>(config.held), static_cast<jboolean>(config.flying),
            static_cast<jint>(config.ticks), static_cast<jdouble>(config.range)));
        if (env->ExceptionCheck()) return failure(env);
        if (!array) return nullptr;
        const jsize size = env->GetArrayLength(array);
        if (size < 20 || size > 20 + 32 * (2 + 241 * 3)) return failure(env);
        buffer_.resize(size);
        env->GetDoubleArrayRegion(array, 0, size, buffer_.data());
        if (env->ExceptionCheck()) return failure(env);
        for (double n : buffer_) if (!std::isfinite(n)) return failure(env);
        auto integer = [](double n, double max) { return n >= 0 && n <= max && std::floor(n) == n; };
        if (!integer(buffer_[19], 32)) return failure(env);
        record_ = {}; points_.clear(); paths_.clear();
        size_t at = 20;
        for (int i = 0; i < static_cast<int>(buffer_[19]); ++i) {
            if (at + 2 > buffer_.size() || !integer(buffer_[at], 241) || (!integer(buffer_[at+1], 6) || (static_cast<unsigned>(buffer_[at+1]) & 3u) > 2u)) return failure(env);
            const auto count = static_cast<uint32_t>(buffer_[at]);
            const auto hit = static_cast<uint32_t>(buffer_[at+1]);
            at += 2;
            if (count < 1 || at + count * 3 > buffer_.size()) return failure(env);
            paths_.push_back({static_cast<uint32_t>(points_.size()), count, hit & 3u, (hit & 4u) != 0});
            for (uint32_t j = 0; j < count; ++j, at += 3)
                points_.push_back({{buffer_[at], buffer_[at+1], buffer_[at+2]}});
        }
        if (at != buffer_.size()) return failure(env);
        for (int i=0;i<16;++i) record_.view_projection[i] = static_cast<float>(buffer_[i]);
        for (int i=0;i<3;++i) record_.camera[i] = buffer_[16+i];
        record_.struct_size = sizeof(record_); record_.valid = 1;
        record_.path_count = static_cast<uint32_t>(paths_.size()); record_.paths = paths_.data();
        record_.point_count = static_cast<uint32_t>(points_.size()); record_.points = points_.data();
        failures_ = 0;
        return &record_;
    }
private:
    const OnyxTrajectory* failure(JNIEnv* env) {
        if (env->ExceptionCheck()) { if (!failures_) env->ExceptionDescribe(); env->ExceptionClear(); }
        if (!failures_) std::fprintf(stderr, "[onyx] Trajectory snapshot failed.\n");
        if (++failures_ == 60) std::fprintf(stderr, "[onyx] Trajectory snapshots disabled for this session.\n");
        return nullptr;
    }
};
}
