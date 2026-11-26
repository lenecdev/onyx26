#pragma once
#include "menu_toggle.hpp"
#include <jni.h>
#include "onyx/api.h"
#include <vector>
#include <chrono>
#include <string>

namespace onyx {


class MenuInput {
public:
    void init(JNIEnv* env, jclass minecraft, jclass glfw);
    bool poll(JNIEnv* env);
    void init_screen(JNIEnv* env, jclass screen);



    OnyxInput frame(JNIEnv* env, uint32_t width, uint32_t height,
                    bool home_requested = false, int* home_state = nullptr);

    bool take_proxy_request() { const bool asked = proxy_requested_; proxy_requested_ = false; return asked; }
    OnyxHudTarget target(JNIEnv* env, jobject entity, float fade_seconds);


    int32_t combat(JNIEnv* env, int32_t live_id);
    void forget_target();


    void effects(JNIEnv* env, OnyxInput& input);

    void info(JNIEnv* env, OnyxInput& input);
    void home_action(JNIEnv* env, int action);
    void request_close(JNIEnv* env);
    void reset();
private:
    bool proxy_requested_{};
    jclass screen_{};
    jmethodID frame_{};
    jmethodID drain_{};
    jmethodID close_{};
    jmethodID home_action_{};
    jmethodID target_{}, portrait_{}, combat_{}, effects_{}, info_{};
    std::vector<OnyxHudEffect> effect_rows_;
    std::string portrait_key_;
    int32_t portrait_id_{};
    float portrait_tail_seconds_{};
    std::chrono::steady_clock::time_point target_seen_{};


    int32_t combat_id_{};
    std::chrono::steady_clock::time_point combat_seen_{};
    OnyxHudTarget read_target(JNIEnv* env, jobject entity);
    std::vector<OnyxInputEvent> events_;
    jclass minecraft_{};
    jclass glfw_{};
    jmethodID get_instance_{};
    jmethodID get_key_{};
    MenuToggle toggle_;
};
}
