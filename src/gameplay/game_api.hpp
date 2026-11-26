#pragma once
#include <jni.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace onyx::gameplay {
struct JavaError : std::runtime_error {
    std::shared_ptr<_jthrowable> error;
    JavaError(JNIEnv* env, jthrowable value)
        : std::runtime_error("Minecraft API call failed"),
          error(static_cast<jthrowable>(env->NewGlobalRef(value)), [env](jthrowable ref) { if (ref) env->DeleteGlobalRef(ref); }) {}
};
inline void check(JNIEnv* env) {
    if (!env->ExceptionCheck()) return;
    auto error = env->ExceptionOccurred();
    env->ExceptionClear();
    JavaError result(env, error);
    env->DeleteLocalRef(error);
    throw result;
}

struct Ref {
    jobject value{};
    void reset(JNIEnv* env, jobject next = nullptr) {
        jobject retained = next ? env->NewGlobalRef(next) : nullptr;
        check(env);
        if (next && !retained) throw std::runtime_error("Cannot retain gameplay object");
        if (value) env->DeleteGlobalRef(value);
        value = retained;
    }
    operator jobject() const { return value; }
};
struct Bindings {
    jclass type{};
    std::unordered_map<std::string, jmethodID> methods;
};

struct Api {
    JNIEnv* env;
    Bindings& bindings;
    template<class T> static std::string descriptor() {
        if constexpr (std::is_same_v<T, void>) return "V";
        else if constexpr (std::is_same_v<T, bool>) return "Z";
        else if constexpr (std::is_same_v<T, int>) return "I";
        else if constexpr (std::is_same_v<T, float>) return "F";
        else if constexpr (std::is_same_v<T, double>) return "D";
        else if constexpr (std::is_same_v<T, jlong>) return "J";
        else return "Ljava/lang/Object;";
    }
    template<class T> static jvalue argument(T value) {
        jvalue result{};
        if constexpr (std::is_same_v<T, bool>) result.z = value;
        else if constexpr (std::is_same_v<T, int>) result.i = value;
        else if constexpr (std::is_same_v<T, float>) result.f = value;
        else if constexpr (std::is_same_v<T, double>) result.d = value;
        else if constexpr (std::is_same_v<T, jlong>) result.j = value;
        else result.l = value;
        return result;
    }
    template<class R = jobject, class... Args> R call(const char* name, Args... args) {
        const std::string signature = "(" + (std::string{} + ... + descriptor<Args>()) + ")" + descriptor<R>();
        auto key = std::string(name) + signature;
        auto found = bindings.methods.find(key);
        jmethodID id{};
        if (found != bindings.methods.end()) id = found->second;
        else {
            id = env->GetStaticMethodID(bindings.type, name, signature.c_str()); check(env);
            if (!id) throw std::runtime_error("Missing game API: " + key);
            bindings.methods.emplace(key, id);
        }
        const jvalue parameters[]{argument(args)..., jvalue{}};
        if constexpr (std::is_same_v<R, void>) { env->CallStaticVoidMethodA(bindings.type, id, parameters); check(env); }
        else {
            R result;
            if constexpr (std::is_same_v<R, bool>) result = env->CallStaticBooleanMethodA(bindings.type, id, parameters);
            else if constexpr (std::is_same_v<R, int>) result = env->CallStaticIntMethodA(bindings.type, id, parameters);
            else if constexpr (std::is_same_v<R, float>) result = env->CallStaticFloatMethodA(bindings.type, id, parameters);
            else if constexpr (std::is_same_v<R, double>) result = env->CallStaticDoubleMethodA(bindings.type, id, parameters);
            else if constexpr (std::is_same_v<R, jlong>) result = env->CallStaticLongMethodA(bindings.type, id, parameters);
            else result = env->CallStaticObjectMethodA(bindings.type, id, parameters);
            check(env); return result;
        }
    }
    bool same(jobject a, jobject b) const { return env->IsSameObject(a, b); }
    jobject text(const std::u16string& value) {
        const std::vector<jchar> chars(value.begin(), value.end());
        auto result = env->NewString(chars.data(), static_cast<jsize>(chars.size())); check(env); return result;
    }
    jobject text(const char* value) { auto result = env->NewStringUTF(value); check(env); return result; }
    std::u16string string(jobject value) {
        if (!value) throw std::runtime_error("Null gameplay string");
        auto s = static_cast<jstring>(value);
        auto size = env->GetStringLength(s); check(env);
        auto chars = env->GetStringChars(s, nullptr); check(env);
        if (!chars) throw std::runtime_error("Cannot read gameplay string");
        std::u16string result(chars, chars + size);
        env->ReleaseStringChars(s, chars); return result;
    }
    jobject invoke(jobject method, jobject receiver, std::initializer_list<jobject> args = {}) {
        auto values = static_cast<jobjectArray>(call("arguments", static_cast<int>(args.size())));
        int index = 0;
        for (auto value : args) { env->SetObjectArrayElement(values, index++, value); check(env); }
        return call("invoke", method, receiver, values);
    }
    jobject method(jobject type, const char* name, std::initializer_list<jobject> types = {}) {
        auto parameters = static_cast<jobjectArray>(call("parameterTypes", static_cast<int>(types.size())));
        int index = 0;
        for (auto value : types) { env->SetObjectArrayElement(parameters, index++, value); check(env); }
        return call("publicMethod", type, text(name), parameters);
    }
};
}
