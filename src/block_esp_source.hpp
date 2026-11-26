#pragma once
#include "onyx/api.h"
#include "onyx/jni.hpp"
#include <cmath>
#include <cstdio>
#include <jni.h>
#include <string>
#include <vector>

namespace onyx {



class BlockEspSource {
    jclass access_{};
    jmethodID snapshot_{};
    std::vector<jdouble> buffer_;
    std::vector<OnyxBlockBox> boxes_;
    OnyxBlockWorld world_{};
    bool failed_{};
    int failures_{};
public:
    static constexpr jsize header = 18, stride = 10;
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        snapshot_ = env->GetStaticMethodID(access_, "snapshot", "(DII)[D");
        if (env->ExceptionCheck()) { env->ExceptionClear(); snapshot_ = nullptr; }
    }
    void reset(JNIEnv* env) {
        if (env && access_) env->DeleteGlobalRef(access_);
        access_ = nullptr;
        snapshot_ = nullptr;
        failed_ = false;
        failures_ = 0;
        buffer_.clear();
        boxes_.clear();
        world_ = {};
    }


    const OnyxBlockWorld* frame(JNIEnv* env, double range, int limit, unsigned kinds) {
        if (!access_ || !snapshot_ || failed_ || !env || env->ExceptionCheck()) return nullptr;
        if (!std::isfinite(range) || range <= 0 || limit <= 0 || !kinds) return nullptr;
        LocalFrame locals(env, 8);
        if (!locals) return nullptr;
        auto data = static_cast<jdoubleArray>(env->CallStaticObjectMethod(
            access_, snapshot_, static_cast<jdouble>(range), static_cast<jint>(limit),
            static_cast<jint>(kinds)));
        if (env->ExceptionCheck()) return give_up(env, "block snapshot call failed");
        if (!data) return nullptr;
        const jsize length = env->GetArrayLength(data);
        if (length < header || (length - header) % stride) return give_up(env, "malformed block snapshot");
        buffer_.resize(static_cast<size_t>(header));
        env->GetDoubleArrayRegion(data, 0, header, buffer_.data());
        if (env->ExceptionCheck()) return give_up(env, "unreadable block snapshot header");
        const auto capacity = static_cast<jsize>((length - header) / stride);
        const double reported = buffer_[0];
        if (!std::isfinite(reported) || reported < 0 || reported > capacity)
            return give_up(env, "block snapshot reported an impossible box count");
        const auto count = static_cast<jsize>(reported);
        world_ = {};
        world_.struct_size = sizeof(OnyxBlockWorld);
        for (int i = 0; i < 16; ++i) {
            if (!std::isfinite(buffer_[static_cast<size_t>(i) + 1])) return nullptr;
            world_.view_projection[i] = static_cast<float>(buffer_[static_cast<size_t>(i) + 1]);
        }
        world_.own_bed_color = std::isfinite(buffer_[17]) ? static_cast<int32_t>(buffer_[17]) : -1;
        boxes_.clear();
        if (count) {
            buffer_.resize(static_cast<size_t>(header + count * stride));
            env->GetDoubleArrayRegion(data, header, count * stride, buffer_.data() + header);
            if (env->ExceptionCheck()) return give_up(env, "unreadable block snapshot boxes");
            boxes_.reserve(static_cast<size_t>(count));
            for (jsize i = 0; i < count; ++i) {
                const double* row = buffer_.data() + header + i * stride;
                bool finite = true;
                for (jsize field = 0; field < stride; ++field) finite = finite && std::isfinite(row[field]);
                if (!finite || row[7] < 0 || (row[7] >= ONYX_BLOCK_KINDS && row[7] != ONYX_BLOCK_FOUND)) continue;
                boxes_.push_back({static_cast<float>(row[0]), static_cast<float>(row[1]),
                                  static_cast<float>(row[2]), static_cast<float>(row[3]),
                                  static_cast<float>(row[4]), static_cast<float>(row[5]),
                                  static_cast<float>(row[6]), static_cast<uint32_t>(row[7]),
                                  static_cast<int32_t>(row[8]), static_cast<int32_t>(row[9])});
            }
        }
        world_.count = static_cast<uint32_t>(boxes_.size());
        world_.boxes = boxes_.empty() ? nullptr : boxes_.data();
        failures_ = 0;
        world_.valid = 1;
        return &world_;
    }
    jclass access() const { return access_; }


    const OnyxBlockWorld* merge(const OnyxBlockWorld* own, const OnyxBlockWorld* other) {
        if (!other || !other->valid || !other->count) return own ? own : other;
        if (own != &world_ || !own->valid) return other;
        boxes_.insert(boxes_.end(), other->boxes, other->boxes + other->count);
        world_.count = static_cast<uint32_t>(boxes_.size());
        world_.boxes = boxes_.data();
        return &world_;
    }
private:
    static constexpr int tolerated_failures = 60;
    const OnyxBlockWorld* give_up(JNIEnv* env, const char* reason) {
        if (env->ExceptionCheck()) {
            if (!failures_) env->ExceptionDescribe();
            env->ExceptionClear();
        }
        if (!failures_) std::fprintf(stderr, "[onyx] Block ESP snapshot failed: %s\n", reason);
        if (++failures_ >= tolerated_failures) {
            failed_ = true;
            std::fprintf(stderr, "[onyx] Block ESP disabled for this session: %s\n", reason);
        }
        return nullptr;
    }
};



class BlockFinderSource {
    BlockEspSource source_;
    jmethodID targets_{};
    std::vector<std::string> sent_;
    bool synced_{};
public:
    void init(JNIEnv* env, jclass access) {
        reset(env);
        source_.init(env, access);
        if (!source_.access()) return;
        targets_ = env->GetStaticMethodID(source_.access(), "setTargets", "([Ljava/lang/String;)I");
        if (env->ExceptionCheck()) { env->ExceptionClear(); targets_ = nullptr; }
    }
    void reset(JNIEnv* env) {
        source_.reset(env);
        targets_ = nullptr;
        sent_.clear();
        synced_ = false;
    }
    const OnyxBlockWorld* frame(JNIEnv* env, double range, int limit, const std::vector<std::string>& ids) {
        if (!targets_ || !env || env->ExceptionCheck() || ids.empty()) return nullptr;
        if (!synced_ || ids != sent_) {
            LocalFrame locals(env, 8);
            if (!locals) return nullptr;
            jclass text = env->FindClass("java/lang/String");
            if (!text || env->ExceptionCheck()) { env->ExceptionClear(); return nullptr; }
            jobjectArray array = env->NewObjectArray(static_cast<jsize>(ids.size()), text, nullptr);
            if (!array || env->ExceptionCheck()) { env->ExceptionClear(); return nullptr; }
            for (size_t i = 0; i < ids.size(); ++i) {
                jstring id = env->NewStringUTF(ids[i].c_str());
                if (!id || env->ExceptionCheck()) { env->ExceptionClear(); return nullptr; }
                env->SetObjectArrayElement(array, static_cast<jsize>(i), id);
                env->DeleteLocalRef(id);
            }
            env->CallStaticIntMethod(source_.access(), targets_, array);
            if (env->ExceptionCheck()) {
                env->ExceptionDescribe();
                env->ExceptionClear();
                return nullptr;
            }
            sent_ = ids;
            synced_ = true;
        }
        return source_.frame(env, range, limit, 1u);
    }
};
}
