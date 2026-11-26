#pragma once



#include "hypixel_gui/frame.hpp"
#include "modules/hypixel_gui.hpp"
#include "onyx/jni.hpp"
#include <chrono>
#include <jni.h>
#include <string>

namespace onyx::hypixel_gui {
class Source {
    jclass access_{};
    jmethodID configure_{}, snapshot_{}, icons_{}, click_{}, log_{};
    RawMenu raw_;
    View view_;
    bool has_view_{};
    uint64_t version_ = ~0ull;
    bool hold_escape_ = false;

    static std::string utf(JNIEnv* env, jstring value) {
        if (!value) return {};
        const char* chars = env->GetStringUTFChars(value, nullptr);
        if (!chars) { env->ExceptionClear(); return {}; }
        std::string out(chars);
        env->ReleaseStringUTFChars(value, chars);
        return out;
    }

public:
    static constexpr jsize header = 24, slot_stride = 4, text_stride = 3;

    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        configure_ = env->GetStaticMethodID(access_, "configure", "(ZZIZZ)V");
        snapshot_ = env->GetStaticMethodID(access_, "snapshot", "()[Ljava/lang/Object;");
        icons_ = env->GetStaticMethodID(access_, "icons",
            "(Lnet/minecraft/client/renderer/state/gui/GuiRenderState;[I[F)V");
        click_ = env->GetStaticMethodID(access_, "click", "(IIII)V");
        log_ = env->GetStaticMethodID(access_, "log", "(Ljava/lang/String;)V");
        if (env->ExceptionCheck() || !configure_ || !snapshot_ || !icons_ || !click_ || !log_) {
            env->ExceptionClear();
            reset(env);
        }
    }
    void reset(JNIEnv* env) {
        if (env && access_) {

            if (configure_) {
                env->CallStaticVoidMethod(access_, configure_, JNI_FALSE, JNI_FALSE, -1, JNI_FALSE, JNI_FALSE);
                env->ExceptionClear();
            }
            env->DeleteGlobalRef(access_);
        }
        access_ = nullptr;
        configure_ = snapshot_ = icons_ = click_ = log_ = nullptr;
        has_view_ = false;
        version_ = ~0ull;
        hold_escape_ = false;
    }
    bool ready() const { return access_ != nullptr; }



    void configure(JNIEnv* env, const HypixelGuiSnapshot& settings) {
        if (!access_) return;
        env->CallStaticVoidMethod(access_, configure_, settings.enabled ? JNI_TRUE : JNI_FALSE,
                                  settings.everywhere ? JNI_TRUE : JNI_FALSE,
                                  static_cast<jint>(settings.vanilla_key),
                                  settings.enabled && hold_escape_ && !settings.hotkeys_only ? JNI_TRUE : JNI_FALSE,
                                  settings.hotkeys_only ? JNI_TRUE : JNI_FALSE);
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    }


    void hold_escape(bool hold) { hold_escape_ = hold; }


