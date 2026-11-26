#pragma once
#include "onyx/api.h"
#include "onyx/jni.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <jni.h>
#include <vector>

namespace onyx {



class BedPlatesSource {
    jclass access_{};
    jmethodID snapshot_{};
    std::vector<jdouble> buffer_;
    std::vector<OnyxBedPlate> plates_;
    OnyxBedPlates world_{};
    bool failed_{};
    int failures_{};
public:
    static constexpr jsize header = 17, stride = 9 + ONYX_BED_PLATE_ROWS * 2;

    static constexpr jsize plate_limit = 256;
    struct Request {
        double range{};
        int radius{};
        bool own{}, enemy{}, anywhere{};
        int refresh_ms{};
    };
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        snapshot_ = env->GetStaticMethodID(access_, "snapshot", "(DIZZZI)[D");
        if (env->ExceptionCheck()) { env->ExceptionClear(); snapshot_ = nullptr; }
    }
    void reset(JNIEnv* env) {
        if (env && access_) env->DeleteGlobalRef(access_);
        access_ = nullptr;
        snapshot_ = nullptr;
        failed_ = false;
        failures_ = 0;
        buffer_.clear();
        plates_.clear();
        world_ = {};
    }


    const OnyxBedPlates* frame(JNIEnv* env, const Request& request) {
        if (!access_ || !snapshot_ || failed_ || !env || env->ExceptionCheck()) return nullptr;
        if (!std::isfinite(request.range) || request.range <= 0) return nullptr;
        LocalFrame locals(env, 8);
        if (!locals) return nullptr;
        auto data = static_cast<jdoubleArray>(env->CallStaticObjectMethod(
            access_, snapshot_, static_cast<jdouble>(request.range), static_cast<jint>(request.radius),
            static_cast<jboolean>(request.own), static_cast<jboolean>(request.enemy),
            static_cast<jboolean>(request.anywhere), static_cast<jint>(request.refresh_ms)));
        if (env->ExceptionCheck()) return give_up(env, "bed plate snapshot call failed");
        if (!data) return nullptr;
        const jsize length = env->GetArrayLength(data);
        if (length < header || (length - header) % stride) return give_up(env, "malformed bed plate snapshot");
        const auto capacity = static_cast<jsize>((length - header) / stride);
        buffer_.resize(static_cast<size_t>(length));
        env->GetDoubleArrayRegion(data, 0, length, buffer_.data());
        if (env->ExceptionCheck()) return give_up(env, "unreadable bed plate snapshot");
        const double reported = buffer_[0];
        if (!std::isfinite(reported) || reported < 0 || reported > capacity)
            return give_up(env, "bed plate snapshot reported an impossible bed count");
        const auto count = std::min(static_cast<jsize>(reported), plate_limit);
        world_ = {};
        world_.struct_size = sizeof(OnyxBedPlates);
        for (int i = 0; i < 16; ++i) {
            if (!std::isfinite(buffer_[static_cast<size_t>(i) + 1])) return nullptr;
            world_.view_projection[i] = static_cast<float>(buffer_[static_cast<size_t>(i) + 1]);
        }
        plates_.clear();
        plates_.reserve(static_cast<size_t>(count));
        for (jsize i = 0; i < count; ++i) {
            const double* row = buffer_.data() + header + i * stride;
            bool finite = true;
            for (jsize field = 0; field < stride; ++field) finite = finite && std::isfinite(row[field]);
            if (!finite || row[7] < 0 || row[7] > ONYX_BED_PLATE_ROWS || row[6] <= 0) continue;
            OnyxBedPlate plate{};
            plate.x = static_cast<float>(row[0]);
            plate.y = static_cast<float>(row[1]);
            plate.z = static_cast<float>(row[2]);
            plate.distance = static_cast<float>(row[3]);
            plate.id = static_cast<int32_t>(row[4]);
            plate.own = row[5] != 0 ? 1 : 0;
            plate.total = static_cast<int32_t>(row[6]);
            plate.rows = static_cast<uint32_t>(row[7]);
            plate.overflow = std::max(0, static_cast<int32_t>(row[8]));
            for (uint32_t entry = 0; entry < ONYX_BED_PLATE_ROWS; ++entry) {
                plate.entries[entry].item = static_cast<int32_t>(row[9 + entry * 2]);
                plate.entries[entry].count = static_cast<int32_t>(row[10 + entry * 2]);
            }
            plates_.push_back(plate);
        }
        world_.count = static_cast<uint32_t>(plates_.size());
        world_.plates = plates_.empty() ? nullptr : plates_.data();
        failures_ = 0;
        world_.valid = 1;
        return &world_;
    }
private:
    static constexpr int tolerated_failures = 60;
    const OnyxBedPlates* give_up(JNIEnv* env, const char* reason) {
        if (env->ExceptionCheck()) {
            if (!failures_) env->ExceptionDescribe();
            env->ExceptionClear();
        }
        if (!failures_) std::fprintf(stderr, "[onyx] BedPlates snapshot failed: %s\n", reason);
        if (++failures_ >= tolerated_failures) {
            failed_ = true;
            std::fprintf(stderr, "[onyx] BedPlates disabled for this session: %s\n", reason);
        }
        return nullptr;
    }
};
}
