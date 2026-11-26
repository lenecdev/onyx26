#pragma once
#include "weather/wind_synth.hpp"
#include <jni.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace onyx::weather {







class Audio {
    jclass access_{};
    jmethodID context_{}, owned_{}, buffer_{}, source_{}, loop_{}, gain_{}, halt_{}, release_{}, volume_{};
    jlong context{};
    bool broken{};

    std::array<int, wind::layers> wind_sources{}, wind_buffers{};
    std::array<float, wind::layers> wind_gain{};
    bool wind_playing{};

    void check(JNIEnv* env, const char* what) {
        if (env->ExceptionCheck()) {
            env->ExceptionDescribe();
            env->ExceptionClear();
            throw std::runtime_error(what);
        }
    }
    int make_buffer(JNIEnv* env, const std::vector<std::int16_t>& pcm, int rate) {
        jshortArray samples = env->NewShortArray(static_cast<jsize>(pcm.size()));
        if (!samples) { check(env, "Cannot allocate weather audio"); return 0; }
        env->SetShortArrayRegion(samples, 0, static_cast<jsize>(pcm.size()), reinterpret_cast<const jshort*>(pcm.data()));
        const jint id = env->CallStaticIntMethod(access_, buffer_, samples, static_cast<jint>(rate));
        env->DeleteLocalRef(samples);
        check(env, "Weather audio buffer failed");
        return id;
    }

    bool ready(JNIEnv* env) {
        if (broken || !access_) return false;
        const jlong current = env->CallStaticLongMethod(access_, context_);
        check(env, "Weather audio context failed");
        if (!current) throw std::runtime_error("the game has no OpenAL context");


        const int probe = wind_sources[0];
        bool lost = false;
        if (probe && current == context) {
            lost = !env->CallStaticBooleanMethod(access_, owned_, probe);
            check(env, "Weather audio check failed");
        }
        if (current != context || lost) {
            wind_sources = {}; wind_buffers = {}; wind_gain = {}; wind_playing = false;
            context = current;
        }
        return true;
    }
public:
    void bind(JNIEnv* env, jclass access) {
        access_ = access;
        context_ = env->GetStaticMethodID(access, "alContext", "()J");
        owned_ = env->GetStaticMethodID(access, "alOwned", "(I)Z");
        buffer_ = env->GetStaticMethodID(access, "alBuffer", "([SI)I");
        source_ = env->GetStaticMethodID(access, "alSource", "()I");
        loop_ = env->GetStaticMethodID(access, "alLoop", "(II)V");
        gain_ = env->GetStaticMethodID(access, "alGain", "(IFF)V");
        halt_ = env->GetStaticMethodID(access, "alHalt", "(I)V");
        release_ = env->GetStaticMethodID(access, "alRelease", "(II)V");
        volume_ = env->GetStaticMethodID(access, "volume", "()F");
        check(env, "Weather audio is missing from the adapter");
        broken = false;
    }

    float volume(JNIEnv* env) {
        if (!access_) return 0;
        const jfloat value = env->CallStaticFloatMethod(access_, volume_);
        check(env, "Weather volume failed");
        return std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f;
    }





    bool wind_frame(JNIEnv* env, const wind::Mix& mix, float delta) {
        bool wanted = false;
        for (float gain : mix.gain) wanted = wanted || gain > 0.001f;
        if (!wanted && !wind_playing) return false;
        if (!ready(env)) return false;
        bool started = false;
        try {
            if (wanted && !wind_playing) {
                for (int layer = 0; layer < wind::layers; ++layer) {
                    if (!wind_buffers[layer]) wind_buffers[layer] = make_buffer(env, wind::render(layer), wind::rate);
                    if (!wind_sources[layer]) {
                        wind_sources[layer] = env->CallStaticIntMethod(access_, source_);
                        check(env, "Weather audio source failed");
                    }
                    if (!wind_buffers[layer] || !wind_sources[layer]) throw std::runtime_error("OpenAL refused the wind");
                    env->CallStaticVoidMethod(access_, loop_, wind_sources[layer], wind_buffers[layer]);
                    check(env, "Wind loop failed");
                    wind_gain[layer] = 0;
                }
                wind_playing = true;
                started = true;
            }
            const float step = std::clamp(std::isfinite(delta) ? delta : 0.0f, 0.0f, 0.25f) * 1.5f;
            bool audible = false;
            for (int layer = 0; layer < wind::layers; ++layer) {
                float& gain = wind_gain[layer];
                gain += std::clamp(mix.gain[layer] - gain, -step, step);
                audible = audible || gain > 0.001f;
                env->CallStaticVoidMethod(access_, gain_, wind_sources[layer], gain, mix.pitch[layer]);
                check(env, "Wind gain failed");
            }
            if (!wanted && !audible) {
                for (int source : wind_sources) env->CallStaticVoidMethod(access_, halt_, source);
                check(env, "Wind stop failed");
                wind_playing = false;
            }
            return started;
        } catch (const std::exception&) {
            broken = true;
            throw;
        }
    }


    void release(JNIEnv* env) {
        if (access_ && context && !env->ExceptionCheck()) {
            const jlong current = env->CallStaticLongMethod(access_, context_);
            if (!env->ExceptionCheck() && current == context) {
                for (int i = 0; i < wind::layers; ++i)
                    env->CallStaticVoidMethod(access_, release_, wind_sources[i], wind_buffers[i]);
            }
            if (env->ExceptionCheck()) env->ExceptionClear();
        }
        wind_sources = {}; wind_buffers = {}; wind_gain = {}; wind_playing = false;
        context = 0;
        access_ = nullptr;
    }
};
}
