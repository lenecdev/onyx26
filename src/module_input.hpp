#pragma once
#include "modules/module_manager.hpp"
#include "onyx/jni.hpp"
#include <jni.h>
#include <stdexcept>

namespace onyx {
struct ModuleKeyEvent {
    int key{}, action{};
    bool valid{}, focused{}, gameplay{}, menu{};
    bool apply(ModuleManager& modules) const {
        return valid && modules.key_event(key, action, focused, gameplay, menu);
    }
};


inline ModuleKeyEvent read_module_key(JNIEnv* env, jobject client, jlong handle,
                                      jint action, jobject event, jclass menu_class) {
    LocalFrame frame(env, 32);
    if (!frame) throw std::runtime_error("Cannot allocate keyboard JNI frame");
    auto check = [&] { if (env->ExceptionCheck()) throw std::runtime_error("Module keyboard JNI call failed"); };
    auto method = [&](jobject object, const char* name, const char* signature) {
        if (!object) throw std::runtime_error("Missing keyboard object");
        auto type = env->GetObjectClass(object); check();
        auto id = env->GetMethodID(type, name, signature); check();
        return id;
    };
    auto field = [&](jobject object, const char* name, const char* signature) {
        auto type = env->GetObjectClass(object); check();
        auto id = env->GetFieldID(type, name, signature); check();
        auto value = env->GetObjectField(object, id); check();
        return value;
    };
    const bool game_thread = env->CallBooleanMethod(client, method(client, "isSameThread", "()Z")); check();
    if (!game_thread) return {};
    auto window = env->CallObjectMethod(client, method(client, "getWindow", "()Lcom/mojang/blaze3d/platform/Window;")); check();
    const jlong current = env->CallLongMethod(window, method(window, "handle", "()J")); check();
    if (!current || current != handle) return {};
    const bool focused = env->CallBooleanMethod(window, method(window, "isFocused", "()Z")); check();
    const int key = env->CallIntMethod(event, method(event, "key", "()I")); check();
    auto gui = field(client, "gui", "Lnet/minecraft/client/gui/Gui;");
    auto screen = env->CallObjectMethod(gui, method(gui, "screen", "()Lnet/minecraft/client/gui/screens/Screen;")); check();
    auto overlay = env->CallObjectMethod(gui, method(gui, "overlay", "()Lnet/minecraft/client/gui/screens/Overlay;")); check();
    auto player = field(client, "player", "Lnet/minecraft/client/player/LocalPlayer;");
    auto level = field(client, "level", "Lnet/minecraft/client/multiplayer/ClientLevel;");
    const bool menu = screen && menu_class && env->IsInstanceOf(screen, menu_class);
    return {key, action, true, focused && !overlay, !screen && !overlay && player && level, menu};
}
}
