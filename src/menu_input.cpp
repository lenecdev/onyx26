#include "menu_input.hpp"
#include "onyx/jni.hpp"
#include "ui/layout.hpp"
#include "display_name.hpp"
#include "entity_label.hpp"
#include <stdexcept>
#include <cmath>
#include <algorithm>

namespace onyx {
namespace {
void check(JNIEnv* env) {
    if (env->ExceptionCheck()) throw std::runtime_error("Menu input JNI lookup/call failed");
}
jmethodID method(JNIEnv* env, jobject object, const char* name, const char* signature) {
    if (!object) throw std::runtime_error("Missing Minecraft window/client");
    auto type = env->GetObjectClass(object); check(env);
    auto id = env->GetMethodID(type, name, signature); check(env);
    if (!id) throw std::runtime_error("Missing menu input method");
    return id;
}
}
void MenuInput::init(JNIEnv* env, jclass minecraft, jclass glfw) {
    if (!minecraft || !glfw) throw std::runtime_error("Missing menu input classes");
    minecraft_ = minecraft;
    glfw_ = glfw;
    get_instance_ = env->GetStaticMethodID(minecraft, "getInstance", "()Lnet/minecraft/client/Minecraft;"); check(env);
    get_key_ = env->GetStaticMethodID(glfw, "glfwGetKey", "(JI)I"); check(env);
    if (!get_instance_ || !get_key_) throw std::runtime_error("Missing menu input bindings");
    toggle_ = {};
}
bool MenuInput::poll(JNIEnv* env) {
    if (!get_instance_ || !get_key_) throw std::runtime_error("Menu input not initialized");
    check(env);
    LocalFrame frame(env, 16);
    if (!frame) throw std::runtime_error("Unable to allocate menu input JNI frame");
    auto client = env->CallStaticObjectMethod(minecraft_, get_instance_); check(env);
    auto get_window = method(env, client, "getWindow", "()Lcom/mojang/blaze3d/platform/Window;");
    auto window = env->CallObjectMethod(client, get_window); check(env);
    auto get_handle = method(env, window, "handle", "()J");
    auto handle = env->CallLongMethod(window, get_handle); check(env);
    if (!handle) return toggle_.update(0, false, false);
    auto is_focused = method(env, window, "isFocused", "()Z");
    bool focused = env->CallBooleanMethod(window, is_focused); check(env);


    bool down = false;
    if (focused) {
        auto key = env->CallStaticIntMethod(glfw_, get_key_, handle, jint{344}); check(env);
        down = key == 1;
    }
    return toggle_.update(static_cast<std::uint64_t>(handle), focused, down);
}
void MenuInput::init_screen(JNIEnv* env, jclass screen) {
    screen_ = screen;
    frame_ = env->GetStaticMethodID(screen_, "frame", "(ZZ)[D"); check(env);
    drain_ = env->GetStaticMethodID(screen_, "drainEvents", "()[I"); check(env);
    close_ = env->GetStaticMethodID(screen_, "requestClose", "()V"); check(env);
    home_action_ = env->GetStaticMethodID(screen_, "homeAction", "(I)V"); check(env);
    target_ = env->GetStaticMethodID(screen_, "targetSnapshot", "(Ljava/lang/Object;)[Ljava/lang/Object;"); check(env);
    portrait_ = env->GetStaticMethodID(screen_, "targetTexture", "(Ljava/lang/String;)J"); check(env);
    combat_ = env->GetStaticMethodID(screen_, "combatState", "(I)I"); check(env);
    effects_ = env->GetStaticMethodID(screen_, "effectsSnapshot", "()[Ljava/lang/Object;"); check(env);
    info_ = env->GetStaticMethodID(screen_, "infoSnapshot", "()[Ljava/lang/Object;"); check(env);
    forget_target();
}
OnyxInput MenuInput::frame(JNIEnv* env, uint32_t width, uint32_t height,
                           bool home_requested, int* home_state) {
    poll(env);
    LocalFrame locals(env, 16);
    if (!locals || !screen_) throw std::runtime_error("Menu screen not initialized");
    auto data = static_cast<jdoubleArray>(env->CallStaticObjectMethod(screen_, frame_,
        toggle_.visible() ? JNI_TRUE : JNI_FALSE, home_requested ? JNI_TRUE : JNI_FALSE)); check(env);
    if (!data || env->GetArrayLength(data) != 17) throw std::runtime_error("Invalid menu screen snapshot");
    jdouble values[17];
    env->GetDoubleArrayRegion(data, 0, 17, values); check(env);
    for (auto value : values) if (!std::isfinite(value)) throw std::runtime_error("Non-finite menu screen input");
    if (values[2] < 1 || values[2] > 64) throw std::runtime_error("Invalid Minecraft GUI scale");
    if (values[7] < 0 || values[7] > 2) throw std::runtime_error("Invalid home screen state");
    if (values[8] <= 0 || values[8] > 8) throw std::runtime_error("Invalid display pixel ratio");
    toggle_.set_visible(values[0] != 0);
    if (home_state) *home_state = static_cast<int>(values[7]);

    proxy_requested_ = proxy_requested_ || values[15] != 0;
    OnyxInput input{};

    input.hud_present = values[9] != 0 && values[11] == 0 && values[12] == 0;
    input.hud_visible = input.hud_present && values[10] >= 0 && values[10] <= 2;
    input.hud_target_visible = input.hud_visible && values[10] <= 1;
    input.hud_chat_input = input.hud_visible && values[10] == 1 && values[13] != 0;
    input.mouse_left = input.hud_chat_input && values[14] == 1;
    input.mouse_right = input.hud_chat_input && values[16] == 1;
    input.menu_visible = values[0] != 0 && values[1] != 0;


    input.input_active = values[1] != 0;
    input.event_input = 1;



    const double density = std::round(values[8] * 2.0) / 2.0;
    input.gui_scale = static_cast<float>(std::clamp(
        density >= 2.0 ? 2.0 : static_cast<double>(ui::layout::menu_scale),
        1.0, std::min(values[2], 2.0)));




    input.game_scale = static_cast<float>(std::clamp(values[2], 1.0, 16.0));



    input.display_density = static_cast<float>(std::clamp(values[8], 0.25, 8.0));
    input.mouse_x = static_cast<float>(values[3] * width);
    input.mouse_y = static_cast<float>(values[4] * height);
    input.wheel_x = static_cast<float>(values[5]);
    input.wheel_y = static_cast<float>(values[6]);
    auto queue = static_cast<jintArray>(env->CallStaticObjectMethod(screen_, drain_)); check(env);
    if (!queue) throw std::runtime_error("Missing menu event queue");
    jsize length = env->GetArrayLength(queue);
    if (length % 4 || length > 1024) throw std::runtime_error("Invalid menu event queue");
    std::vector<jint> raw(length);
    if (length) env->GetIntArrayRegion(queue, 0, length, raw.data());
    check(env);
    events_.clear();
    for (jsize i = 0; i < length; i += 4) events_.push_back({raw[i], raw[i+1], raw[i+2], raw[i+3]});
    input.event_count = static_cast<uint32_t>(events_.size());
    input.events = events_.data();
    return input;
}


constexpr float combat_memory_seconds = 60;
int32_t MenuInput::combat(JNIEnv* env, int32_t live_id) {
    if (live_id) {
        combat_id_ = live_id;
        combat_seen_ = std::chrono::steady_clock::now();
        return combat_id_;
    }
    if (!combat_id_ || !combat_ || !screen_) return combat_id_ = 0;
    const float age = std::chrono::duration<float>(std::chrono::steady_clock::now() - combat_seen_).count();


    if (age > combat_memory_seconds) return combat_id_ = 0;
    const auto alive = env->CallStaticIntMethod(screen_, combat_, static_cast<jint>(combat_id_)); check(env);
    if (alive != 1) combat_id_ = 0;
    return combat_id_;
}
void MenuInput::forget_target() {
    portrait_key_.clear();
    portrait_id_ = 0;
    portrait_tail_seconds_ = 0;
    target_seen_ = {};
}
OnyxHudTarget MenuInput::target(JNIEnv* env, jobject entity, float fade_seconds) {
    auto result = read_target(env, entity);
    if (result.valid) {
        portrait_tail_seconds_ = fade_seconds;
        return result;
    }



    portrait_tail_seconds_ = std::max(portrait_tail_seconds_, fade_seconds);



    const float age = std::chrono::duration<float>(std::chrono::steady_clock::now() - target_seen_).count();
    if (!portrait_ || portrait_key_.empty() || fade_seconds <= 0 || age > portrait_tail_seconds_ + .05f) {
        forget_target();
        return {};
    }
    LocalFrame locals(env, 4);
    if (!locals) throw std::runtime_error("Unable to allocate TargetHUD portrait JNI frame");
    auto key = env->NewStringUTF(portrait_key_.c_str()); check(env);
    result = {};
    result.id = portrait_id_;
    result.texture_view = static_cast<uint64_t>(env->CallStaticLongMethod(screen_, portrait_, key)); check(env);

    return result;
}
OnyxHudTarget MenuInput::read_target(JNIEnv* env, jobject entity) {
    OnyxHudTarget result{};
    if (!entity || !target_) return result;
    LocalFrame locals(env, 12);
    if (!locals) throw std::runtime_error("Unable to allocate TargetHUD JNI frame");
    auto snapshot = static_cast<jobjectArray>(env->CallStaticObjectMethod(screen_, target_, entity)); check(env);
    if (!snapshot) return result;
    if (env->GetArrayLength(snapshot) != 5) throw std::runtime_error("Invalid TargetHUD snapshot");
    auto numbers = static_cast<jdoubleArray>(env->GetObjectArrayElement(snapshot, 0)); check(env);
    auto name = static_cast<jbyteArray>(env->GetObjectArrayElement(snapshot, 1)); check(env);
    auto handles = static_cast<jlongArray>(env->GetObjectArrayElement(snapshot, 2)); check(env);
    if (!numbers || !name || !handles || env->GetArrayLength(numbers) != 17
        || env->GetArrayLength(handles) != 1) throw std::runtime_error("Invalid TargetHUD fields");
    double values[17]{};
    env->GetDoubleArrayRegion(numbers, 0, 17, values); check(env);
    for (auto value : values) if (!std::isfinite(value)) return result;
    if (values[0] < INT32_MIN || values[0] > INT32_MAX || values[2] <= 0
        || values[2] > 1e9 || values[6] != 0 || values[7] == 0) return result;
    result.id = static_cast<int32_t>(values[0]);
    result.health = static_cast<float>(std::clamp(values[1], 0.0, values[2]));
    result.max_health = static_cast<float>(values[2]);
    const double hurt = std::clamp(values[3], 0.0, 10.0);
    const double previous = hurt > 0 ? std::min(hurt + 1, 10.0) : 0;
    result.hurt = static_cast<float>(previous + (hurt - previous) * std::clamp(values[4], 0.0, 1.0));
    result.player = values[5] != 0;


    result.absorption = static_cast<float>(std::clamp(values[8], 0.0, 1e9));
    result.self_max_health = static_cast<float>(std::clamp(values[10], 0.0, 1e9));
    result.self_health = static_cast<float>(std::clamp(values[9], 0.0, double(result.self_max_health)));
    result.self_absorption = static_cast<float>(std::clamp(values[11], 0.0, 1e9));


    const bool face = values[12] >= 0 && values[14] > values[12] && values[14] <= 1
        && values[13] >= 0 && values[15] > values[13] && values[15] <= 1
        && values[16] > .05 && values[16] < 20;
    result.face_u0 = static_cast<float>(face ? values[12] : .125);
    result.face_v0 = static_cast<float>(face ? values[13] : .125);
    result.face_u1 = static_cast<float>(face ? values[14] : .25);
    result.face_v1 = static_cast<float>(face ? values[15] : .25);
    result.face_aspect = static_cast<float>(face ? values[16] : 1);
    jlong view{};
    env->GetLongArrayRegion(handles, 0, 1, &view); check(env);
    result.texture_view = static_cast<uint64_t>(view);
    const auto length = env->GetArrayLength(name);
    if (length < 0 || length >= static_cast<jsize>(sizeof(result.name)))
        throw std::runtime_error("Invalid TargetHUD name length");
    std::string raw(static_cast<size_t>(length), '\0');
    if (length > 0) env->GetByteArrayRegion(name, 0, length, reinterpret_cast<jbyte*>(raw.data()));
    check(env);
    auto display = static_cast<jbyteArray>(env->GetObjectArrayElement(snapshot, 4)); check(env);
    if (!display || env->GetArrayLength(display) > 1024)
        throw std::runtime_error("Invalid TargetHUD display name");
    std::string display_name(static_cast<size_t>(env->GetArrayLength(display)), '\0');
    if (!display_name.empty()) env->GetByteArrayRegion(display, 0, static_cast<jsize>(display_name.size()),
                                                       reinterpret_cast<jbyte*>(display_name.data()));
    check(env);

    const auto label = entity_label(strip_formatting(raw), strip_formatting(display_name), true);
    if (!label) return {};
    std::fill(std::begin(result.name), std::end(result.name), '\0');
    std::copy(label->begin(), label->end(), result.name);
    auto key = static_cast<jbyteArray>(env->GetObjectArrayElement(snapshot, 3)); check(env);
    if (!key || env->GetArrayLength(key) > 1024) throw std::runtime_error("Invalid TargetHUD texture key");


    std::string resource(static_cast<size_t>(env->GetArrayLength(key)), '\0');
    if (!resource.empty()) env->GetByteArrayRegion(key, 0, static_cast<jsize>(resource.size()),
                                                  reinterpret_cast<jbyte*>(resource.data()));
    check(env);
    portrait_key_ = std::move(resource);
    portrait_id_ = result.id;
    target_seen_ = std::chrono::steady_clock::now();
    result.valid = 1;
    return result;
}
void MenuInput::effects(JNIEnv* env, OnyxInput& input) {
    effect_rows_.clear();
    input.effect_count = 0;
    input.effects = nullptr;
    input.effect_atlas_view = 0;
    if (!effects_ || !screen_) return;
    LocalFrame locals(env, 8 + ONYX_HUD_EFFECTS);
    if (!locals) throw std::runtime_error("Unable to allocate Potions JNI frame");
    auto snapshot = static_cast<jobjectArray>(env->CallStaticObjectMethod(screen_, effects_)); check(env);
    if (!snapshot) return;
    if (env->GetArrayLength(snapshot) != 3) throw std::runtime_error("Invalid Potions snapshot");
    constexpr jsize stride = 11;
    auto numbers = static_cast<jdoubleArray>(env->GetObjectArrayElement(snapshot, 0)); check(env);
    auto names = static_cast<jobjectArray>(env->GetObjectArrayElement(snapshot, 1)); check(env);
    auto handles = static_cast<jlongArray>(env->GetObjectArrayElement(snapshot, 2)); check(env);
    if (!numbers || !names || !handles || env->GetArrayLength(handles) != 1)
        throw std::runtime_error("Invalid Potions fields");
    const jsize count = env->GetArrayLength(names);
    if (count < 0 || count > ONYX_HUD_EFFECTS || env->GetArrayLength(numbers) != count * stride)
        throw std::runtime_error("Invalid Potions row count");
    jlong view{};
    env->GetLongArrayRegion(handles, 0, 1, &view); check(env);
    std::vector<jdouble> values(static_cast<size_t>(count * stride));
    if (count) env->GetDoubleArrayRegion(numbers, 0, count * stride, values.data());
    check(env);
    for (jsize i = 0; i < count; ++i) {
        const jdouble* row = values.data() + i * stride;
        if (!std::all_of(row, row + stride, [](double v) { return std::isfinite(v); })) continue;
        if (row[0] < 0 || row[0] > INT32_MAX) continue;
        OnyxHudEffect effect{};
        effect.id = static_cast<int32_t>(row[0]);
        effect.amplifier = static_cast<int32_t>(std::clamp(row[1], 0.0, 255.0));
        effect.seconds = static_cast<float>(std::clamp(row[2], 0.0, 1e7));
        effect.infinite = row[3] != 0;
        effect.ambient = row[4] != 0;
        effect.beneficial = row[5] != 0;

        effect.icon = row[10] != 0 && row[6] >= 0 && row[8] > row[6] && row[8] <= 1
            && row[7] >= 0 && row[9] > row[7] && row[9] <= 1;
        effect.u0 = static_cast<float>(row[6]);
        effect.v0 = static_cast<float>(row[7]);
        effect.u1 = static_cast<float>(row[8]);
        effect.v1 = static_cast<float>(row[9]);
        auto name = static_cast<jbyteArray>(env->GetObjectArrayElement(names, i)); check(env);
        if (name) {
            const jsize length = env->GetArrayLength(name);
            if (length < 0 || length > 1024) throw std::runtime_error("Invalid Potions name length");
            std::string text(static_cast<size_t>(length), '\0');
            if (length) env->GetByteArrayRegion(name, 0, length, reinterpret_cast<jbyte*>(text.data()));
            check(env);
            env->DeleteLocalRef(name);

            size_t size = std::min(text.size(), sizeof(effect.name) - 1);
            while (size > 0 && size < text.size() && (static_cast<unsigned char>(text[size]) & 0xC0) == 0x80) --size;
            std::copy_n(text.data(), size, effect.name);
        }
        effect_rows_.push_back(effect);
    }
    input.effect_count = static_cast<uint32_t>(effect_rows_.size());
    input.effects = effect_rows_.empty() ? nullptr : effect_rows_.data();
    input.effect_atlas_view = static_cast<uint64_t>(view);
}
void MenuInput::info(JNIEnv* env, OnyxInput& input) {
    input.hud_info = {};
    if (!info_ || !screen_) return;
    LocalFrame locals(env, 8);
    if (!locals) throw std::runtime_error("Unable to allocate HUD info JNI frame");
    auto snapshot = static_cast<jobjectArray>(env->CallStaticObjectMethod(screen_, info_)); check(env);
    if (!snapshot) return;
    if (env->GetArrayLength(snapshot) != 3) throw std::runtime_error("Invalid HUD info snapshot");
    auto numbers = static_cast<jintArray>(env->GetObjectArrayElement(snapshot, 0)); check(env);
    if (!numbers || env->GetArrayLength(numbers) != 2) throw std::runtime_error("Invalid HUD info numbers");
    jint values[2];
    env->GetIntArrayRegion(numbers, 0, 2, values); check(env);

    const auto text = [&](jsize index, char* out, size_t capacity) {
        auto bytes = static_cast<jbyteArray>(env->GetObjectArrayElement(snapshot, index)); check(env);
        if (!bytes) return;
        const jsize length = env->GetArrayLength(bytes);
        if (length < 0 || length > 4096) throw std::runtime_error("Invalid HUD info text length");
        std::string value(static_cast<size_t>(length), '\0');
        if (length) env->GetByteArrayRegion(bytes, 0, length, reinterpret_cast<jbyte*>(value.data()));
        check(env);
        env->DeleteLocalRef(bytes);
        size_t size = std::min(value.size(), capacity - 1);
        while (size > 0 && size < value.size() && (static_cast<unsigned char>(value[size]) & 0xC0) == 0x80) --size;
        std::copy_n(value.data(), size, out);
        out[size] = '\0';
    };
    text(1, input.hud_info.name, sizeof(input.hud_info.name));
    text(2, input.hud_info.server, sizeof(input.hud_info.server));
    input.hud_info.fps = std::clamp<jint>(values[0], 0, 100000);
    input.hud_info.ping = std::clamp<jint>(values[1], -1, 100000);
    input.hud_info.valid = 1;
}
void MenuInput::reset() {
    forget_target();
    effect_rows_.clear();
    combat_id_ = 0;
    combat_seen_ = {};
    screen_ = nullptr; frame_ = drain_ = close_ = home_action_ = target_ = portrait_ = combat_ = effects_ = info_ = nullptr;
    minecraft_ = glfw_ = nullptr; get_instance_ = get_key_ = nullptr;
    events_.clear();
    toggle_ = {};
}
void MenuInput::request_close(JNIEnv* env) {
    if (!close_) return;
    env->CallStaticVoidMethod(screen_, close_); check(env);
}
void MenuInput::home_action(JNIEnv* env, int action) {
    if (!home_action_ || action <= 0) return;
    env->CallStaticVoidMethod(screen_, home_action_, static_cast<jint>(action)); check(env);
}
}
