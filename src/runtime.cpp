#include "onyx/api.h"
#include "onyx/jni.hpp"
#include "minecraft.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#include <pthread.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <cstring>
#endif
#endif

namespace {
using namespace std::chrono_literals;
struct Runtime {
    std::mutex lifecycle;
    std::mutex wait_mutex;
    std::condition_variable wake;
#ifdef _WIN32
    HANDLE worker{};
#else
    pthread_t worker{};
#endif
    bool running{};
    std::atomic<bool> stop{false};
    std::atomic<OnyxRuntimeState> state{ONYX_STOPPED};
    std::atomic<int> java_major{0};
};


Runtime& runtime() { static Runtime* value = new Runtime; return *value; }

JavaVM* find_vm() {
    using GetVMs = jint (JNICALL*)(JavaVM**, jsize, jsize*);
#ifdef _WIN32
    HMODULE module = GetModuleHandleW(L"jvm.dll");
    auto get_vms = module ? reinterpret_cast<GetVMs>(GetProcAddress(module, "JNI_GetCreatedJavaVMs")) : nullptr;
#else
    auto get_vms = reinterpret_cast<GetVMs>(dlsym(RTLD_DEFAULT, "JNI_GetCreatedJavaVMs"));
#endif
    if (!get_vms) return nullptr;
    JavaVM* vm = nullptr;
    jsize count = 0;
    return get_vms(&vm, 1, &count) == JNI_OK && count == 1 ? vm : nullptr;
}

int java_version(JNIEnv* env) {
    onyx::LocalFrame frame(env);
    if (!frame) return 0;
    jclass system = env->FindClass("java/lang/System");
    if (!system || env->ExceptionCheck()) return 0;
    jmethodID get = env->GetStaticMethodID(system, "getProperty", "(Ljava/lang/String;)Ljava/lang/String;");
    if (!get || env->ExceptionCheck()) return 0;
    jstring key = env->NewStringUTF("java.specification.version");
    if (!key || env->ExceptionCheck()) return 0;
    auto value = static_cast<jstring>(env->CallStaticObjectMethod(system, get, key));
    if (!value || env->ExceptionCheck()) return 0;
    const char* chars = env->GetStringUTFChars(value, nullptr);
    if (!chars) return 0;
    const int version = std::atoi(chars);
    env->ReleaseStringUTFChars(value, chars);
    return version;
}

void work() {
    auto& r = runtime();
    try {
        JavaVM* vm = nullptr;
        const auto deadline = std::chrono::steady_clock::now() + 15s;
        while (!r.stop && !(vm = find_vm()) && std::chrono::steady_clock::now() < deadline) {
            std::unique_lock lock(r.wait_mutex);
            r.wake.wait_for(lock, 100ms, [&] { return r.stop.load(); });
        }
        if (r.stop) return;
        onyx::JniThread attached(vm);
        JNIEnv* env = attached.get();
        if (!env) {
            r.state = ONYX_FAILED;
            std::fprintf(stderr, "[onyx] No accessible JVM / JNI attachment failed.\n");
            return;
        }
        r.java_major = java_version(env);
        if (env->ExceptionCheck()) {
            env->ExceptionDescribe();
            env->ExceptionClear();
        }
        if (!r.java_major) {
            r.state = ONYX_FAILED;
            return;
        }
        r.state = ONYX_ATTACHED;
        std::fprintf(stderr, "[onyx] JNI attached; Java %d; Vulkan loader %s.\n",
                     r.java_major.load(), onyx_vulkan_loader_present() ? "present" : "not detected");
        if (!r.stop && r.java_major == 25) onyx::minecraft::install(vm, env);
        std::unique_lock lock(r.wait_mutex);
        r.wake.wait(lock, [&] { return r.stop.load(); });
        lock.unlock();
        onyx::minecraft::stop(env);

    } catch (...) {
        r.state = ONYX_FAILED;
        std::fprintf(stderr, "[onyx] Runtime worker failed.\n");
    }
}
#ifdef _WIN32
DWORD WINAPI worker_entry(LPVOID) { work(); return 0; }
#else
void* worker_entry(void*) { work(); return nullptr; }
#endif
}

void onyx_start() {
    auto& r = runtime();
    std::lock_guard lock(r.lifecycle);
    if (r.running) return;
    r.stop = false;
    r.java_major = 0;
    r.state = ONYX_WAITING_FOR_JVM;
#ifdef _WIN32
    r.worker = CreateThread(nullptr, 0, worker_entry, nullptr, 0, nullptr);
    r.running = r.worker != nullptr;
#else
    r.running = pthread_create(&r.worker, nullptr, worker_entry, nullptr) == 0;
#endif
    if (!r.running) r.state = ONYX_FAILED;
}
void onyx_stop() {
    auto& r = runtime();
    std::lock_guard lock(r.lifecycle);
    { std::lock_guard wait_lock(r.wait_mutex); r.stop = true; }
    r.wake.notify_all();
    if (r.running) {
#ifdef _WIN32
        WaitForSingleObject(r.worker, INFINITE);
        CloseHandle(r.worker);
        r.worker = nullptr;
#else
        pthread_join(r.worker, nullptr);
#endif
        r.running = false;
    }
    r.java_major = 0;
    r.state = ONYX_STOPPED;
}
OnyxRuntimeState onyx_runtime_state() { return runtime().state.load(); }
int onyx_java_major_version() { return runtime().java_major.load(); }
int onyx_vulkan_loader_present() {
#ifdef _WIN32
    return GetModuleHandleW(L"vulkan-1.dll") != nullptr;
#elif defined(__APPLE__)
    for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
        const char* image = _dyld_get_image_name(i);
        if (image && (std::strstr(image, "libvulkan") || std::strstr(image, "MoltenVK"))) return 1;
    }
    return 0;
#else
    for (const char* name : {"libvulkan.so.1", "libvulkan.so"}) {
        if (void* module = dlopen(name, RTLD_NOLOAD | RTLD_LAZY)) {
            dlclose(module);
            return 1;
        }
    }
    return 0;
#endif
}

#ifdef _WIN32
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);


        onyx_start();
    }
    return TRUE;
}
#else
__attribute__((constructor)) static void loaded() { onyx_start(); }
#endif
