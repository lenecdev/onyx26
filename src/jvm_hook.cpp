#include "jvm_hook.hpp"
#include "onyx/jni.hpp"
#include "bridge_bytes.hpp"
#include "aura_transform_bytes.hpp"
#include <cstdio>
#include <cstring>

namespace onyx {
namespace {
bool check(JNIEnv* env) {
    if (!env->ExceptionCheck()) return true;
    env->ExceptionDescribe();
    env->ExceptionClear();
    return false;
}
}
void JNICALL JvmHook::transform(jvmtiEnv* ti, JNIEnv* env, jclass klass, jobject, const char* name,
                                jobject, jint size, const unsigned char* data, jint* new_size, unsigned char** new_data) {
    void* storage = nullptr;
    if (ti->GetEnvironmentLocalStorage(&storage) != JVMTI_ERROR_NONE || !storage || !name || !klass) return;
    auto& hook = *static_cast<JvmHook*>(storage);
    bool target = false;
    for (int i = 0; i < hook.target_count_ && !target; ++i)
        target = std::strcmp(name, hook.targets_[i].name) == 0 && env->IsSameObject(klass, hook.targets_[i].klass);
    if (!target) return;


    if (hook.restoring_) { ++hook.transforms_; return; }
    LocalFrame frame(env, 32);
    if (!frame || env->ExceptionCheck()) return;
    jbyteArray input = env->NewByteArray(size);
    if (!input || !check(env)) return;
    env->SetByteArrayRegion(input, 0, size, reinterpret_cast<const jbyte*>(data));
    if (!check(env)) return;
    auto output = static_cast<jbyteArray>(env->CallStaticObjectMethod(hook.bridge_, hook.transform_, input));
    if (!check(env) || !output) return;
    jsize length = env->GetArrayLength(output);
    unsigned char* result = nullptr;
    if (ti->Allocate(length, &result) != JVMTI_ERROR_NONE) return;
    env->GetByteArrayRegion(output, 0, length, reinterpret_cast<jbyte*>(result));
    if (!check(env)) { ti->Deallocate(result); return; }
    *new_size = length;
    *new_data = result;
    ++hook.transforms_;
}

bool JvmHook::retransform(int expected) {
    jclass classes[max_targets]{};
    for (int i = 0; i < target_count_; ++i) classes[i] = targets_[i].klass;
    transforms_ = 0;
    const auto result = ti_->RetransformClasses(target_count_, classes);
    if (result == JVMTI_ERROR_NONE && transforms_ == expected) return true;
    std::fprintf(stderr, "[onyx] Retransform failed: JVMTI=%d, transformed=%d of %d; restart required.\n",
                 result, transforms_.load(), expected);
    return false;
}

bool JvmHook::install(JavaVM* vm, JNIEnv* env, const Target* targets, int count,
                      const JNINativeMethod* natives, int native_count, bool activate) {
    if (installed_) { set_enabled(env, activate); return true; }
    if (ti_) return false;
    if (!targets || count <= 0 || count > max_targets) return false;
    if (vm->GetEnv(reinterpret_cast<void**>(&ti_), JVMTI_VERSION_1_2) != JNI_OK) return false;
    jvmtiCapabilities potential{};
    if (ti_->GetPotentialCapabilities(&potential) != JVMTI_ERROR_NONE || !potential.can_retransform_classes) return false;
    jvmtiCapabilities requested{};
    requested.can_retransform_classes = 1;
    if (ti_->AddCapabilities(&requested) != JVMTI_ERROR_NONE) return false;
    jobject loader = nullptr;
    if (ti_->GetClassLoader(targets[0].klass, &loader) != JVMTI_ERROR_NONE) return false;
    for (int i = 1; i < count; ++i) {
        jobject other = nullptr;

        if (ti_->GetClassLoader(targets[i].klass, &other) != JVMTI_ERROR_NONE || !env->IsSameObject(loader, other)) return false;
    }



    jclass bridge = nullptr;
    if (jclass loader_class = env->GetObjectClass(loader); loader_class && !env->ExceptionCheck()) {
        if (jmethodID load = env->GetMethodID(loader_class, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
            load && !env->ExceptionCheck()) {
            jstring transform_name = env->NewStringUTF("dev.onyx.bridge.AuraTransform");
            if (!check(env) || !transform_name) return false;
            auto transformer = static_cast<jclass>(env->CallObjectMethod(loader, load, transform_name));
            if (env->ExceptionCheck()) { env->ExceptionClear(); transformer = nullptr; }
            if (!transformer) transformer = env->DefineClass("dev/onyx/bridge/AuraTransform", loader,
                reinterpret_cast<const jbyte*>(aura_transform_bytes), sizeof(aura_transform_bytes));
            if (!check(env) || !transformer) return false;
            jstring name = env->NewStringUTF("dev.onyx.bridge.NativeBridge");
            if (name && !env->ExceptionCheck()) bridge = static_cast<jclass>(env->CallObjectMethod(loader, load, name));
        }
    }
    if (env->ExceptionCheck()) { env->ExceptionClear(); bridge = nullptr; }
    if (!bridge) bridge = env->DefineClass("dev/onyx/bridge/NativeBridge", loader,
        reinterpret_cast<const jbyte*>(bridge_bytes), sizeof(bridge_bytes));
    if (!check(env) || !bridge) return false;
    bridge_ = static_cast<jclass>(env->NewGlobalRef(bridge));
    if (!check(env) || !bridge_) return false;
    target_count_ = count;
    for (int i = 0; i < count; ++i) {
        targets_[i].name = targets[i].name;
        targets_[i].klass = static_cast<jclass>(env->NewGlobalRef(targets[i].klass));
        if (!check(env) || !targets_[i].klass) return false;
    }
    if (env->RegisterNatives(bridge_, natives, native_count) != JNI_OK || !check(env)) return false;
    transform_ = env->GetStaticMethodID(bridge_, "transform", "([B)[B");
    if (!check(env) || !transform_) return false;
    enabled_field_ = env->GetStaticFieldID(bridge_, "enabled", "Z");
    if (!check(env) || !enabled_field_) return false;
    if (ti_->SetEnvironmentLocalStorage(this) != JVMTI_ERROR_NONE) return false;
    jvmtiEventCallbacks callbacks{};
    callbacks.ClassFileLoadHook = transform;
    if (ti_->SetEventCallbacks(&callbacks, sizeof(callbacks)) != JVMTI_ERROR_NONE ||
        ti_->SetEventNotificationMode(JVMTI_ENABLE, JVMTI_EVENT_CLASS_FILE_LOAD_HOOK, nullptr) != JVMTI_ERROR_NONE) return false;
    restoring_ = false;
    if (!retransform(count)) return false;
    installed_ = true;
    set_enabled(env, activate);
    return true;
}
void JvmHook::uninstall(JNIEnv* env) {
    set_enabled(env, false);
    if (ti_) {
        if (installed_) {
            restoring_ = true;
            retransform(target_count_);
            restoring_ = false;
        }
        ti_->SetEventNotificationMode(JVMTI_DISABLE, JVMTI_EVENT_CLASS_FILE_LOAD_HOOK, nullptr);
        jvmtiCapabilities held{};
        held.can_retransform_classes = 1;
        ti_->RelinquishCapabilities(&held);
        ti_->DisposeEnvironment();
        ti_ = nullptr;
    }
    for (int i = 0; i < target_count_; ++i) {
        if (targets_[i].klass) env->DeleteGlobalRef(targets_[i].klass);
        targets_[i] = {};
    }
    target_count_ = 0;
    if (bridge_) env->DeleteGlobalRef(bridge_);
    bridge_ = nullptr;
    transform_ = nullptr;
    enabled_field_ = nullptr;
    transforms_ = 0;
    installed_ = false;
}
void JvmHook::set_enabled(JNIEnv* env, bool value) {
    enabled_ = value;
    if (enabled_field_ && bridge_) {
        env->SetStaticBooleanField(bridge_, enabled_field_, value ? JNI_TRUE : JNI_FALSE);
        check(env);
    }
}
}