    const View* frame(JNIEnv* env, Input& input) {
        input = {};
        if (!access_) return nullptr;
        LocalFrame locals(env, 16);
        if (!locals) return nullptr;
        auto* result = static_cast<jobjectArray>(env->CallStaticObjectMethod(access_, snapshot_));
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); return nullptr; }
        if (!result || env->GetArrayLength(result) < 4) { has_view_ = false; return nullptr; }
        auto* head = static_cast<jdoubleArray>(env->GetObjectArrayElement(result, 0));
        auto* slots = static_cast<jintArray>(env->GetObjectArrayElement(result, 1));
        auto* texts = static_cast<jobjectArray>(env->GetObjectArrayElement(result, 2));
        auto* events = static_cast<jintArray>(env->GetObjectArrayElement(result, 3));
        if (!head || !slots || !texts || !events || env->GetArrayLength(head) < header) {
            env->ExceptionClear();
            return nullptr;
        }
        jdouble h[header]{};
        env->GetDoubleArrayRegion(head, 0, header, h);
        input.mouse_x = static_cast<float>(h[3]);
        input.mouse_y = static_cast<float>(h[4]);
        input.focused = h[5] != 0;
        input.wheel = static_cast<float>(h[6]);
        input.shift = h[7] != 0;
        input.purchases = static_cast<int>(h[9]);
        input.refusals = static_cast<int>(h[10]);
        for (int i = 0; i < 4; ++i) input.resource_items[static_cast<size_t>(i)] = static_cast<int>(h[11 + i]);
        for (int i = 0; i < 8; ++i) input.category_items[static_cast<size_t>(i)] = static_cast<int>(h[15 + i]);
        input.hotkeys_only = h[23] != 0;
        const jsize event_cells = env->GetArrayLength(events);
        if (event_cells >= 4) {
            std::vector<jint> cells(static_cast<size_t>(event_cells));
            env->GetIntArrayRegion(events, 0, event_cells, cells.data());
            for (jsize i = 0; i + 3 < event_cells; i += 4)
                input.events.push_back({cells[static_cast<size_t>(i)], cells[static_cast<size_t>(i + 1)],
                                        cells[static_cast<size_t>(i + 2)] != 0, cells[static_cast<size_t>(i + 3)]});
        }
        const auto version = static_cast<uint64_t>(h[2]);
        if (version != version_ || !has_view_) {
            RawMenu next;
            next.container_id = static_cast<int>(h[0]);
            next.rows = static_cast<int>(h[1]);
            next.version = version;
            const jsize count = static_cast<jsize>(h[8]);
            if (count < 0 || env->GetArrayLength(slots) < count * slot_stride
                || env->GetArrayLength(texts) < 1 + count * text_stride) return has_view_ ? &view_ : nullptr;
            std::vector<jint> cells(static_cast<size_t>(count * slot_stride));
            if (count) env->GetIntArrayRegion(slots, 0, count * slot_stride, cells.data());
            {
                auto* title = static_cast<jstring>(env->GetObjectArrayElement(texts, 0));
                next.title = parse_line(utf(env, title), 0xFFFFFF);
                env->DeleteLocalRef(title);
            }
            next.slots.resize(static_cast<size_t>(count));
            for (jsize i = 0; i < count; ++i) {
                RawSlot& slot = next.slots[static_cast<size_t>(i)];
                const size_t at = static_cast<size_t>(i * slot_stride);
                slot.count = cells[at];
                if (slot.empty()) continue;
                slot.foil = (cells[at + 1] & 1) != 0;
                slot.item = cells[at + 3];
                for (int part = 0; part < 3; ++part) {
                    auto* value = static_cast<jstring>(env->GetObjectArrayElement(texts, 1 + i * text_stride + part));
                    const std::string text = utf(env, value);
                    env->DeleteLocalRef(value);
                    if (part == 0) slot.path = text;
                    else if (part == 1) slot.name = parse_line(text, 0xFFFFFF);
                    else slot.lore = parse_lines(text, 0xAA00AA);
                }
            }
            raw_ = std::move(next);
            version_ = version;
            view_ = classify(raw_);
            has_view_ = true;
        }
        return &view_;
    }

    void icons(JNIEnv* env, jobject gui_state, const std::vector<Icon>& requests) {
        if (!access_ || !gui_state || requests.empty()) return;
        LocalFrame locals(env, 8);
        if (!locals) return;
        const auto count = static_cast<jsize>(std::min<size_t>(requests.size(), 256));
        std::vector<jint> slots(static_cast<size_t>(count));
        std::vector<jfloat> rects(static_cast<size_t>(count) * 3);
        for (jsize i = 0; i < count; ++i) {
            const Icon& icon = requests[static_cast<size_t>(i)];
            slots[static_cast<size_t>(i)] = icon.slot;
            rects[static_cast<size_t>(i) * 3] = icon.x;
            rects[static_cast<size_t>(i) * 3 + 1] = icon.y;
            rects[static_cast<size_t>(i) * 3 + 2] = icon.size;
        }
        jintArray ids = env->NewIntArray(count);
        jfloatArray boxes = env->NewFloatArray(count * 3);
        if (!ids || !boxes || env->ExceptionCheck()) { env->ExceptionClear(); return; }
        env->SetIntArrayRegion(ids, 0, count, slots.data());
        env->SetFloatArrayRegion(boxes, 0, count * 3, rects.data());
        env->CallStaticVoidMethod(access_, icons_, gui_state, ids, boxes);
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    }


    void log(JNIEnv* env, const std::vector<std::string>& lines) {
        if (!access_) return;
        for (const auto& line : lines) {
            jstring text = env->NewStringUTF(line.c_str());
            if (!text || env->ExceptionCheck()) { env->ExceptionClear(); return; }
            env->CallStaticVoidMethod(access_, log_, text);
            env->DeleteLocalRef(text);
            if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        }
    }

    void click(JNIEnv* env, const std::vector<Click>& clicks) {
        if (!access_) return;
        for (const Click& click : clicks) {
            env->CallStaticVoidMethod(access_, click_, click.container, click.slot, click.button, click.mode);
            if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        }
    }
};
}
