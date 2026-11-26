#pragma once
#include <jni.h>

namespace onyx {

class JniThread {
public:
    explicit JniThread(JavaVM* vm) : vm_(vm) {
        if (!vm_) return;
        const jint result = vm_->GetEnv(reinterpret_cast<void**>(&env_), JNI_VERSION_1_8);
        if (result == JNI_EDETACHED) {
            JavaVMAttachArgs args{JNI_VERSION_1_8, const_cast<char*>("onyx-worker"), nullptr};
            attached_ = vm_->AttachCurrentThreadAsDaemon(reinterpret_cast<void**>(&env_), &args) == JNI_OK;
            if (!attached_) env_ = nullptr;
        } else if (result != JNI_OK) {
            env_ = nullptr;
        }
    }
    ~JniThread() { if (attached_) vm_->DetachCurrentThread(); }
    JniThread(const JniThread&) = delete;
    JniThread& operator=(const JniThread&) = delete;
    JNIEnv* get() const { return env_; }
private:
    JavaVM* vm_{};
    JNIEnv* env_{};
    bool attached_{};
};

class LocalFrame {
public:
    explicit LocalFrame(JNIEnv* env, jint capacity = 32)
        : env_(env), active_(env && env->PushLocalFrame(capacity) == JNI_OK) {}
    ~LocalFrame() { if (active_) env_->PopLocalFrame(nullptr); }
    explicit operator bool() const { return active_; }
    LocalFrame(const LocalFrame&) = delete;
    LocalFrame& operator=(const LocalFrame&) = delete;
private:
    JNIEnv* env_;
    bool active_;
};
}
