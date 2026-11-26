#include "minecraft.hpp"
#include "accounts.hpp"
#include "accounts_jni.hpp"
#include "now_playing/now_playing.hpp"
#include "commands.hpp"
#include "config_directory.hpp"
#include "home_timing.hpp"
#include "overlay_modules.hpp"
#include "jvm_hook.hpp"
#include "boxes_source.hpp"
#include "block_esp_source.hpp"
#include "bed_plates_source.hpp"
#include "block_overlay_source.hpp"
#include "arrows_source.hpp"
#include "trajectory_source.hpp"
#include "jump_circles_source.hpp"
#include "esp_source.hpp"
#include "hypixel_gui/source.hpp"
#include "gui_animations_source.hpp"
#include "hand_source.hpp"
#include "hud_layout_source.hpp"
#include "glow_state.hpp"
#include "world_fade.hpp"
#include "menu_input.hpp"
#include "module_input.hpp"
#include "menu_bytes.hpp"
#include "aura_bytes.hpp"
#include "modules/boxes.hpp"
#include "modules/storage_esp.hpp"
#include "modules/bed_esp.hpp"
#include "modules/block_finder.hpp"
#include "modules/bed_plates.hpp"
#include "modules/arrows.hpp"
#include "modules/jump_circles.hpp"
#include "modules/block_overlay.hpp"
#include "modules/item_esp.hpp"
#include "modules/target_esp.hpp"
#include "target_esp_source.hpp"
#include "modules/killaura.hpp"
#include "modules/fog.hpp"
#include "modules/shaders.hpp"
#include "shaders_policy.hpp"
#include "modules/skybox.hpp"
#include "modules/zoom.hpp"
#include "modules/freecam.hpp"
#include "modules/norender.hpp"
#include "modules/freelook.hpp"
#include "modules/ambience.hpp"
#include "weather/autumn.hpp"
#include "weather/runtime.hpp"
#include "weather_audio.hpp"
#include "modules/scaffold.hpp"
#include "modules/nodelay.hpp"
#include "ui/preferences.hpp"
#include "gameplay/aura.hpp"
#include "onyx/api.h"
#include "onyx/jni.hpp"
#include <algorithm>
#include <atomic>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <thread>

namespace onyx::minecraft {
namespace {
struct State {
    JvmHook hook;
    jobject loader{};
    jclass vk_class{};
    jclass const_class{};
    jclass minecraft_class{};
    jclass glfw_class{};
    jclass menu_class{};
    jclass aura_class{};
    jclass inventory_icons{};
    jmethodID inventory_icons_render{},inventory_icons_close{};
    jmethodID aura_start{}, aura_stop{}, aura_shutdown{}, aura_friend{};
    jclass chat_screen_class{};
    jclass pause_screen_class{};
    jclass component_class{};
    jclass style_class{};
    jclass boolean_class{};
    jclass util_class{};
    MenuInput menu_input;
    BoxesSource boxes;
    BlockEspSource blocks;
    BlockFinderSource block_finder;
    BedPlatesSource bed_plates;
    ArrowsSource arrows;
    TrajectorySource trajectory;
    JumpCirclesSource jump_circles;
    BlockOverlaySource block_overlay;
    EspSource esp;

    onyx::hypixel_gui::Source hypixel_gui;
    onyx::GuiAnimationsSource gui_animations;
    onyx::HandSource hand;


    struct {
        int effect{};
        float size = 1;


        float tint[3] = {0.91f, 0.96f, 1.0f};
        float frost = 0.6f, reflect = 0.5f, thickness = 0.5f;



        float sky[3] = {0.62f, 0.75f, 1.0f};
        float zenith[3] = {0.47f, 0.65f, 1.0f};
        float up[3] = {0, 1, 0};
        float sun[3] = {0, 1, 0};
        float sun_visible{};
        float hud_fov = 70.0f;
        float level[2] = {1.0f, 1.0f};
        bool scene_failed{};
    } hand_effect;
    onyx::HudLayoutSource hud_layout;
    TargetEspSource target_esp;
    jobject encoder_ref{};
    VkDevice device{};
    VkFormat format = VK_FORMAT_UNDEFINED;
    PFN_vkEndCommandBuffer end_commands{};
    PFN_vkDeviceWaitIdle wait_idle{};
    std::thread::id render_thread;
    std::chrono::steady_clock::time_point previous;
    std::array<jlong, 2> buffer_submits{};
    unsigned frame_index{};


    std::array<jlong, 2> world_submits{};
    unsigned world_frame_index{};
    float world_scale = 1;
    bool world_failed{};


    bool icons_failed{};
    jlong last_submit = -1;
    bool attempted{};


    bool fog_reported{};

    bool shaders_reported{};


    ShaderLightFader shader_lights;
    std::chrono::steady_clock::time_point shader_lights_clock{};
    bool shader_lights_timed{};

    bool target_esp_reported{};


    bool target_depth_failed{};


    bool glow_reported{};



    GlowState glow;
    jclass glow_class{};
    jfieldID glow_owns{};

    jmethodID glow_take{};




    bool glow_claimed{};




    bool glow_declined{};
    std::chrono::steady_clock::time_point glow_retry{};



    jclass background_class{};


    jclass title_screen_class{};
    jfieldID background_painting{};

    bool skybox_reported{};


    float skybox_phase_value{};
    std::chrono::steady_clock::time_point skybox_previous;
    bool skybox_timed{};

    ZoomRuntime zoom;
    std::chrono::steady_clock::time_point zoom_previous;
    bool zoom_timed{};

    FreeCameraRuntime free_camera;
    std::chrono::steady_clock::time_point free_camera_previous;
    bool free_camera_timed{};
    jclass camera_access_class{};
    jmethodID camera_access_type{};


    weather::Runtime weather;
    std::chrono::steady_clock::time_point weather_previous;
    bool weather_timed{};
    bool weather_failed{};
    jclass weather_class{};
    jmethodID weather_heights{}, weather_play{};
    weather::Audio weather_audio;
    bool weather_audio_failed{};
    bool weather_noticed[8]{};
    AmbienceRebuild ambience_rebuild;
    std::chrono::steady_clock::time_point ambience_previous;
    bool ambience_timed{};
    jclass options_class{};
    jfieldID options_smooth{};
    jfieldID minecraft_options{};
    jmethodID minecraft_instance{};
    std::filesystem::path configs;

    float intro_seconds{};
    HomeSession home;
};
State& state() { static auto* s = new State; return *s; }



constexpr int box_entity_limit = 512;


constexpr int block_box_limit = 2048;
struct Java {
    JNIEnv* env;
    void check() {
        if (env->ExceptionCheck()) throw std::runtime_error("JNI lookup/call failed (renderer version or loader mismatch)");
    }
    jclass type(jobject object) {
        if (!object) throw std::runtime_error("Null renderer object");
        auto result = env->GetObjectClass(object); check(); return result;
    }
    jmethodID method(jobject object, const char* name, const char* signature) {
        auto result = env->GetMethodID(type(object), name, signature); check();
        if (!result) throw std::runtime_error(name); return result;
    }
    jfieldID field(jobject object, const char* name, const char* signature) {
        auto result = env->GetFieldID(type(object), name, signature); check();
        if (!result) throw std::runtime_error(name); return result;
    }
    template<class... Args> jobject call(jobject object, const char* name, const char* signature, Args... args) {
        auto result = maybe(object, name, signature, args...);
        if (!result) throw std::runtime_error(std::string("Null return: ") + name); return result;
    }



    template<class... Args> jobject maybe(jobject object, const char* name, const char* signature,
                                          Args... args) {
        auto id = method(object, name, signature);
        auto result = env->CallObjectMethod(object, id, args...); check();
        return result;
    }
    template<class... Args> jint integer(jobject object, const char* name, const char* signature, Args... args) {
        auto id = method(object, name, signature);
        auto result = env->CallIntMethod(object, id, args...); check(); return result;
    }
    jlong address(jobject object) {
        auto id = method(object, "address", "()J");
        auto result = env->CallLongMethod(object, id); check();
        if (!result) throw std::runtime_error("Null Vulkan dispatchable handle"); return result;
    }
    jobject get(jobject object, const char* name, const char* signature) {
        auto result = env->GetObjectField(object, field(object, name, signature)); check();
        if (!result) throw std::runtime_error(std::string("Null field: ") + name); return result;
    }
    jlong long_field(jobject object, const char* name) {
        auto result = env->GetLongField(object, field(object, name, "J")); check(); return result;
    }
    jclass load(const char* name) {
        jstring text = env->NewStringUTF(name); check();
        return static_cast<jclass>(call(state().loader, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;", text));
    }
};


jclass find_in_loader(JNIEnv* env, jobject loader, const char* binary_name) {
    jclass loader_class = env->GetObjectClass(loader);
    if (!loader_class || env->ExceptionCheck()) { env->ExceptionClear(); return nullptr; }
    auto id = env->GetMethodID(loader_class, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    if (!id || env->ExceptionCheck()) { env->ExceptionClear(); return nullptr; }
    jstring name = env->NewStringUTF(binary_name);
    if (!name || env->ExceptionCheck()) { env->ExceptionClear(); return nullptr; }
    auto result = static_cast<jclass>(env->CallObjectMethod(loader, id, name));
    if (env->ExceptionCheck()) { env->ExceptionClear(); return nullptr; }
    return result;
}
jobject client(JNIEnv* env) {
    Java j{env};
    auto id = env->GetStaticMethodID(state().minecraft_class, "getInstance", "()Lnet/minecraft/client/Minecraft;"); j.check();
    if (!id) throw std::runtime_error("Missing Minecraft.getInstance");
    auto result = env->CallStaticObjectMethod(state().minecraft_class, id); j.check();
    if (!result) throw std::runtime_error("No Minecraft client instance");
    return result;
}

const std::filesystem::path& configs_directory() {
    auto& s = state();
    if (s.configs.empty()) s.configs = shared_configs_directory();
    return s.configs;
}


jobject styled_part(JNIEnv* env, const ChatSpan& span) {
    auto& s = state();
    Java j{env};
    jstring text = env->NewStringUTF(span.text.c_str()); j.check();
    if (!text) throw std::runtime_error("Cannot build chat text");
    auto literal = env->GetStaticMethodID(s.component_class, "literal",
        "(Ljava/lang/String;)Lnet/minecraft/network/chat/MutableComponent;"); j.check();
    jobject part = env->CallStaticObjectMethod(s.component_class, literal, text); j.check();
    auto empty = env->GetStaticFieldID(s.style_class, "EMPTY", "Lnet/minecraft/network/chat/Style;"); j.check();
    jobject style = env->GetStaticObjectField(s.style_class, empty); j.check();
    if (!style) throw std::runtime_error("Missing Style.EMPTY");
    auto with_color = env->GetMethodID(s.style_class, "withColor", "(I)Lnet/minecraft/network/chat/Style;"); j.check();

    style = env->CallObjectMethod(style, with_color, static_cast<jint>(span.color & 0xFFFFFFu)); j.check();
    if (span.bold) {
        auto with_bold = env->GetMethodID(s.style_class, "withBold",
            "(Ljava/lang/Boolean;)Lnet/minecraft/network/chat/Style;"); j.check();
        jobject yes = env->GetStaticObjectField(s.boolean_class,
            env->GetStaticFieldID(s.boolean_class, "TRUE", "Ljava/lang/Boolean;")); j.check();
        style = env->CallObjectMethod(style, with_bold, yes); j.check();
    }
    auto with_style = j.method(part, "withStyle", "(Lnet/minecraft/network/chat/Style;)Lnet/minecraft/network/chat/MutableComponent;");
    jobject result = env->CallObjectMethod(part, with_style, style); j.check();
    if (!result) throw std::runtime_error("Null styled chat component");
    return result;
}
void print_chat(JNIEnv* env, const ChatLine& line) {
    LocalFrame frame(env, 128);
    if (!frame) return;
    Java j{env};
    jobject gui = j.get(client(env), "gui", "Lnet/minecraft/client/gui/Gui;");
    jobject hud = j.get(gui, "hud", "Lnet/minecraft/client/gui/Hud;");
    jobject chat = j.call(hud, "getChat", "()Lnet/minecraft/client/gui/components/ChatComponent;");
    auto empty = env->GetStaticMethodID(state().component_class, "empty",
        "()Lnet/minecraft/network/chat/MutableComponent;"); j.check();
    jobject message = env->CallStaticObjectMethod(state().component_class, empty); j.check();
    if (!message) throw std::runtime_error("Cannot build a chat component");
    auto append = j.method(message, "append", "(Lnet/minecraft/network/chat/Component;)Lnet/minecraft/network/chat/MutableComponent;");

    unsigned accent = ui::Preferences{}.accent;
    with_modules([&](ModuleManager& modules) { accent = ui::preferences(modules).accent; });
    for (const auto& span : chat_spans(line, accent)) {
        if (span.text.empty()) continue;
        env->CallObjectMethod(message, append, styled_part(env, span)); j.check();
    }
    auto add = j.method(chat, "addClientSystemMessage", "(Lnet/minecraft/network/chat/Component;)V");
    env->CallVoidMethod(chat, add, message); j.check();
}
void open_folder(JNIEnv* env, const std::filesystem::path& path) {
    LocalFrame frame(env, 16);
    if (!frame) return;
    Java j{env};
    auto platform = env->GetStaticMethodID(state().util_class, "getPlatform", "()Lnet/minecraft/util/Util$OS;"); j.check();
    jobject os = env->CallStaticObjectMethod(state().util_class, platform); j.check();
    if (!os) throw std::runtime_error("No platform helper");
    jclass path_class = env->FindClass("java/nio/file/Path"); j.check();
    jclass string_class = env->FindClass("java/lang/String"); j.check();
    auto of = env->GetStaticMethodID(path_class, "of", "(Ljava/lang/String;[Ljava/lang/String;)Ljava/nio/file/Path;"); j.check();

    const auto utf16 = path.u16string();
    const std::vector<jchar> chars(utf16.begin(), utf16.end());
    jstring first = env->NewString(chars.data(), static_cast<jsize>(chars.size())); j.check();
    jobjectArray rest = env->NewObjectArray(0, string_class, nullptr); j.check();
    jobject target = env->CallStaticObjectMethod(path_class, of, first, rest); j.check();
    auto open = j.method(os, "openPath", "(Ljava/nio/file/Path;)V");
    env->CallVoidMethod(os, open, target); j.check();
}

std::array<double, KillAuraModule::snapshot_size> aura_snapshot() {
    std::array<double, KillAuraModule::snapshot_size> values{};
    with_modules([&](ModuleManager& modules) {
        auto* aura = dynamic_cast<KillAuraModule*>(modules.find("killaura"));
        if (!aura) throw std::runtime_error("Missing KillAura module");
        values = aura->snapshot();
    });
    return values;
}
AutoSprintSnapshot autosprint_snapshot() {
    AutoSprintSnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* sprint = dynamic_cast<AutoSprintModule*>(modules.find("autosprint"));
        if (!sprint) throw std::runtime_error("Missing AutoSprint module");
        values = sprint->snapshot();
    });
    return values;
}
VelocitySnapshot velocity_snapshot() {
    VelocitySnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* velocity=dynamic_cast<VelocityModule*>(modules.find("velocity"));
        if(!velocity)throw std::runtime_error("Missing Velocity module");
        values=velocity->snapshot();
    });
    return values;
}
SafeWalkSnapshot safewalk_snapshot() {
    SafeWalkSnapshot values;
    with_modules([&](ModuleManager& modules) {
        if(auto* module=dynamic_cast<SafeWalkModule*>(modules.find("safewalk")))values=module->snapshot();
    });
    return values;
}
NoFallSnapshot nofall_snapshot() {
    NoFallSnapshot values;
    with_modules([&](ModuleManager& modules) {
        if(auto* module=dynamic_cast<NoFallModule*>(modules.find("nofall")))values=module->snapshot();
    });
    return values;
}
NoSlowSnapshot noslow_snapshot() {
    NoSlowSnapshot values;
    with_modules([&](ModuleManager& modules) {
        if(auto* module=dynamic_cast<NoSlowModule*>(modules.find("noslow")))values=module->snapshot();
    });
    return values;
}
NoHungerSnapshot nohunger_snapshot() {
    NoHungerSnapshot values;
    with_modules([&](ModuleManager& modules) {
        if(auto* module=dynamic_cast<NoHungerModule*>(modules.find("nohunger")))values=module->snapshot();
    });
    return values;
}
SkyboxSnapshot skybox_snapshot() {
    SkyboxSnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* skybox = dynamic_cast<SkyboxModule*>(modules.find("skybox"));
        if (!skybox) throw std::runtime_error("Missing Skybox module");
        values = skybox->snapshot(ui::preferences(modules).accent);
    });
    return values;
}
GlowSnapshot glow_snapshot() {
    GlowSnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* glow = dynamic_cast<GlowModule*>(modules.find("glow"));
        if (!glow) throw std::runtime_error("Missing GlowESP module");
        const auto prefs = ui::preferences(modules);
        values = glow->snapshot(prefs.accent);
        values.friend_color = prefs.friend_color;
    });
    return values;
}



float glow_clock() {
    static const auto epoch = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - epoch).count();
    return static_cast<float>(std::fmod(seconds, glow_time_wrap));
}



void disable_glow(JNIEnv* env, const char* reason) {
    std::fprintf(stderr, "[onyx] GlowESP disabled: %s\n", reason);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    try {
        with_modules([](ModuleManager& modules) {
            if (auto* glow = modules.find("glow")) glow->set_enabled(false);
        });
    } catch (...) {}
}
jint JNICALL no_render(JNIEnv*, jclass, jboolean burning,jint hurt,jint player) {
    unsigned flags=0;
    with_modules([&](ModuleManager& modules) {
        if(auto* module=dynamic_cast<NoRenderModule*>(modules.find("norender"))) {
            module->burning=burning;module->observe_hurt(hurt,player);flags=module->flags();
        }
    });
    return static_cast<jint>(flags);
}
FogSnapshot fog_snapshot() {
    FogSnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* fog = dynamic_cast<FogModule*>(modules.find("fog"));
        if (!fog) throw std::runtime_error("Missing Fog module");
        values = fog->snapshot(ui::preferences(modules).accent);
    });





    values.zoom = zoom_ease(state().zoom.progress());
    return values;
}


ShadersSnapshot shaders_snapshot(JumpCirclesSnapshot& circles) {
    ShadersSnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* shaders = dynamic_cast<ShadersModule*>(modules.find("shaders"));
        if (!shaders) throw std::runtime_error("Missing Shaders module");
        const unsigned accent = ui::preferences(modules).accent;
        values = shaders->snapshot(accent);
        if (auto* jumps = dynamic_cast<JumpCirclesModule*>(modules.find("jumpcircles")))
            circles = jumps->snapshot(accent);



        if (auto* glow = dynamic_cast<GlowModule*>(modules.find("glow"))) {
            const auto looks = glow->snapshot(accent);
            values.glow_spread = static_cast<float>(looks.radius / 14.0 * 2.0);
            values.glow_gain = static_cast<float>(looks.intensity / 40.0);
        }
    });
    return values;
}
ZoomSnapshot zoom_snapshot() {
    ZoomSnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* zoom = dynamic_cast<ZoomModule*>(modules.find("zoom"));
        if (!zoom) throw std::runtime_error("Missing Zoom module");
        values = zoom->snapshot();
    });
    return values;
}



FreeCameraSnapshot free_camera_snapshot() {
    FreeCameraSnapshot values;
    const FreeCameraMode holding = state().free_camera.mode();
    with_modules([&](ModuleManager& modules) {
        auto* freecam = dynamic_cast<FreeCamModule*>(modules.find("freecam"));
        auto* freelook = dynamic_cast<FreeLookModule*>(modules.find("freelook"));
        if (!freecam || !freelook) throw std::runtime_error("Missing free camera modules");
        if (freecam->enabled() && freelook->enabled())
            (holding == FreeCameraMode::Fly ? static_cast<Module*>(freecam) : freelook)->set_enabled(false);
        freecam->fill(values);
        freelook->fill(values);
    });
    return values;
}
WeatherSnapshot weather_snapshot() {
    WeatherSnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* ambience = dynamic_cast<AmbienceModule*>(modules.find("ambience"));
        if (!ambience) throw std::runtime_error("Missing Ambience module");
        values = ambience->weather_snapshot(ui::preferences(modules).accent);
    });
    return values;
}
AmbienceSnapshot ambience_snapshot() {
    AmbienceSnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* ambience = dynamic_cast<AmbienceModule*>(modules.find("ambience"));
        if (!ambience) throw std::runtime_error("Missing Ambience module");
        values = ambience->snapshot(ui::preferences(modules).accent);
    });
    return values;
}
HitSoundSnapshot hitsound_snapshot() {
    HitSoundSnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* hitsound = dynamic_cast<HitSoundModule*>(modules.find("hitsound"));
        if (!hitsound) throw std::runtime_error("Missing HitSound module");
        values = hitsound->snapshot();
    });
    return values;
}
ParticlesSnapshot particles_snapshot() {
    ParticlesSnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* particles = dynamic_cast<ParticlesModule*>(modules.find("particles"));
        if (!particles) throw std::runtime_error("Missing Particles module");
        values = particles->snapshot();
    });
    return values;
}
NoDelaySnapshot nodelay_snapshot() {
    NoDelaySnapshot values;
    with_modules([&](ModuleManager& modules) {
        auto* nodelay = dynamic_cast<NoDelayModule*>(modules.find("nodelay"));
        if (!nodelay) throw std::runtime_error("Missing NoDelay module");
        values = nodelay->snapshot();
    });
    return values;
}
gameplay::scaffold::Config scaffold_snapshot() {
    gameplay::scaffold::Config result;
    with_modules([&](ModuleManager& modules) {
        auto* scaffold=dynamic_cast<ScaffoldModule*>(modules.find("scaffold"));
        if(!scaffold)throw std::runtime_error("Missing Scaffold module");
        result=scaffold->snapshot();
    });
    return result;
}
BedBreakerSnapshot bedbreaker_snapshot() {
    BedBreakerSnapshot result;
    with_modules([&](ModuleManager& modules) {
        auto* breaker=dynamic_cast<BedBreakerModule*>(modules.find("bedbreaker"));
        if(!breaker)throw std::runtime_error("Missing BedBreaker module");
        result=breaker->snapshot();
    });
    return result;
}
FastMineSnapshot fastmine_snapshot() {
    FastMineSnapshot result;
    with_modules([&](ModuleManager& modules) {
        auto* fastmine=dynamic_cast<FastMineModule*>(modules.find("fastmine"));
        if(!fastmine)throw std::runtime_error("Missing FastMine module");
        result=fastmine->snapshot();
    });
    return result;
}
template<class M, class S> S lag_snapshot(const char* id) {
    S result;
    with_modules([&](ModuleManager& modules) {
        auto* module=dynamic_cast<M*>(modules.find(id));
        if(!module)throw std::runtime_error(std::string("Missing lag module: ")+id);
        result=module->snapshot();
    });
    return result;
}
BacktrackSnapshot backtrack_snapshot() { return lag_snapshot<BacktrackModule, BacktrackSnapshot>("backtrack"); }
DepositSnapshot deposit_snapshot() {
    DepositSnapshot result;
    with_modules([&](ModuleManager& modules) {
        auto* deposit=dynamic_cast<DepositModule*>(modules.find("deposit"));
        if(!deposit)throw std::runtime_error("Missing Deposit module");
        result=deposit->snapshot();
    });
    return result;
}
void aura_disable() {
    with_modules([](ModuleManager& modules) {
        if (auto* aura = modules.find("killaura")) aura->set_enabled(false);
        if (auto* aim = modules.find("aimbot")) aim->set_enabled(false);
        if (auto* sprint = modules.find("autosprint")) sprint->set_enabled(false);
        if (auto* velocity = modules.find("velocity")) velocity->set_enabled(false);
        if (auto* stasis = modules.find("stasis")) stasis->set_enabled(false);
        if (auto* speed = modules.find("speed")) speed->set_enabled(false);
        if (auto* jumpreset = modules.find("jumpreset")) jumpreset->set_enabled(false);
        if (auto* nohunger = modules.find("nohunger")) nohunger->set_enabled(false);
        if (auto* safewalk = modules.find("safewalk")) safewalk->set_enabled(false);
        if (auto* nofall = modules.find("nofall")) nofall->set_enabled(false);
        if (auto* noslow = modules.find("noslow")) noslow->set_enabled(false);
        if (auto* scaffold = modules.find("scaffold")) scaffold->set_enabled(false);
        if (auto* breaker = modules.find("bedbreaker")) breaker->set_enabled(false);
        if (auto* fastmine = modules.find("fastmine")) fastmine->set_enabled(false);
        if (auto* backtrack = modules.find("backtrack")) backtrack->set_enabled(false);
        if (auto* nodelay = modules.find("nodelay")) nodelay->set_enabled(false);
        if (auto* deposit = modules.find("deposit")) deposit->set_enabled(false);
        if (auto* chest = modules.find("cheststealer")) chest->set_enabled(false);
        if (auto* inventory = modules.find("inventorymanager")) inventory->set_enabled(false);
    });
}
void stop_aura(JNIEnv* env, bool immediate = false) {
    auto& s = state();
    const auto method = immediate ? s.aura_shutdown : s.aura_stop;
    if (s.aura_class && method) env->CallStaticVoidMethod(s.aura_class, method);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
}
void cleanup(JNIEnv* env) {
    auto& s = state();
    if (!s.device) return;
    if (s.render_thread != std::this_thread::get_id()) throw std::runtime_error("Renderer cleanup on wrong thread");
    if (s.wait_idle(s.device) != VK_SUCCESS) throw std::runtime_error("GPU wait failed during renderer cleanup");
    if(s.inventory_icons && s.inventory_icons_close) {
        env->CallStaticVoidMethod(s.inventory_icons,s.inventory_icons_close);
        if(env->ExceptionCheck()){env->ExceptionDescribe();env->ExceptionClear();}
    }
    onyx_overlay_shutdown();
    if (*onyx_overlay_error()) throw std::runtime_error(onyx_overlay_error());
    s.device = VK_NULL_HANDLE;
    s.format = VK_FORMAT_UNDEFINED;
    s.buffer_submits = {};
    s.frame_index = 0;
    s.world_submits = {};
    s.world_frame_index = 0;
    s.last_submit = -1;
    if (s.encoder_ref) { env->DeleteGlobalRef(s.encoder_ref); s.encoder_ref = nullptr; }
}
void report(JNIEnv* env, const char* error) {
    std::fprintf(stderr, "[onyx] Minecraft overlay disabled: %s\n", error);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    accounts::stop(env);
    now_playing::shutdown();
    state().hook.set_enabled(env, false);
    with_modules([](ModuleManager& modules) { modules.reset_input(); });
    stop_aura(env);
    try { state().menu_input.request_close(env); }
    catch (...) {
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        std::fprintf(stderr, "[onyx] Unable to schedule menu closure; Escape can close the screen.\n");
    }
}





void mirror_glow_owns(JNIEnv* env, bool owns) {
    auto& s = state();
    s.glow_claimed = owns;
    if (!s.glow_class || !s.glow_owns) return;
    env->SetStaticBooleanField(s.glow_class, s.glow_owns, owns ? JNI_TRUE : JNI_FALSE);
    if (env->ExceptionCheck()) env->ExceptionClear();
}
void publish_glow(JNIEnv* env) {
    auto& s = state();
    bool owns = false;
    try {
        const GlowSnapshot settings = glow_snapshot();
        s.glow.publish(settings);
        owns = settings.active();
    } catch (...) {
        s.glow.forget();
    }



    if (owns && s.glow_declined) {
        const auto now = std::chrono::steady_clock::now();
        if (now - s.glow_retry < std::chrono::seconds(1)) owns = false;
        else s.glow_declined = false;
    }
    mirror_glow_owns(env, owns);
}








void publish_menu_background(JNIEnv* env, bool drawn) {
    auto& s = state();
    if (!s.background_class || !s.background_painting) return;
    env->SetStaticBooleanField(s.background_class, s.background_painting, drawn ? JNI_TRUE : JNI_FALSE);
    if (env->ExceptionCheck()) env->ExceptionClear();
}

void JNICALL render(JNIEnv* env, jclass, jobject surface, jobject encoder, jobject view) {
    if (env->ExceptionCheck()) return;
    LocalFrame frame(env, 256);
    if (!frame) return;
    auto& s = state();
    try {
        if (!s.hook.enabled()) { cleanup(env); return; }




        publish_glow(env);
        Java j{env};
        bool invalid = env->GetBooleanField(surface, j.field(surface, "swapchainOutOfDate", "Z")); j.check();
        jint image_index = env->GetIntField(surface, j.field(surface, "currentImageIndex", "I")); j.check();
        if (invalid || image_index < 0) return;
        jobject device_object = j.get(surface, "device", "Lcom/mojang/blaze3d/vulkan/VulkanDevice;");
        jobject vk_device = j.call(device_object, "vkDevice", "()Lorg/lwjgl/vulkan/VkDevice;");
        auto device = reinterpret_cast<VkDevice>(static_cast<uintptr_t>(j.address(vk_device)));
        jobject texture = j.call(view, "texture", "()Lcom/mojang/blaze3d/vulkan/VulkanGpuTexture;");
        auto closed_id = j.method(view, "isClosed", "()Z");
        bool closed = env->CallBooleanMethod(view, closed_id); j.check();
        if (closed) return;
        if (j.integer(view, "mipLevels", "()I") != 1 || j.integer(texture, "getDepthOrLayers", "()I") != 1 ||
            !(j.integer(texture, "usage", "()I") & 8)) throw std::runtime_error("Source is not a single-layer color attachment");
        jint width = j.integer(view, "getWidth", "(I)I", 0);
        jint height = j.integer(view, "getHeight", "(I)I", 0);
        if (width <= 0 || height <= 0) return;
        jobject gpu_format = j.call(texture, "getFormat", "()Lcom/mojang/blaze3d/GpuFormat;");
        auto format_id = env->GetStaticMethodID(s.const_class, "toVk", "(Lcom/mojang/blaze3d/GpuFormat;)I"); j.check();
        auto format = static_cast<VkFormat>(env->CallStaticIntMethod(s.const_class, format_id, gpu_format)); j.check();
        if (s.device && (s.device != device || s.format != format)) cleanup(env);
        if (!s.device) {
            jobject physical = j.call(vk_device, "getPhysicalDevice", "()Lorg/lwjgl/vulkan/VkPhysicalDevice;");
            jobject instance = j.call(physical, "getInstance", "()Lorg/lwjgl/vulkan/VkInstance;");
            jobject queue = j.call(device_object, "graphicsQueue", "()Lcom/mojang/blaze3d/vulkan/VulkanQueue;");
            jobject vk_queue = j.call(queue, "vkQueue", "()Lorg/lwjgl/vulkan/VkQueue;");
            auto provider_id = env->GetStaticMethodID(s.vk_class, "getFunctionProvider", "()Lorg/lwjgl/system/FunctionProvider;"); j.check();
            jobject provider = env->CallStaticObjectMethod(s.vk_class, provider_id); j.check();
            jstring function = env->NewStringUTF("vkGetInstanceProcAddr"); j.check();
            auto function_id = j.method(provider, "getFunctionAddress", "(Ljava/lang/CharSequence;)J");
            auto address = env->CallLongMethod(provider, function_id, function); j.check();
            auto get_instance = reinterpret_cast<PFN_vkGetInstanceProcAddr>(static_cast<uintptr_t>(address));
            if (!get_instance) throw std::runtime_error("LWJGL has no Vulkan loader function");
            OnyxVulkanConfig config{};
            config.struct_size = sizeof(config);
            config.api_version = VK_API_VERSION_1_2;
            config.instance = reinterpret_cast<VkInstance>(static_cast<uintptr_t>(j.address(instance)));
            config.physical_device = reinterpret_cast<VkPhysicalDevice>(static_cast<uintptr_t>(j.address(physical)));
            config.device = device;
            config.queue = reinterpret_cast<VkQueue>(static_cast<uintptr_t>(j.address(vk_queue)));
            config.queue_family = j.integer(queue, "queueFamilyIndex", "()I");
            config.min_image_count = config.image_count = 2;
            config.samples = VK_SAMPLE_COUNT_1_BIT;
            config.get_instance_proc_addr = get_instance;
            config.get_device_proc_addr = reinterpret_cast<PFN_vkGetDeviceProcAddr>(get_instance(config.instance, "vkGetDeviceProcAddr"));
            if (!config.get_device_proc_addr) throw std::runtime_error("Missing vkGetDeviceProcAddr");
            s.end_commands = reinterpret_cast<PFN_vkEndCommandBuffer>(config.get_device_proc_addr(device, "vkEndCommandBuffer"));
            s.wait_idle = reinterpret_cast<PFN_vkDeviceWaitIdle>(config.get_device_proc_addr(device, "vkDeviceWaitIdle"));
            if (!s.end_commands || !s.wait_idle) throw std::runtime_error("Missing device dispatch");
            if (!onyx_overlay_init_dynamic(&config, format, 1)) throw std::runtime_error(onyx_overlay_error());
            s.device = device;
            s.format = format;
            s.render_thread = std::this_thread::get_id();
            s.encoder_ref = env->NewGlobalRef(encoder); j.check();
            s.previous = std::chrono::steady_clock::now();
            std::fprintf(stderr, "[onyx] Minecraft 26.2 Vulkan GUI initialized (%dx%d). Right Shift toggles the ClickGUI (starts closed).\n", width, height);
        }
        if (s.render_thread != std::this_thread::get_id() || !env->IsSameObject(encoder, s.encoder_ref))
            throw std::runtime_error("Unexpected render thread or command encoder");
        const jlong submit = j.long_field(encoder, "currentSubmitIndex");
        const jlong completed = j.long_field(encoder, "completedSubmitIndex");
        if (submit == s.last_submit) return;
        int home_state = 0;


        OnyxInput input = s.menu_input.frame(env, width, height, s.home.requested, &home_state);
        if(input.menu_visible) {
            std::vector<std::pair<int,int>> requested;
            bool editor_open=false;
            with_modules([&](ModuleManager& modules) {
                if(auto* module=dynamic_cast<InventoryManagerModule*>(modules.find("inventorymanager"))) {
                    editor_open=module->editor_open;
                    for(auto& entry:module->catalogue)entry.art.valid=false;
                    for(int i:module->icon_requests)if(i>=0 && i<static_cast<int>(module->catalogue.size()))requested.emplace_back(i,module->catalogue[i].id);
                }
            });
            auto editor_field=env->GetStaticFieldID(s.menu_class,"inventoryEditor","Z");j.check();
            env->SetStaticBooleanField(s.menu_class,editor_field,editor_open);j.check();
            if(!requested.empty() && requested.size()<=128 && s.inventory_icons) {
                LocalFrame icons_frame(env,16);
                if(icons_frame) {
                    std::vector<jint> ids;for(auto [index,id]:requested)ids.push_back(id);
                    auto input_ids=env->NewIntArray(static_cast<jsize>(ids.size()));j.check();
                    auto rects=env->NewFloatArray(static_cast<jsize>(ids.size()*4));j.check();
                    env->SetIntArrayRegion(input_ids,0,static_cast<jsize>(ids.size()),ids.data());j.check();
                    auto view=env->CallStaticLongMethod(s.inventory_icons,s.inventory_icons_render,input_ids,rects);j.check();
                    if(view) {
                        std::vector<jfloat> uv(ids.size()*4);env->GetFloatArrayRegion(rects,0,static_cast<jsize>(uv.size()),uv.data());j.check();
                        input.inventory_atlas_views[0]=static_cast<uint64_t>(view);
                        with_modules([&](ModuleManager& modules) {
                            if(auto* module=dynamic_cast<InventoryManagerModule*>(modules.find("inventorymanager")))
                                for(size_t i=0;i<requested.size();++i) {
                                    int index=requested[i].first;
                                    if(index<static_cast<int>(module->catalogue.size()))module->catalogue[index].art=
                                        {uv[4*i],uv[4*i+1],uv[4*i+2],uv[4*i+3],0,uv[4*i+2]>uv[4*i],false};
                                }
                        });
                    }
                }
            }

        }


        bool targethud = false, aura_enabled = false, potions = false, scaffold_counter = false, bed_notices = false;
        bool hud_info = false;
        float target_fade = ui::layout::target_fade_seconds;
        with_modules([&](ModuleManager& modules) {
            if (const auto* module = modules.find("potions")) potions = module->enabled();
            if (const auto* module = modules.find("hud"))
                hud_info = module->enabled() && module->setting<BooleanSetting>("info").value;
            const auto* notifications = modules.find("notifications");
            const auto* scaffold = modules.find("scaffold");
            scaffold_counter = notifications && notifications->enabled() && scaffold && scaffold->enabled()
                && notifications->setting<BooleanSetting>("scaffold_counter").value;
            bed_notices = notifications && notifications->enabled();
            if (const auto* module = modules.find("targethud")) {
                targethud = module->enabled();
                target_fade = static_cast<float>(module->setting<NumberSetting>("fade_time").value() / 1000);
            }
            if (const auto* module = modules.find("killaura")) aura_enabled = module->enabled();
        });
        if (input.hud_present) {
            try {
                auto entity = targethud ? gameplay::hud_target(env, aura_enabled,
                    input.hud_chat_input != 0) : nullptr;
                input.hud_target = s.menu_input.target(env, entity, target_fade);
                if (entity) env->DeleteLocalRef(entity);
            } catch (const std::exception& failure) {



                if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
                std::fprintf(stderr, "[onyx] TargetHUD disabled: %s\n", failure.what());
                s.menu_input.forget_target();
                with_modules([](ModuleManager& modules) {
                    if (auto* module = modules.find("targethud")) module->set_enabled(false);
                });
            }
        } else {


            s.menu_input.forget_target();
        }



        try {
            input.hud_target.combat_id = s.menu_input.combat(env,
                input.hud_target.valid ? input.hud_target.id : 0);
        } catch (const std::exception& failure) {
            if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
            std::fprintf(stderr, "[onyx] TargetHUD combat memory dropped: %s\n", failure.what());
            input.hud_target.combat_id = 0;
        }
        if (input.hud_present && potions) {
            try {
                s.menu_input.effects(env, input);
            } catch (const std::exception& failure) {

                if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
                std::fprintf(stderr, "[onyx] Potions disabled: %s\n", failure.what());
                input.effect_count = 0;
                input.effects = nullptr;
                input.effect_atlas_view = 0;
                with_modules([](ModuleManager& modules) {
                    if (auto* module = modules.find("potions")) module->set_enabled(false);
                });
            }
        }
        if (input.hud_present && hud_info) {


            static OnyxHudInfo cached{};
            static std::chrono::steady_clock::time_point next{};
            const auto now = std::chrono::steady_clock::now();
            try {
                if (!cached.valid || now >= next) {
                    s.menu_input.info(env, input);
                    cached = input.hud_info;
                    next = now + std::chrono::milliseconds(250);
                }
                input.hud_info = cached;
            } catch (const std::exception& failure) {

                if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
                std::fprintf(stderr, "[onyx] HUD info disabled: %s\n", failure.what());
                cached = input.hud_info = {};
                with_modules([](ModuleManager& modules) {
                    if (auto* module = modules.find("hud")) module->setting<BooleanSetting>("info").value = false;
                });
            }
        }
        if (input.hud_present && scaffold_counter) {

            const auto run = gameplay::scaffold::readout();
            input.scaffold_serial = run.serial;
            input.scaffold_blocks = run.blocks;
            input.scaffold_bps = run.bps;

            if (!s.esp.block_icon(env, run.block, input.scaffold_icon, input.scaffold_atlas_view))
                input.scaffold_icon = {}, input.scaffold_atlas_view = 0;
        }
        if (bed_notices) {


            const auto run = gameplay::bedbreaker::readout();
            input.bedbreaker_serial = run.serial;
            input.bedbreaker_broken = run.broken;
            input.bedbreaker_mining = run.mining ? 1 : 0;
            input.bedbreaker_progress = run.progress;
        }
        accounts::pump(env, home_state == 2);


        s.world_scale = std::clamp(input.game_scale, 1.0f, 2.0f);
        if (completed < s.buffer_submits[s.frame_index % 2])
            throw std::runtime_error("Host submission completion does not permit safe ImGui buffer reuse");
        auto view_id = j.method(view, "vkImageView", "()J");
        auto image_view = static_cast<uint64_t>(env->CallLongMethod(view, view_id)); j.check();
        if (!image_view) return;


        if (!(j.integer(texture, "usage", "()I") & 2) || j.integer(texture, "getMipLevels", "()I") != 1)
            throw std::runtime_error("Backdrop requires a single-mip transfer-source texture");
        auto image_id = j.method(texture, "vkImage", "()J");
        const auto source_image = static_cast<uint64_t>(env->CallLongMethod(texture, image_id)); j.check();
        if (!source_image) throw std::runtime_error("Missing backdrop source image");
        jobject buffer = j.call(encoder, "allocateAndBeginTransientCommandBuffer", "()Lorg/lwjgl/vulkan/VkCommandBuffer;");
        auto commands = reinterpret_cast<VkCommandBuffer>(static_cast<uintptr_t>(j.address(buffer)));
        auto now = std::chrono::steady_clock::now();
        float delta = std::chrono::duration<float>(now - s.previous).count();
        if (delta < 0.00001f) delta = 1.0f / 60.0f;
        s.previous = now;

        s.intro_seconds = std::min(intro_duration, s.intro_seconds + std::min(delta, 0.05f));
        OnyxHome home{};
        home.struct_size = sizeof(home);
        s.home.update(home_state, s.intro_seconds);
        home.active = s.home.active;
        home.start = static_cast<int>(s.home.start);
        home.seconds = s.home.seconds;
        home.open_proxy = s.menu_input.take_proxy_request() ? 1 : 0;
        const bool recorded = onyx_overlay_record_home_image(commands, (VkImage)source_image, (VkImageView)image_view,
            width, height, delta, s.intro_seconds, &input, &home) != 0;
        if (home.active && home.covered && home_state == 1) s.home.requested = true;
        if (home.action) s.menu_input.home_action(env, home.action);
        const VkResult ended = s.end_commands(commands);
        if (!recorded || ended != VK_SUCCESS) throw std::runtime_error(recorded ? "Unable to end overlay command buffer" : onyx_overlay_error());
        auto execute = j.method(encoder, "execute", "(Lorg/lwjgl/vulkan/VkCommandBuffer;)V");
        env->CallVoidMethod(encoder, execute, buffer); j.check();
        s.buffer_submits[s.frame_index++ % 2] = submit;
        s.last_submit = submit;
    } catch (const std::exception& error) { report(env, error.what()); }
    catch (...) { report(env, "Unexpected native rendering failure"); }
}



void disable_fog(JNIEnv* env, const char* reason) {
    std::fprintf(stderr, "[onyx] Fog disabled: %s\n", reason);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    try {
        with_modules([](ModuleManager& modules) {
            if (auto* fog = modules.find("fog")) fog->set_enabled(false);
        });
    } catch (...) {}
}


void disable_shaders(JNIEnv* env, const char* reason) {
    std::fprintf(stderr, "[onyx] Shaders disabled: %s\n", reason);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    try {
        with_modules([](ModuleManager& modules) {
            if (auto* shaders = modules.find("shaders")) shaders->set_enabled(false);
        });
    } catch (...) {}
}



void disable_target_esp(JNIEnv* env, const char* reason) {
    std::fprintf(stderr, "[onyx] Target ESP disabled: %s\n", reason);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    try {
        with_modules([](ModuleManager& modules) {
            if (auto* module = modules.find("targetesp")) module->set_enabled(false);
        });
    } catch (...) {}
}



jboolean JNICALL fog(JNIEnv* env, jclass, jfloatArray values) {
    if (env->ExceptionCheck() || !state().hook.enabled() || !values) return JNI_FALSE;
    try {
        if (env->GetArrayLength(values) != 10) return JNI_FALSE;
        jfloat raw[10]{};
        env->GetFloatArrayRegion(values, 0, 10, raw);
        if (env->ExceptionCheck()) return JNI_FALSE;
        FogValues fog{raw[0], raw[1], raw[2], raw[3], raw[4], raw[5], raw[6], raw[7], raw[8], raw[9]};
        const bool fogged = apply_fog(fog_snapshot(), fog);

        const bool whitened = weather::whiten_fog(state().weather.snowfall(), fog.red, fog.green, fog.blue);
        if (!fogged && !whitened) return JNI_FALSE;
        const jfloat out[10]{fog.environmental_start, fog.environmental_end,
                             fog.render_distance_start, fog.render_distance_end,
                             fog.sky_end, fog.cloud_end,
                             fog.red, fog.green, fog.blue, fog.alpha};
        env->SetFloatArrayRegion(values, 0, 10, out);
        return env->ExceptionCheck() ? JNI_FALSE : JNI_TRUE;
    } catch (const std::exception& error) { disable_fog(env, error.what()); }
    catch (...) { disable_fog(env, "Unexpected fog failure"); }
    return JNI_FALSE;
}



void disable_zoom(JNIEnv* env, const char* reason) {
    std::fprintf(stderr, "[onyx] Zoom disabled: %s\n", reason);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    state().zoom.forget();
    try {
        with_modules([](ModuleManager& modules) {
            if (auto* zoom = modules.find("zoom")) zoom->set_enabled(false);
        });
    } catch (...) {}
}




jboolean JNICALL zoom(JNIEnv* env, jclass, jfloatArray values) {
    if (env->ExceptionCheck() || !state().hook.enabled() || !values) return JNI_FALSE;
    auto& s = state();
    try {
        if (env->GetArrayLength(values) != 3) return JNI_FALSE;
        jfloat raw[3]{};
        env->GetFloatArrayRegion(values, 0, 3, raw);
        if (env->ExceptionCheck()) return JNI_FALSE;
        const auto now = std::chrono::steady_clock::now();


        const float delta = s.zoom_timed
            ? std::chrono::duration<float>(now - s.zoom_previous).count() : 0.0f;
        s.zoom_previous = now;
        s.zoom_timed = true;
        const ZoomSnapshot settings = zoom_snapshot();


        if (!settings.enabled && s.zoom.progress() <= 0 && !s.zoom.holding()) return JNI_FALSE;
        const auto frame = s.zoom.advance(settings, raw[0], raw[1] != 0, delta);
        const jfloat out[3]{frame.fov, frame.smooth ? 1.0f : 0.0f, frame.write_smooth ? 1.0f : 0.0f};
        env->SetFloatArrayRegion(values, 0, 3, out);
        return env->ExceptionCheck() ? JNI_FALSE : JNI_TRUE;
    } catch (const std::exception& error) { disable_zoom(env, error.what()); }
    catch (...) { disable_zoom(env, "Unexpected zoom failure"); }
    return JNI_FALSE;
}





jboolean JNICALL zoom_hand(JNIEnv* env, jclass) {
    if (env->ExceptionCheck() || !state().hook.enabled()) return JNI_FALSE;
    try {
        return zoom_hides_hand(zoom_snapshot(), state().zoom.progress()) ? JNI_TRUE : JNI_FALSE;
    } catch (const std::exception& error) { disable_zoom(env, error.what()); }
    catch (...) { disable_zoom(env, "Unexpected zoom failure"); }
    return JNI_FALSE;
}




void disable_free_camera(JNIEnv* env, const char* reason) {
    std::fprintf(stderr, "[onyx] FreeCam/FreeLook disabled: %s\n", reason);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    try {
        with_modules([](ModuleManager& modules) {
            if (auto* module = modules.find("freecam")) module->set_enabled(false);
            if (auto* module = modules.find("freelook")) module->set_enabled(false);
        });
    } catch (...) {}
}



jboolean JNICALL camera(JNIEnv* env, jclass, jdoubleArray values) {
    if (env->ExceptionCheck() || !state().hook.enabled() || !values) return JNI_FALSE;
    auto& s = state();
    try {
        if (env->GetArrayLength(values) != 9) return JNI_FALSE;
        jdouble raw[9]{};
        env->GetDoubleArrayRegion(values, 0, 9, raw);
        if (env->ExceptionCheck()) return JNI_FALSE;
        const auto now = std::chrono::steady_clock::now();
        const float delta = s.free_camera_timed
            ? std::chrono::duration<float>(now - s.free_camera_previous).count() : 0.0f;
        s.free_camera_previous = now;
        s.free_camera_timed = true;
        const FreeCameraSnapshot settings = free_camera_snapshot();

        if (!settings.freecam && !settings.freelook && s.free_camera.mode() == FreeCameraMode::None
            && !s.free_camera.holding_perspective()) return JNI_FALSE;
        FreeCameraInput input;
        for (int i = 0; i < 3; ++i) input.eye[i] = raw[i];
        input.yaw = static_cast<float>(raw[3]);
        input.pitch = static_cast<float>(raw[4]);
        input.turn_x = static_cast<float>(raw[5]);
        input.turn_y = static_cast<float>(raw[6]);
        const int keys = std::isfinite(raw[7]) ? static_cast<int>(raw[7]) : 0;
        input.forward = keys & 1; input.back = keys & 2; input.left = keys & 4; input.right = keys & 8;
        input.up = keys & 16; input.down = keys & 32; input.sprint = keys & 64;
        input.camera_type = std::isfinite(raw[8]) ? static_cast<int>(raw[8]) : camera_first_person;
        input.delta = delta;
        const FreeCameraFrame frame = s.free_camera.advance(settings, input);
        const jdouble out[8]{static_cast<double>(frame.mode), frame.yaw, frame.pitch,
                             frame.position[0], frame.position[1], frame.position[2],
                             static_cast<double>(frame.camera_type),
                             frame.mode == FreeCameraMode::Fly && settings.hide_hand ? 1.0 : 0.0};
        env->SetDoubleArrayRegion(values, 0, 8, out);
        return env->ExceptionCheck() ? JNI_FALSE : JNI_TRUE;
    } catch (const std::exception& error) { disable_free_camera(env, error.what()); }
    catch (...) { disable_free_camera(env, "Unexpected free camera failure"); }
    return JNI_FALSE;
}



void release_free_camera(JNIEnv* env) {
    auto& s = state();
    s.free_camera_timed = false;
    int type = -1;
    const bool owed = s.free_camera.release(type);
    s.free_camera.forget();
    if (!owed || !s.camera_access_class || !s.camera_access_type || env->ExceptionCheck()) return;
    env->CallStaticVoidMethod(s.camera_access_class, s.camera_access_type, static_cast<jint>(type));
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
}




void release_zoom(JNIEnv* env) {
    auto& s = state();
    s.zoom_timed = false;
    bool restore = false;
    if (!s.zoom.release(restore) || !s.minecraft_class || env->ExceptionCheck()) return;
    try {
        if (!s.minecraft_instance)
            s.minecraft_instance = env->GetStaticMethodID(s.minecraft_class, "getInstance",
                "()Lnet/minecraft/client/Minecraft;");
        if (!s.minecraft_instance || env->ExceptionCheck()) throw std::runtime_error("no client");
        jobject client = env->CallStaticObjectMethod(s.minecraft_class, s.minecraft_instance);
        if (!client || env->ExceptionCheck()) throw std::runtime_error("no client instance");
        if (!s.minecraft_options)
            s.minecraft_options = env->GetFieldID(s.minecraft_class, "options", "Lnet/minecraft/client/Options;");
        if (!s.minecraft_options || env->ExceptionCheck()) throw std::runtime_error("no options field");
        jobject options = env->GetObjectField(client, s.minecraft_options);
        if (!options || env->ExceptionCheck()) throw std::runtime_error("no options");
        if (!s.options_class) {
            jclass type = env->GetObjectClass(options);
            s.options_class = static_cast<jclass>(env->NewGlobalRef(type));
        }
        if (!s.options_smooth && s.options_class)
            s.options_smooth = env->GetFieldID(s.options_class, "smoothCamera", "Z");
        if (!s.options_smooth || env->ExceptionCheck()) throw std::runtime_error("no smoothCamera field");
        env->SetBooleanField(options, s.options_smooth, restore ? JNI_TRUE : JNI_FALSE);
        env->DeleteLocalRef(options);
        env->DeleteLocalRef(client);
    } catch (...) {}
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
}






std::atomic<std::uint32_t> world_tints[ambience_tint_kinds]{};

std::atomic<bool> autumn_world{};
void forget_ambience() {
    for (auto& tint : world_tints) tint.store(0, std::memory_order_relaxed);
    autumn_world.store(false, std::memory_order_relaxed);
    state().ambience_rebuild.forget();
    state().ambience_timed = false;
}





void disable_ambience(JNIEnv* env, const char* reason) {
    std::fprintf(stderr, "[onyx] Ambience disabled: %s\n", reason);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    forget_ambience();
    try {
        with_modules([](ModuleManager& modules) {
            if (auto* module = modules.find("ambience")) module->set_enabled(false);
        });
    } catch (...) {}
}










jint JNICALL ambience_frame(JNIEnv* env, jclass) {
    if (env->ExceptionCheck() || !state().hook.enabled()) return 0;
    auto& s = state();
    try {
        std::uint32_t tint[ambience_tint_kinds]{};
        ambience_world_tints(ambience_snapshot(), tint);
        for (int i = 0; i < ambience_tint_kinds; ++i)
            world_tints[i].store(tint[i], std::memory_order_relaxed);
        const auto now = std::chrono::steady_clock::now();

        const float delta = s.ambience_timed
            ? std::chrono::duration<float>(now - s.ambience_previous).count() : 0.0f;
        s.ambience_previous = now;
        s.ambience_timed = true;
        const WeatherSnapshot weather = weather_snapshot();


        const bool autumn = weather.active() == WeatherKind::Fall;
        autumn_world.store(autumn, std::memory_order_relaxed);
        int flags = s.ambience_rebuild.advance(tint, delta, autumn ? 1u : 0u) ? ambience_flag_rebuild : 0;
        if (weather.clearing()) flags |= ambience_flag_clear;
        return flags;
    } catch (const std::exception& error) { disable_ambience(env, error.what()); }
    catch (...) { disable_ambience(env, "Unexpected ambience frame failure"); }
    return 0;
}






jint JNICALL ambience_tint(JNIEnv*, jclass, jint stock, jint kind, jint x, jint y, jint z) {
    const int slot = ambience_tint_slot(kind);
    if (slot < 0) return stock;
    if (autumn_world.load(std::memory_order_relaxed)) {
        if (slot == 0) return weather::autumn_grass(x, z, stock);
        if (slot == 1) return weather::autumn_leaves(x, y, z, stock);
    }
    return static_cast<jint>(
        ambience_tint_apply(world_tints[slot].load(std::memory_order_relaxed), stock));
}




jboolean JNICALL ambience(JNIEnv* env, jclass, jfloatArray values) {
    if (env->ExceptionCheck() || !state().hook.enabled() || !values) return JNI_FALSE;
    try {
        if (env->GetArrayLength(values) != 9) return JNI_FALSE;
        jfloat raw[9]{};
        env->GetFloatArrayRegion(values, 0, 9, raw);
        if (env->ExceptionCheck()) return JNI_FALSE;
        AmbienceLight light{raw[0], raw[1], raw[2], raw[3], raw[4],
                            raw[5], raw[6], raw[7], raw[8]};


        const bool lit = apply_ambience(ambience_snapshot(), light);
        const bool clouded = weather::apply_weather_light(state().weather.overcast(), state().weather.flash(), light);
        if (!lit && !clouded) return JNI_FALSE;
        const jfloat out[9]{light.sky_red, light.sky_green, light.sky_blue, light.sky_factor,
                            light.ambient_red, light.ambient_green, light.ambient_blue,
                            light.brightness, light.darkness};
        env->SetFloatArrayRegion(values, 0, 9, out);
        return env->ExceptionCheck() ? JNI_FALSE : JNI_TRUE;
    } catch (const std::exception& error) { disable_ambience(env, error.what()); }
    catch (...) { disable_ambience(env, "Unexpected ambience failure"); }
    return JNI_FALSE;
}





jlong JNICALL ambience_time(JNIEnv* env, jclass, jlong stock) {
    if (env->ExceptionCheck() || !state().hook.enabled()) return stock;
    try {
        return static_cast<jlong>(
            ambience_clock(ambience_snapshot(), static_cast<long long>(stock)));
    } catch (const std::exception& error) { disable_ambience(env, error.what()); }
    catch (...) { disable_ambience(env, "Unexpected ambience clock failure"); }
    return stock;
}







void disable_skybox(JNIEnv* env, const char* reason) {
    std::fprintf(stderr, "[onyx] Skybox disabled: %s\n", reason);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    try {
        with_modules([](ModuleManager& modules) {
            if (auto* skybox = modules.find("skybox")) skybox->set_enabled(false);
        });
    } catch (...) {}
}



jboolean JNICALL sky_hidden(JNIEnv* env, jclass) {
    if (env->ExceptionCheck() || !state().hook.enabled()) return JNI_FALSE;
    try { return skybox_snapshot().active() ? JNI_TRUE : JNI_FALSE; }
    catch (const std::exception& error) { disable_skybox(env, error.what()); }
    catch (...) { disable_skybox(env, "Unexpected skybox failure"); }
    return JNI_FALSE;
}



jboolean JNICALL clouds_hidden(JNIEnv* env, jclass) {
    if (env->ExceptionCheck() || !state().hook.enabled()) return JNI_FALSE;
    try { return skybox_snapshot().hiding_clouds() ? JNI_TRUE : JNI_FALSE; }
    catch (const std::exception& error) { disable_skybox(env, error.what()); }
    catch (...) { disable_skybox(env, "Unexpected skybox failure"); }
    return JNI_FALSE;
}




jboolean JNICALL skybox(JNIEnv* env, jclass, jobject target, jfloatArray inverse) {
    if (env->ExceptionCheck()) return JNI_FALSE;
    auto& s = state();



    if (!s.hook.enabled() || !s.device || s.render_thread != std::this_thread::get_id()) return JNI_FALSE;
    jobject encoder = s.encoder_ref;
    if (!target || !encoder || !inverse) return JNI_FALSE;
    LocalFrame frame(env, 32);
    if (!frame) return JNI_FALSE;
    try {
        const SkyboxSnapshot settings = skybox_snapshot();
        if (!settings.active()) return JNI_FALSE;
        if (env->GetArrayLength(inverse) != 16) return JNI_FALSE;
        jfloat matrix[16]{};
        env->GetFloatArrayRegion(inverse, 0, 16, matrix);
        if (env->ExceptionCheck()) return JNI_FALSE;
        const auto now = std::chrono::steady_clock::now();
        const float delta = s.skybox_timed
            ? std::chrono::duration<float>(now - s.skybox_previous).count() : 0.0f;
        s.skybox_previous = now;
        s.skybox_timed = true;
        s.skybox_phase_value = skybox_phase(s.skybox_phase_value, delta, settings.speed);
        Java j{env};
        jobject color = j.call(target, "getColorTexture", "()Lcom/mojang/blaze3d/textures/GpuTexture;");
        jobject color_view = j.call(target, "getColorTextureView", "()Lcom/mojang/blaze3d/textures/GpuTextureView;");




        if (!(j.integer(color, "usage", "()I") & 8))
            throw std::runtime_error("Render target does not permit a skybox pass");
        const jint width = j.integer(color_view, "getWidth", "(I)I", 0);
        const jint height = j.integer(color_view, "getHeight", "(I)I", 0);
        if (width <= 0 || height <= 0) return JNI_FALSE;
        const auto color_handle = static_cast<uint64_t>(
            env->CallLongMethod(color_view, j.method(color_view, "vkImageView", "()J"))); j.check();
        if (!color_handle) return JNI_FALSE;
        OnyxSkybox record{};
        record.struct_size = sizeof(record);
        const auto pass = skybox_frame(settings, matrix, s.skybox_phase_value);
        for (int i = 0; i < 16; ++i) record.inverse[i] = pass.inverse[i];
        record.phase = pass.phase;
        record.sky_red = pass.sky_red;
        record.sky_green = pass.sky_green;
        record.sky_blue = pass.sky_blue;
        record.red = pass.red;
        record.green = pass.green;
        record.blue = pass.blue;
        record.brightness = pass.brightness;
        record.coverage = pass.coverage;
        record.style = pass.style;
        record.detail = pass.detail;
        record.divisor = pass.divisor;
        jobject buffer = j.call(encoder, "allocateAndBeginTransientCommandBuffer", "()Lorg/lwjgl/vulkan/VkCommandBuffer;");
        auto commands = reinterpret_cast<VkCommandBuffer>(static_cast<uintptr_t>(j.address(buffer)));
        const int recorded = onyx_overlay_record_skybox(commands, (VkImageView)color_handle,
            static_cast<uint32_t>(width), static_cast<uint32_t>(height), &record);
        const VkResult ended = s.end_commands(commands);
        if (ended != VK_SUCCESS) throw std::runtime_error("Unable to end the skybox command buffer");



        auto execute = j.method(encoder, "execute", "(Lorg/lwjgl/vulkan/VkCommandBuffer;)V");
        env->CallVoidMethod(encoder, execute, buffer); j.check();
        if (!recorded && *onyx_overlay_error()) throw std::runtime_error(onyx_overlay_error());
        if (recorded && !s.skybox_reported) {
            s.skybox_reported = true;
            std::fprintf(stderr, "[onyx] Skybox active (%dx%d).\n", width, height);
        }

        return recorded ? JNI_TRUE : JNI_FALSE;
    } catch (const std::exception& error) { disable_skybox(env, error.what()); }
    catch (...) { disable_skybox(env, "Unexpected skybox failure"); }
    return JNI_FALSE;
}





jint JNICALL glow_outline(JNIEnv*, jclass, jint flags, jint stock) {
    const auto& glow = state().glow;
    return static_cast<jint>(glow.color_for(static_cast<unsigned>(flags),
                                            static_cast<unsigned>(stock)));
}






jboolean JNICALL glow_friend(JNIEnv* env, jclass, jstring name) {
    if (!name) return JNI_FALSE;
    static std::vector<std::u16string> names;
    static auto refreshed = std::chrono::steady_clock::now() - std::chrono::hours(1);
    const auto now = std::chrono::steady_clock::now();
    if (now - refreshed >= std::chrono::seconds(1)) {
        refreshed = now;
        try { names = gameplay::friend_names(env); } catch (...) { names.clear(); }
    }
    if (names.empty()) return JNI_FALSE;
    const jsize length = env->GetStringLength(name);
    if (length <= 0) return JNI_FALSE;
    const jchar* chars = env->GetStringCritical(name, nullptr);
    if (!chars) { if (env->ExceptionCheck()) env->ExceptionClear(); return JNI_FALSE; }
    std::u16string lowered(reinterpret_cast<const char16_t*>(chars), static_cast<size_t>(length));
    env->ReleaseStringCritical(name, chars);



    for (auto& c : lowered) if (c >= u'A' && c <= u'Z') c = static_cast<char16_t>(c - u'A' + u'a');
    for (const auto& known : names) if (known == lowered) return JNI_TRUE;
    return JNI_FALSE;
}







bool glow_draw(JNIEnv* env, jobject outline, jobject color) {
    auto& s = state();
    if (!s.hook.enabled() || !s.device || !s.encoder_ref || !outline || !color) return false;
    if (s.render_thread != std::this_thread::get_id()) return false;
    LocalFrame frame(env, 32);
    if (!frame) return false;
    try {



        const GlowSnapshot settings = glow_snapshot();
        if (!s.glow_claimed || !settings.active()) {


            if (s.glow_reported) {
                s.glow_reported = false;
                std::fprintf(stderr, "[onyx] Glow handed back to the game.\n");
            }
            return false;
        }
        Java j{env};
        jobject outline_texture = j.call(outline, "getColorTexture", "()Lcom/mojang/blaze3d/textures/GpuTexture;");
        jobject outline_view = j.call(outline, "getColorTextureView", "()Lcom/mojang/blaze3d/textures/GpuTextureView;");



        if (!(j.integer(outline_texture, "usage", "()I") & 4))
            throw std::runtime_error("The entity outline target cannot be sampled");
        const jint width = j.integer(outline_view, "getWidth", "(I)I", 0);
        const jint height = j.integer(outline_view, "getHeight", "(I)I", 0);
        if (width <= 0 || height <= 0) return false;



        if (j.integer(color, "getWidth", "(I)I", 0) != width ||
            j.integer(color, "getHeight", "(I)I", 0) != height) return false;
        const auto outline_handle = static_cast<uint64_t>(
            env->CallLongMethod(outline_view, j.method(outline_view, "vkImageView", "()J"))); j.check();
        const auto color_handle = static_cast<uint64_t>(
            env->CallLongMethod(color, j.method(color, "vkImageView", "()J"))); j.check();
        if (!outline_handle || !color_handle) return false;
        OnyxGlow record{};
        record.struct_size = sizeof(record);
        record.mode = settings.mode;
        record.radius = static_cast<float>(settings.radius);



        record.intensity = std::clamp(static_cast<float>(settings.intensity) / 100, 0.1f, 1.0f) *
            fade_ease(settings.fade);
        record.time = glow_clock();
        if (!(record.intensity > 0)) return false;
        jobject buffer = j.call(s.encoder_ref, "allocateAndBeginTransientCommandBuffer",
                                "()Lorg/lwjgl/vulkan/VkCommandBuffer;");
        auto commands = reinterpret_cast<VkCommandBuffer>(static_cast<uintptr_t>(j.address(buffer)));
        const int recorded = onyx_overlay_record_glow(commands, (VkImageView)outline_handle,
            (VkImageView)color_handle, static_cast<uint32_t>(width),
            static_cast<uint32_t>(height), &record);
        const VkResult ended = s.end_commands(commands);
        if (ended != VK_SUCCESS) throw std::runtime_error("Unable to end the glow command buffer");



        env->CallVoidMethod(s.encoder_ref, j.method(s.encoder_ref, "execute",
            "(Lorg/lwjgl/vulkan/VkCommandBuffer;)V"), buffer); j.check();
        if (!recorded) {


            if (*onyx_overlay_error()) throw std::runtime_error(onyx_overlay_error());
            return false;
        }
        if (!s.glow_reported) {
            s.glow_reported = true;
            std::fprintf(stderr, "[onyx] Glow active (%dx%d).\n", width, height);
        }
        return true;
    } catch (const std::exception& error) { disable_glow(env, error.what()); }
    catch (...) { disable_glow(env, "Unexpected glow composite failure"); }
    return false;
}





jboolean JNICALL glow_composite(JNIEnv* env, jclass, jobject outline, jobject color) {
    if (env->ExceptionCheck()) return JNI_FALSE;
    auto& s = state();
    const bool drawn = glow_draw(env, outline, color);
    if (!drawn && s.glow_claimed) {
        s.glow_declined = true;
        s.glow_retry = std::chrono::steady_clock::now();
        mirror_glow_owns(env, false);
    } else if (drawn) {
        s.glow_declined = false;
    }
    return drawn ? JNI_TRUE : JNI_FALSE;
}









jboolean JNICALL hand_outline(JNIEnv* env, jclass, jobject mask, jobject color, jobject depth,
                              jfloat strength, jfloatArray boxes) {
    if (env->ExceptionCheck()) return JNI_FALSE;
    auto& s = state();
    static bool failed = false;
    if (failed || !s.hook.enabled() || !s.device || !s.encoder_ref || !mask || !color) return JNI_FALSE;
    if (s.render_thread != std::this_thread::get_id()) return JNI_FALSE;
    if (!std::isfinite(strength) || strength <= 0.002f) return JNI_FALSE;
    LocalFrame frame(env, 32);
    if (!frame) return JNI_FALSE;
    try {
        Java j{env};
        jobject mask_texture = j.call(mask, "getColorTexture", "()Lcom/mojang/blaze3d/textures/GpuTexture;");
        jobject mask_view = j.call(mask, "getColorTextureView", "()Lcom/mojang/blaze3d/textures/GpuTextureView;");
        if (!(j.integer(mask_texture, "usage", "()I") & 4))
            throw std::runtime_error("The hand outline mask cannot be sampled");
        const jint width = j.integer(mask_view, "getWidth", "(I)I", 0);
        const jint height = j.integer(mask_view, "getHeight", "(I)I", 0);
        if (width <= 0 || height <= 0) return JNI_FALSE;
        if (j.integer(color, "getWidth", "(I)I", 0) != width ||
            j.integer(color, "getHeight", "(I)I", 0) != height) return JNI_FALSE;
        const auto mask_handle = static_cast<uint64_t>(
            env->CallLongMethod(mask_view, j.method(mask_view, "vkImageView", "()J"))); j.check();
        const auto color_handle = static_cast<uint64_t>(
            env->CallLongMethod(color, j.method(color, "vkImageView", "()J"))); j.check();
        if (!mask_handle || !color_handle) return JNI_FALSE;
        const bool glass = s.hand_effect.effect == 2;
        if (glass && s.hand_effect.scene_failed) return JNI_FALSE;
        if (glass) {


            if (!depth) return JNI_FALSE;
            jobject color_texture = j.call(color, "texture", "()Lcom/mojang/blaze3d/textures/GpuTexture;");
            if (!(j.integer(color_texture, "usage", "()I") & 2))
                throw std::runtime_error("The main colour target cannot be copied for the glass");
            jobject depth_texture = j.call(depth, "texture", "()Lcom/mojang/blaze3d/textures/GpuTexture;");
            if (!(j.integer(depth_texture, "usage", "()I") & 4))
                throw std::runtime_error("The main depth cannot be sampled for the glass");
            if (j.integer(depth, "getWidth", "(I)I", 0) != width ||
                j.integer(depth, "getHeight", "(I)I", 0) != height) return JNI_FALSE;
            const auto color_image = static_cast<uint64_t>(
                env->CallLongMethod(color_texture, j.method(color_texture, "vkImage", "()J"))); j.check();
            const auto depth_handle = static_cast<uint64_t>(
                env->CallLongMethod(depth, j.method(depth, "vkImageView", "()J"))); j.check();
            if (!color_image || !depth_handle) return JNI_FALSE;
            const auto& g = s.hand_effect;
            OnyxHandGlass record{};
            record.struct_size = sizeof(record);


            const float focal = 1.0f / std::tan(g.hud_fov * 0.5f * 3.14159265f / 180.0f);
            const float aspect = static_cast<float>(width) / static_cast<float>(height);
            record.hand[0] = focal / aspect;
            record.hand[1] = focal;
            record.hand[2] = 0.05f / 99.95f;
            record.hand[3] = 5.0f / 99.95f;
            record.frame[0] = static_cast<float>(width);
            record.frame[1] = static_cast<float>(height);
            record.frame[2] = g.level[0];
            record.frame[3] = g.level[1];
            for (int i = 0; i < 3; ++i) {
                record.up[i] = g.up[i];
                record.sun[i] = g.sun[i];
                record.zenith[i] = g.zenith[i];
                record.horizon[i] = g.sky[i];
                record.tint[i] = g.tint[i];
            }
            record.up[3] = g.reflect;
            record.sun[3] = g.sun_visible;
            record.zenith[3] = 0;

            record.horizon[3] = 0.05f + 0.35f * g.thickness;
            record.tint[3] = glow_clock();
            jobject buffer = j.call(s.encoder_ref, "allocateAndBeginTransientCommandBuffer",
                                    "()Lorg/lwjgl/vulkan/VkCommandBuffer;");
            auto commands = reinterpret_cast<VkCommandBuffer>(static_cast<uintptr_t>(j.address(buffer)));
            const int recorded = onyx_overlay_record_hand_glass(commands, (VkImageView)mask_handle,
                (VkImageView)depth_handle, (VkImage)color_image, (VkImageView)color_handle,
                static_cast<uint32_t>(width), static_cast<uint32_t>(height), &record);
            const VkResult ended = s.end_commands(commands);
            if (ended != VK_SUCCESS) throw std::runtime_error("Unable to end the hand glass command buffer");
            env->CallVoidMethod(s.encoder_ref, j.method(s.encoder_ref, "execute",
                "(Lorg/lwjgl/vulkan/VkCommandBuffer;)V"), buffer); j.check();
            if (!recorded && *onyx_overlay_error()) throw std::runtime_error(onyx_overlay_error());
            return recorded ? JNI_TRUE : JNI_FALSE;
        }
        const float power = std::clamp(static_cast<float>(strength), 0.0f, 1.0f);
        OnyxGlow record{};
        record.struct_size = sizeof(record);
        record.mode = 0;



        record.radius = 2.5f + 5.5f * power;
        record.intensity = power;
        record.time = 0;
        if (s.hand_effect.effect == 1) {


            const float size = std::clamp(s.hand_effect.size, 0.5f, 2.0f);
            record.mode = 2;
            record.radius = std::clamp(0.004f * static_cast<float>(height) * size, 1.0f, 64.0f);
            record.intensity = 1;
            record.time = glow_clock();

            float box[8];
            std::fill(std::begin(box), std::end(box), std::nanf(""));
            if (boxes && env->GetArrayLength(boxes) >= 8) {
                env->GetFloatArrayRegion(boxes, 0, 8, box); j.check();
            }
            for (int h = 0; h < 2; ++h) {
                const float* b = box + h * 4;
                const bool valid = std::isfinite(b[0]) && std::isfinite(b[1]) && std::isfinite(b[2])
                    && std::isfinite(b[3]) && b[0] <= b[2] && b[1] <= b[3];
                record.centre[h * 2] = valid ? ((b[0] + b[2]) * 0.5f + 1) * 0.5f : -1;
                record.centre[h * 2 + 1] = valid ? (1 - (b[1] + b[3]) * 0.5f) * 0.5f : -1;
            }
        }
        jobject buffer = j.call(s.encoder_ref, "allocateAndBeginTransientCommandBuffer",
                                "()Lorg/lwjgl/vulkan/VkCommandBuffer;");
        auto commands = reinterpret_cast<VkCommandBuffer>(static_cast<uintptr_t>(j.address(buffer)));
        const int recorded = onyx_overlay_record_hand_outline(commands, (VkImageView)mask_handle,
            (VkImageView)color_handle, static_cast<uint32_t>(width), static_cast<uint32_t>(height),
            &record, std::min(1.0f, power * 1.6f));
        const VkResult ended = s.end_commands(commands);
        if (ended != VK_SUCCESS) throw std::runtime_error("Unable to end the hand outline command buffer");
        env->CallVoidMethod(s.encoder_ref, j.method(s.encoder_ref, "execute",
            "(Lorg/lwjgl/vulkan/VkCommandBuffer;)V"), buffer); j.check();
        if (!recorded && *onyx_overlay_error()) throw std::runtime_error(onyx_overlay_error());
        return recorded ? JNI_TRUE : JNI_FALSE;
    } catch (const std::exception& error) {
        failed = true;
        if (env->ExceptionCheck()) env->ExceptionClear();
        std::fprintf(stderr, "[onyx] Hand outline off: %s\n", error.what());
    } catch (...) {
        failed = true;
        if (env->ExceptionCheck()) env->ExceptionClear();
        std::fprintf(stderr, "[onyx] Hand outline off: unexpected failure\n");
    }
    return JNI_FALSE;
}





void snapshot_target_depth(JNIEnv* env, jobject target, jobject encoder, jfloat m22, jfloat m32) {
    auto& s = state();
    if (s.target_depth_failed) return;
    bool wanted = false;
    with_modules([&](ModuleManager& modules) {
        if (auto* swarm = dynamic_cast<TargetEspModule*>(modules.find("targetesp")))
            wanted = swarm->snapshot(0).active();
    });
    if (!wanted) return;
    try {
        Java j{env};
        jobject depth = j.call(target, "getDepthTexture", "()Lcom/mojang/blaze3d/textures/GpuTexture;");
        jobject depth_view = j.call(target, "getDepthTextureView", "()Lcom/mojang/blaze3d/textures/GpuTextureView;");

        if (!(j.integer(depth, "usage", "()I") & 2))
            throw std::runtime_error("the depth buffer does not permit a copy");
        const jint width = j.integer(depth_view, "getWidth", "(I)I", 0);
        const jint height = j.integer(depth_view, "getHeight", "(I)I", 0);
        if (width <= 0 || height <= 0) return;
        jobject gpu_format = j.call(depth, "getFormat", "()Lcom/mojang/blaze3d/GpuFormat;");
        auto format_id = env->GetStaticMethodID(s.const_class, "toVk", "(Lcom/mojang/blaze3d/GpuFormat;)I"); j.check();
        const auto format = static_cast<uint32_t>(env->CallStaticIntMethod(s.const_class, format_id, gpu_format)); j.check();
        const auto image = static_cast<uint64_t>(
            env->CallLongMethod(depth, j.method(depth, "vkImage", "()J"))); j.check();
        if (!image || !format) return;
        jobject buffer = j.call(encoder, "allocateAndBeginTransientCommandBuffer", "()Lorg/lwjgl/vulkan/VkCommandBuffer;");
        auto commands = reinterpret_cast<VkCommandBuffer>(static_cast<uintptr_t>(j.address(buffer)));
        const int recorded = onyx_overlay_record_target_depth(commands, (VkImage)image, format,
            static_cast<uint32_t>(width), static_cast<uint32_t>(height), m22, m32);
        const VkResult ended = s.end_commands(commands);
        if (ended != VK_SUCCESS) throw std::runtime_error("Unable to end the Target ESP depth command buffer");

        env->CallVoidMethod(encoder, j.method(encoder, "execute", "(Lorg/lwjgl/vulkan/VkCommandBuffer;)V"), buffer);
        j.check();
        if (!recorded && *onyx_overlay_error()) throw std::runtime_error(onyx_overlay_error());
    } catch (const std::exception& error) {
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        s.target_depth_failed = true;
        std::fprintf(stderr, "[onyx] Target ESP depth unavailable, drawing unhidden: %s\n", error.what());
    }
}





void retire_weather(JNIEnv* env, const char* reason) {
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    auto& s = state();
    if (!s.weather_failed) std::fprintf(stderr, "[onyx] Weather disabled: %s\n", reason);
    s.weather_failed = true;
    s.weather.forget();
    s.weather_audio.release(env);
}


void weather_notice(int which, const std::string& text) {
    auto& s = state();
    if (which < 0 || which >= 8 || s.weather_noticed[which]) return;
    s.weather_noticed[which] = true;
    std::fprintf(stderr, "[onyx] Weather: %s\n", text.c_str());
}



template<class Play> void weather_audio(JNIEnv* env, Play&& play) {
    auto& s = state();
    if (s.weather_audio_failed) return;
    try { play(); }
    catch (const std::exception& error) {
        if (env->ExceptionCheck()) env->ExceptionClear();
        s.weather_audio_failed = true;
        weather_notice(0, std::string("synthesised sounds unavailable (") + error.what() + ")");
    }
}


void wind_frame(JNIEnv* env, const WeatherSnapshot& settings, float delta) {
    auto& s = state();
    weather_audio(env, [&] {


        const bool snowing = settings.active() == WeatherKind::Snow;
        const float volume = snowing ? s.weather_audio.volume(env) * settings.wind_volume : 0.0f;
        const float strength = settings.blizzard ? settings.wind
            : 0.22f + 0.15f * std::clamp(settings.snow_strength, 0.0f, 1.0f);
        const float gust = settings.blizzard ? s.weather.gust() : 0.45f;
        s.weather_audio.wind_frame(env, weather::wind::mix(strength, gust, volume), delta);
    });
}
bool advance_weather(JNIEnv* env, jdoubleArray values, jint width, jint height, float m22, float m32,
                     OnyxWeatherFrame& frame) {
    auto& s = state();
    if (s.weather_failed || !s.weather_class) return false;
    try {
        const auto now = std::chrono::steady_clock::now();
        const float delta = s.weather_timed
            ? std::chrono::duration<float>(now - s.weather_previous).count() : 0.0f;
        s.weather_previous = now;
        s.weather_timed = true;
        const WeatherSnapshot settings = weather_snapshot();
        weather::Camera camera{};
        double raw[weather::camera_values]{};
        const bool framed = values && env->GetArrayLength(values) >= weather::camera_values;
        if (framed) {
            env->GetDoubleArrayRegion(values, 0, weather::camera_values, raw);
            if (env->ExceptionCheck()) throw std::runtime_error("Unreadable weather frame");
        }
        if (!framed || !weather::read_camera(raw, weather::camera_values, camera)) {

            s.weather.forget();
            wind_frame(env, WeatherSnapshot{}, delta);
            return false;
        }
        wind_frame(env, settings, delta);
        if (!s.weather.busy(settings)) return false;
        const auto request = s.weather.place(camera);
        if (request.rows > 0) {
            jintArray rows = env->NewIntArray(request.rows * weather::field_size);
            if (!rows || env->ExceptionCheck()) throw std::runtime_error("Cannot allocate heightfield rows");
            const jboolean read = env->CallStaticBooleanMethod(s.weather_class, s.weather_heights,
                request.x0, request.z0, weather::field_size, request.row, request.rows, rows);
            if (env->ExceptionCheck()) throw std::runtime_error("Heightfield read failed");
            if (read) {
                std::vector<jint> heights(static_cast<size_t>(request.rows) * weather::field_size);
                env->GetIntArrayRegion(rows, 0, static_cast<jsize>(heights.size()), heights.data());
                if (env->ExceptionCheck()) throw std::runtime_error("Heightfield copy failed");
                s.weather.store(request, reinterpret_cast<const int*>(heights.data()));
            }
            env->DeleteLocalRef(rows);
        }
        if (auto sound = s.weather.rain_sound(settings, camera, delta)) {
            env->CallStaticVoidMethod(s.weather_class, s.weather_play,
                static_cast<jint>(sound->above ? 1 : 0), sound->x, sound->y, sound->z,
                sound->volume, sound->pitch);
            if (env->ExceptionCheck()) throw std::runtime_error("Rain sound failed");
        }
        const bool drawing = s.weather.advance(settings, camera, delta, static_cast<std::uint32_t>(width),
                                               static_cast<std::uint32_t>(height), m22, m32, frame);
        std::vector<weather::GameSound> sounds;
        s.weather.thunder(settings, camera, sounds);
        for (const auto& sound : sounds) {
            env->CallStaticVoidMethod(s.weather_class, s.weather_play, static_cast<jint>(sound.id),
                                      sound.x, sound.y, sound.z, sound.volume, sound.pitch);
            if (env->ExceptionCheck()) throw std::runtime_error("Thunder sound failed");
        }
        return drawing;
    } catch (const std::exception& error) { retire_weather(env, error.what()); }
    catch (...) { retire_weather(env, "Unexpected weather failure"); }
    return false;
}










constexpr int GlowLightCapacity = 32;
void world_passes(JNIEnv* env, jobject target, jfloat m22, jfloat m32, jdoubleArray weather_frame) {
    if (env->ExceptionCheck()) return;
    auto& s = state();
    if (!s.hook.enabled() || !s.device || s.render_thread != std::this_thread::get_id()) return;



    jobject encoder = s.encoder_ref;
    if (!target || !encoder) return;
    LocalFrame frame(env, 64);
    if (!frame) return;
    snapshot_target_depth(env, target, encoder, m22, m32);
    bool blurring = false;
    bool shading = false;
    try {
        const FogSnapshot settings = fog_snapshot();
        blurring = settings.blurring();
        Java j{env};
        jobject color = j.call(target, "getColorTexture", "()Lcom/mojang/blaze3d/textures/GpuTexture;");
        jobject color_view = j.call(target, "getColorTextureView", "()Lcom/mojang/blaze3d/textures/GpuTextureView;");
        const jint width = j.integer(color_view, "getWidth", "(I)I", 0);
        const jint height = j.integer(color_view, "getHeight", "(I)I", 0);
        if (width <= 0 || height <= 0) return;
        OnyxWeather weather{};
        weather.struct_size = sizeof(weather);
        weather.heights = s.weather.field().data();
        const bool weathering = advance_weather(env, weather_frame, width, height, m22, m32, weather.frame);
        weather.items = s.weather.items().data();
        weather.item_count = static_cast<uint32_t>(s.weather.items().size() / 4);

        OnyxShaders lighting{};
        std::vector<OnyxShaderLight> lights;
        try {
            JumpCirclesSnapshot circles{};
            const ShadersSnapshot look = shaders_snapshot(circles);

            double glowing[GlowLightCapacity * shaders_glow_values]{};
            int glow_count = 0;
            if (look.drawing() && s.glow_class && s.glow_take) {
                jdoubleArray taken = env->NewDoubleArray(GlowLightCapacity * shaders_glow_values);
                if (!taken) throw std::runtime_error("Unable to allocate the glow lights");
                glow_count = env->CallStaticIntMethod(s.glow_class, s.glow_take, taken);
                if (env->ExceptionCheck()) throw std::runtime_error("Glow lights unavailable");
                glow_count = std::clamp(glow_count, 0, GlowLightCapacity);
                if (glow_count)
                    env->GetDoubleArrayRegion(taken, 0, glow_count * shaders_glow_values, glowing);
                env->DeleteLocalRef(taken);
            }
            const auto now = std::chrono::steady_clock::now();
            const float delta = s.shader_lights_timed
                ? std::chrono::duration<float>(now - s.shader_lights_clock).count() : 0.0f;
            s.shader_lights_clock = now;
            s.shader_lights_timed = true;
            if (look.drawing() && weather_frame &&
                env->GetArrayLength(weather_frame) >= shaders_frame_values) {
                double raw[shaders_frame_values]{};
                env->GetDoubleArrayRegion(weather_frame, 0, shaders_frame_values, raw);
                if (env->ExceptionCheck()) throw std::runtime_error("Unreadable shaders frame");
                shading = shaders_record(raw, shaders_frame_values, m22, m32, look, lighting);
                if (shading) {
                    s.shader_lights.advance(raw, glowing, glow_count, look, delta, lighting, lights);
                    lighting.lights = lights.data();
                    lighting.light_count = static_cast<uint32_t>(lights.size());

                    lighting.jump_intensity *= circles.fade;
                    lighting.jump_red = static_cast<float>((circles.color >> 16) & 0xFFu) / 255.0f;
                    lighting.jump_green = static_cast<float>((circles.color >> 8) & 0xFFu) / 255.0f;
                    lighting.jump_blue = static_cast<float>(circles.color & 0xFFu) / 255.0f;
                    lighting.jump_lifetime = circles.lifetime;
                    lighting.jump_ring = circles.radius;
                }
            }
        } catch (const std::exception& error) { disable_shaders(env, error.what()); }


        if (!shading) s.shader_lights.forget();
        if (!blurring && !weathering && !shading) return;
        jobject depth = j.call(target, "getDepthTexture", "()Lcom/mojang/blaze3d/textures/GpuTexture;");
        jobject depth_view = j.call(target, "getDepthTextureView", "()Lcom/mojang/blaze3d/textures/GpuTextureView;");




        const jint color_usage = j.integer(color, "usage", "()I");
        const jint depth_usage = j.integer(depth, "usage", "()I");
        if (!(color_usage & 2) || !(color_usage & 8) || !(depth_usage & 4))
            throw std::runtime_error("Render target does not permit a screen-space pass");
        const auto color_image = static_cast<uint64_t>(
            env->CallLongMethod(color, j.method(color, "vkImage", "()J"))); j.check();
        const auto color_handle = static_cast<uint64_t>(
            env->CallLongMethod(color_view, j.method(color_view, "vkImageView", "()J"))); j.check();
        const auto depth_handle = static_cast<uint64_t>(
            env->CallLongMethod(depth_view, j.method(depth_view, "vkImageView", "()J"))); j.check();
        const auto depth_image = static_cast<uint64_t>(
            env->CallLongMethod(depth, j.method(depth, "vkImage", "()J"))); j.check();
        if (!color_image || !color_handle || !depth_handle || !depth_image) return;
        jobject buffer = j.call(encoder, "allocateAndBeginTransientCommandBuffer", "()Lorg/lwjgl/vulkan/VkCommandBuffer;");
        auto commands = reinterpret_cast<VkCommandBuffer>(static_cast<uintptr_t>(j.address(buffer)));
        std::string weather_error;
        const auto record_weather = [&](int stage) {
            if (!weathering || !weather_error.empty()) return;
            weather.stage = stage;
            if (!onyx_overlay_record_weather(commands, (VkImage)color_image, (VkImageView)color_handle,
                    (VkImageView)depth_handle, static_cast<uint32_t>(width), static_cast<uint32_t>(height),
                    &weather) && *onyx_overlay_error())
                weather_error = onyx_overlay_error();
        };
        record_weather(0);

        std::string shaders_error;
        if (shading) {
            if (onyx_overlay_record_shaders(commands, (VkImage)color_image, (VkImageView)color_handle,
                    (VkImageView)depth_handle, static_cast<uint32_t>(width), static_cast<uint32_t>(height),
                    &lighting)) {
                if (!s.shaders_reported) {
                    s.shaders_reported = true;
                    std::fprintf(stderr, "[onyx] Shaders active (%dx%d).\n", width, height);
                }
            } else if (*onyx_overlay_error()) shaders_error = onyx_overlay_error();
        }
        int recorded = 0;
        std::string fog_error;
        if (blurring) {
            OnyxFog record{};
            record.struct_size = sizeof(record);
            record.m22 = m22;
            record.m32 = m32;
            record.distance = settings.blur_distance;
            record.fade = settings.blur_fade;
            record.strength = settings.blur_strength;
            record.red = settings.tint_red;
            record.green = settings.tint_green;
            record.blue = settings.tint_blue;
            record.opacity = settings.tint_alpha;
            record.visibility = settings.visibility();
            recorded = onyx_overlay_record_fog(commands, (VkImage)color_image, (VkImageView)color_handle,
                (VkImage)depth_image, (VkImageView)depth_handle,
                static_cast<uint32_t>(width), static_cast<uint32_t>(height), &record);
            if (!recorded && *onyx_overlay_error()) fog_error = onyx_overlay_error();
        }
        if (weathering && weather::Runtime::falling(weather.frame)) record_weather(1);
        const VkResult ended = s.end_commands(commands);
        if (ended != VK_SUCCESS) throw std::runtime_error("Unable to end the fog command buffer");



        auto execute = j.method(encoder, "execute", "(Lorg/lwjgl/vulkan/VkCommandBuffer;)V");
        env->CallVoidMethod(encoder, execute, buffer); j.check();
        if (!weather_error.empty()) retire_weather(env, weather_error.c_str());
        if (!shaders_error.empty()) disable_shaders(env, shaders_error.c_str());
        if (!fog_error.empty()) throw std::runtime_error(fog_error);
        if (recorded && !s.fog_reported) {
            s.fog_reported = true;
            std::fprintf(stderr, "[onyx] Fog blur active (%dx%d).\n", width, height);
        }
    } catch (const std::exception& error) {
        if (blurring) disable_fog(env, error.what());
        else if (shading) disable_shaders(env, error.what());
        else retire_weather(env, error.what());
    } catch (...) {
        if (blurring) disable_fog(env, "Unexpected fog rendering failure");
        else if (shading) disable_shaders(env, "Unexpected shaders rendering failure");
        else retire_weather(env, "Unexpected weather rendering failure");
    }
}





void snapshot_hand_scene(JNIEnv* env, jobject target, jdoubleArray weather_frame) {
    auto& s = state();
    auto& glass = s.hand_effect;
    if (glass.effect != 2 || glass.scene_failed) return;
    LocalFrame frame(env, 16);
    if (!frame) return;
    try {
        Java j{env};
        if (weather_frame && env->GetArrayLength(weather_frame) >= 48) {
            double raw[48]{};
            env->GetDoubleArrayRegion(weather_frame, 0, 48, raw); j.check();




            double axes[3][3]{};
            bool framed = true;
            for (int a = 0; a < 3; ++a) {
                const int r = a == 2 ? 3 : a;
                double length = 0;
                for (int c = 0; c < 3; ++c) {
                    axes[a][c] = raw[c * 4 + r];
                    length += axes[a][c] * axes[a][c];
                }
                length = std::sqrt(length);
                if (!(length > 1e-6) || !std::isfinite(length)) { framed = false; break; }
                for (auto& value : axes[a]) value /= length;
            }
            const auto to_view = [&](const double (&world)[3], float (&view)[3]) {
                double out[3]{};
                for (int a = 0; a < 3; ++a)
                    for (int c = 0; c < 3; ++c) out[a] += axes[a][c] * world[c];
                out[2] = -out[2];
                const double length = std::sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
                if (!(length > 1e-6)) return;
                for (int a = 0; a < 3; ++a) view[a] = static_cast<float>(out[a] / length);
            };
            if (framed) {
                const double world_up[3]{0, 1, 0};
                to_view(world_up, glass.up);
                const double sun[3]{raw[30], raw[31], raw[32]};
                if (std::isfinite(sun[0]) && std::isfinite(sun[1]) && std::isfinite(sun[2])) to_view(sun, glass.sun);

                const double height = std::isfinite(raw[31]) ? raw[31] : 0.0;
                const double rain = std::isfinite(raw[34]) ? std::clamp(raw[34], 0.0, 1.0) : 1.0;
                glass.sun_visible = raw[33] == 1
                    ? static_cast<float>(std::clamp(height * 6.0, 0.0, 1.0) * rain * rain) : 0.0f;
            }
            if (std::isfinite(raw[28]) && std::isfinite(raw[29]) && raw[28] > 0 && raw[29] > 0) {
                glass.level[0] = static_cast<float>(raw[28]);
                glass.level[1] = static_cast<float>(raw[29]);
            }
            for (int i = 0; i < 3; ++i)
                glass.zenith[i] = std::isfinite(raw[44 + i]) ? static_cast<float>(std::clamp(raw[44 + i], 0.0, 1.0))
                                                             : glass.zenith[i];
            glass.hud_fov = std::isfinite(raw[47]) ? static_cast<float>(std::clamp(raw[47], 5.0, 170.0)) : 70.0f;


            const double sunrise = std::isfinite(raw[39]) ? std::clamp(raw[39], 0.0, 1.0) * 0.6 : 0.0;
            for (int i = 0; i < 3; ++i) {
                const double fog = std::isfinite(raw[25 + i]) ? std::clamp(raw[25 + i], 0.0, 1.0) : 0.7;
                const double warm = std::isfinite(raw[36 + i]) ? std::clamp(raw[36 + i], 0.0, 1.0) : fog;
                glass.sky[i] = static_cast<float>(fog + (warm - fog) * sunrise);
            }
        }
        jobject color = j.call(target, "getColorTexture", "()Lcom/mojang/blaze3d/textures/GpuTexture;");
        jobject color_view = j.call(target, "getColorTextureView", "()Lcom/mojang/blaze3d/textures/GpuTextureView;");
        const jint width = j.integer(color_view, "getWidth", "(I)I", 0);
        const jint height = j.integer(color_view, "getHeight", "(I)I", 0);
        if (width <= 0 || height <= 0) return;
        if (!(j.integer(color, "usage", "()I") & 2))
            throw std::runtime_error("the colour target does not permit a copy");
        const auto image = static_cast<uint64_t>(
            env->CallLongMethod(color, j.method(color, "vkImage", "()J"))); j.check();
        if (!image) return;
        jobject buffer = j.call(s.encoder_ref, "allocateAndBeginTransientCommandBuffer",
                                "()Lorg/lwjgl/vulkan/VkCommandBuffer;");
        auto commands = reinterpret_cast<VkCommandBuffer>(static_cast<uintptr_t>(j.address(buffer)));
        const int recorded = onyx_overlay_record_hand_scene(commands, (VkImage)image,
            static_cast<uint32_t>(width), static_cast<uint32_t>(height), glass.frost);
        const VkResult ended = s.end_commands(commands);
        if (ended != VK_SUCCESS) throw std::runtime_error("Unable to end the glass scene command buffer");

        env->CallVoidMethod(s.encoder_ref, j.method(s.encoder_ref, "execute",
            "(Lorg/lwjgl/vulkan/VkCommandBuffer;)V"), buffer); j.check();
        if (!recorded && *onyx_overlay_error()) throw std::runtime_error(onyx_overlay_error());
    } catch (const std::exception& error) {
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        glass.scene_failed = true;
        std::fprintf(stderr, "[onyx] Hand glass off: %s\n", error.what());
    }
}

void JNICALL world_rendered(JNIEnv* env, jclass, jobject target, jfloat m22, jfloat m32,
                            jdoubleArray weather_frame) {
    world_passes(env, target, m22, m32, weather_frame);
    auto& s = state();
    if (env->ExceptionCheck() || !target || !s.encoder_ref) return;
    if (!s.hook.enabled() || !s.device || s.render_thread != std::this_thread::get_id()) return;
    snapshot_hand_scene(env, target, weather_frame);
}

void JNICALL release(JNIEnv* env, jclass, jobject encoder) {
    if (env->ExceptionCheck()) return;
    try {
        auto& s = state();
        if (s.encoder_ref && env->IsSameObject(encoder, s.encoder_ref)) cleanup(env);
    } catch (const std::exception& error) { report(env, error.what()); }
    catch (...) { report(env, "Unexpected cleanup failure"); }
}





void JNICALL world(JNIEnv* env, jclass) {
    if (env->ExceptionCheck()) return;
    auto& s = state();
    if (!s.hook.enabled()) return;


    {
        HandSnapshot hand_config;
        const auto hand_game = s.hand.poll(env);
        auto hand_sprite = s.hand.sprite(env);
        with_modules([&](ModuleManager& modules) {
            if (auto* hand = dynamic_cast<HandModule*>(modules.find("hand"))) {
                if (hand_game) hand->polled(*hand_game);
                if (hand_sprite) hand->sprite(std::move(*hand_sprite));
                const unsigned accent = ui::preferences(modules).accent;
                hand_config = hand->snapshot(accent);
                hand_config.outline_rgb = accent;


                if (hand_config.effect == 1) {
                    hand_config.outline_main = hand_config.outline_off = 1;
                    hand_config.outline_rgb = hand->setting<ColorSetting>("aura_color").resolve(accent);
                }

                if (hand_config.effect == 2) {
                    hand_config.outline_main = hand_config.outline_off = 1;
                    hand_config.outline_rgb = 0xFFFFFF;
                }
            }
        });
        s.hand_effect.effect = hand_config.effect;
        s.hand_effect.size = hand_config.effect_size;
        s.hand_effect.tint[0] = static_cast<float>((hand_config.glass_rgb >> 16) & 0xFF) / 255.0f;
        s.hand_effect.tint[1] = static_cast<float>((hand_config.glass_rgb >> 8) & 0xFF) / 255.0f;
        s.hand_effect.tint[2] = static_cast<float>(hand_config.glass_rgb & 0xFF) / 255.0f;
        s.hand_effect.frost = std::clamp(hand_config.glass_frost, 0.0f, 1.0f);
        s.hand_effect.reflect = std::clamp(hand_config.glass_reflect, 0.0f, 1.0f);
        s.hand_effect.thickness = std::clamp(hand_config.glass_thickness, 0.0f, 1.0f);
        s.hand.configure(env, hand_config);
    }


    {
        std::array<float, 4> layout{};
        const auto dragged = s.hud_layout.poll(env);
        with_modules([&](ModuleManager& modules) {
            if (auto* animations = dynamic_cast<GuiAnimationsModule*>(modules.find("guianimations"))) {
                if (dragged) animations->set_layout(*dragged);
                layout = animations->layout();
            }
        });
        s.hud_layout.configure(env, layout);
    }


    if (s.world_failed || !s.device || !s.encoder_ref) {

        s.block_overlay.release(env);
        publish_menu_background(env, false);

        s.hypixel_gui.configure(env, {});
        s.gui_animations.configure(env, {});
        return;
    }
    if (s.render_thread != std::this_thread::get_id()) return;



    publish_menu_background(env, true);


    LocalFrame frame(env, 68);
    if (!frame) return;
    try {
        BoxesSnapshot boxes_config;
        BlockEspSnapshot storage_config, bed_config, finder_config;
        std::vector<std::string> finder_ids;
        BedPlatesSnapshot plates_config;
        ArrowsSnapshot arrows_config;
        TrajectorySnapshot trajectory_config;
        JumpCirclesSnapshot circles_config;
        BlockOverlaySnapshot overlay_config;
        EspSnapshot esp_config, item_config;


        TargetEspSnapshot swarm_config;
        HypixelGuiSnapshot gui_config;
        GuiAnimationsSnapshot animations_config;
        float swarm_speed = 0;
        bool aura_enabled = false;
        bool wants_fire = false,wants_hurt=false;
        with_modules([&](ModuleManager& modules) {




            if(auto* no=dynamic_cast<NoRenderModule*>(modules.find("norender"))) {
                wants_fire=(no->burning && ((no->flags()>>20)&3)==3) || no->fire_reveal>0;
                wants_hurt=no->hurt_visible();
            }
            const auto prefs = onyx::ui::preferences(modules);
            const unsigned accent = prefs.accent;
            if (auto* boxes = dynamic_cast<BoxesModule*>(modules.find("boxes")))
                boxes_config = boxes->snapshot(accent);
            if (auto* esp = dynamic_cast<EspModule*>(modules.find("esp")))
                esp_config = esp->snapshot(accent,
                    {prefs.esp_inherit, prefs.hud_background, prefs.hud_opacity});
            if (auto* items = dynamic_cast<ItemEspModule*>(modules.find("itemesp")))
                item_config = items->snapshot(accent);
            if (auto* storage = dynamic_cast<StorageEspModule*>(modules.find("storageesp")))
                storage_config = storage->snapshot(accent);
            if (auto* beds = dynamic_cast<BedEspModule*>(modules.find("bedesp")))
                bed_config = beds->snapshot(accent);
            if (auto* finder = dynamic_cast<BlockFinderModule*>(modules.find("blockesp"))) {
                finder_config = finder->snapshot(accent);
                if (finder_config.active()) finder_ids = finder->ids();
            }
            if (auto* plates = dynamic_cast<BedPlatesModule*>(modules.find("bedplates")))
                plates_config = plates->snapshot(accent);
            if (auto* trajectory = dynamic_cast<TrajectoryModule*>(modules.find("trajectory")))
                trajectory_config = trajectory->snapshot(accent);
            if (auto* arrows = dynamic_cast<ArrowsModule*>(modules.find("arrows")))
                arrows_config = arrows->snapshot(accent);
            if (auto* circles = dynamic_cast<JumpCirclesModule*>(modules.find("jumpcircles")))
                circles_config = circles->snapshot(accent);
            if (auto* overlay = dynamic_cast<BlockOverlayModule*>(modules.find("blockoverlay")))
                overlay_config = overlay->snapshot(accent);
            if (auto* swarm = dynamic_cast<TargetEspModule*>(modules.find("targetesp"))) {
                swarm_config = swarm->snapshot(accent);
                swarm_speed = swarm->speed();
            }
            if (const auto* aura = modules.find("killaura")) aura_enabled = aura->enabled();
            if (auto* gui = dynamic_cast<HypixelGuiModule*>(modules.find("hypixelgui")))
                gui_config = gui->snapshot();
            if (auto* animations = dynamic_cast<GuiAnimationsModule*>(modules.find("guianimations")))
                animations_config = animations->snapshot();
        });





        Java j{env};
        jobject minecraft = client(env);


        s.hypixel_gui.configure(env, gui_config);

        s.gui_animations.configure(env, animations_config);
        OnyxContainerFrame container{};
        if (gui_config.enabled) container.view = s.hypixel_gui.frame(env, container.input);
        const bool wants_container = container.view != nullptr;

        const bool fading_container = !wants_container && gui_config.enabled && onyx_overlay_container_fading();






        bool wants_menu = false;
        {
            jobject level = env->GetObjectField(minecraft,
                j.field(minecraft, "level", "Lnet/minecraft/client/multiplayer/ClientLevel;"));
            j.check();
            if (!level) {
                jobject gui = j.get(minecraft, "gui", "Lnet/minecraft/client/gui/Gui;");
                jobject screen = j.maybe(gui, "screen", "()Lnet/minecraft/client/gui/screens/Screen;");
                wants_menu = screen && s.menu_class && s.title_screen_class
                    && !env->IsInstanceOf(screen, s.menu_class)



                    && !env->IsInstanceOf(screen, s.title_screen_class);
                j.check();
            }
        }
        const bool wants_boxes = boxes_config.active();


        const bool wants_esp = esp_config.active() || item_config.active();
        const bool wants_swarm = swarm_config.active();

        const bool wants_storage = storage_config.active() || bed_config.active();
        const bool wants_found = finder_config.active() && !finder_ids.empty();
        const bool wants_blocks = wants_storage || wants_found;
        const bool wants_plates = plates_config.active();
        const bool wants_arrows = arrows_config.active();
        const bool wants_trajectory = trajectory_config.active();
        const bool wants_circles = circles_config.active();



        const bool wants_overlay = overlay_config.active();
        const OnyxBlockOverlay* overlay = nullptr;
        if (wants_overlay) overlay = s.block_overlay.frame(env);
        else s.block_overlay.release(env);
        if (!wants_boxes && !wants_esp && !wants_menu && !wants_swarm && !wants_blocks && !wants_plates
            && !wants_arrows && !wants_trajectory && !wants_circles && !overlay && !wants_container && !fading_container && !wants_fire && !wants_hurt) return;
        const OnyxBedPlates* plates = wants_plates
            ? s.bed_plates.frame(env, {plates_config.reach(), plates_config.radius, plates_config.own,
                                       plates_config.enemy, !plates_config.bedwars_only,
                                       plates_config.refresh_ms})
            : nullptr;
        const OnyxTrajectory* trajectory = wants_trajectory ? s.trajectory.frame(env, trajectory_config) : nullptr;
        const OnyxArrows* pointers = wants_arrows ? s.arrows.frame(env, arrows_config.range) : nullptr;
        const OnyxJumpCircles* circles = wants_circles ? s.jump_circles.frame(env, circles_config.others) : nullptr;
        const OnyxBlockWorld* stored = wants_storage
            ? s.blocks.frame(env,
                             std::max(storage_config.active() ? storage_config.reach() : 0.0,
                                      bed_config.active() ? bed_config.reach() : 0.0),
                             block_box_limit,
                             (storage_config.active() ? storage_config.request() : 0u)
                                 | (bed_config.active() ? bed_config.request() : 0u))
            : nullptr;

        const OnyxBlockWorld* blocks = s.blocks.merge(stored, wants_found
            ? s.block_finder.frame(env, finder_config.reach(), block_box_limit, finder_ids) : nullptr);
        const OnyxWorld* snapshot = wants_boxes
            ? s.boxes.frame(env, boxes_config.reach(), box_entity_limit) : nullptr;


        const OnyxEspWorld* labels = wants_esp
            ? s.esp.frame(env, std::max(esp_config.active() ? esp_config.reach() : 0.0,
                                        item_config.active() ? item_config.reach() : 0.0),
                          esp_initial_capacity,
                          (esp_config.active() && (esp_config.armour || esp_config.material))


                              || (item_config.active()
                                  && (item_config.icon || item_config.highlight)),

                          esp_config.needs_sight() || item_config.needs_sight()) : nullptr;
        if (!snapshot && !labels && !blocks && !plates && !pointers && !trajectory && !overlay && !wants_menu && !wants_swarm
            && !wants_container && !wants_fire && !wants_hurt)
            return;




        OnyxTargetEsp swarm{};
        bool swarm_ready = false;
        std::string swarm_failure;
        if (wants_swarm) try {
            TargetEspSource::Geometry geometry;
            jobject entity = gameplay::hud_target(env, aura_enabled, false);
            const bool read = s.target_esp.frame(env, entity, geometry);
            if (entity) env->DeleteLocalRef(entity);
            if (read) {
                swarm.struct_size = sizeof(swarm);
                swarm.valid = geometry.valid ? 1 : 0;


                swarm.entity_id = geometry.id;
                for (int i = 0; i < 16; ++i) swarm.view_projection[i] = geometry.matrix[i];
                swarm.x = geometry.x; swarm.y = geometry.y; swarm.z = geometry.z;
                swarm.width = geometry.width; swarm.height = geometry.height;
                swarm.model_bottom = geometry.model_bottom;
                swarm.model_top = geometry.model_top;
                for (int i = 0; i < TargetEspSource::bands; ++i)
                    swarm.model_reach[i] = geometry.model_reach[i];
                swarm.speed = swarm_speed;
                swarm.size = swarm_config.swarm.blob_size;
                swarm.tail = swarm_config.swarm.tail_length;
                swarm.glow = swarm_config.swarm.glow;
                swarm.orbit = swarm_config.swarm.orbit_scale;
                swarm.red = swarm_config.swarm.red;
                swarm.green = swarm_config.swarm.green;
                swarm.blue = swarm_config.swarm.blue;
                swarm.visibility = swarm_config.fade;
                swarm_ready = true;
            }
        } catch (const std::exception& error) { swarm_failure = error.what(); }
        jobject renderer = j.get(minecraft, "gameRenderer", "Lnet/minecraft/client/renderer/GameRenderer;");
        jobject target = j.call(renderer, "mainRenderTarget", "()Lcom/mojang/blaze3d/pipeline/RenderTarget;");
        jobject view = j.call(target, "getColorTextureView", "()Lcom/mojang/blaze3d/textures/GpuTextureView;");
        if (env->CallBooleanMethod(view, j.method(view, "isClosed", "()Z"))) return;
        j.check();
        const jint width = j.integer(view, "getWidth", "(I)I", 0);
        const jint height = j.integer(view, "getHeight", "(I)I", 0);
        if (width <= 0 || height <= 0) return;
        auto image_view = static_cast<uint64_t>(env->CallLongMethod(view, j.method(view, "vkImageView", "()J")));
        j.check();
        if (!image_view) return;




        uint64_t color_image = 0;


        if ((labels && (esp_config.frosted() || item_config.frosted())) || (plates && plates->count)
            || (wants_container && !container.input.hotkeys_only) || fading_container) {
            jobject color = j.call(target, "getColorTexture", "()Lcom/mojang/blaze3d/textures/GpuTexture;");
            if (j.integer(color, "usage", "()I") & 2) {
                color_image = static_cast<uint64_t>(
                    env->CallLongMethod(color, j.method(color, "vkImage", "()J")));
                j.check();
            }
        }
        const jlong submit = j.long_field(s.encoder_ref, "currentSubmitIndex");
        const jlong completed = j.long_field(s.encoder_ref, "completedSubmitIndex");

        if (completed < s.world_submits[s.world_frame_index % s.world_submits.size()]) return;
        jobject buffer = j.call(s.encoder_ref, "allocateAndBeginTransientCommandBuffer",
                                "()Lorg/lwjgl/vulkan/VkCommandBuffer;");
        auto commands = reinterpret_cast<VkCommandBuffer>(static_cast<uintptr_t>(j.address(buffer)));



        int swarm_recorded = 0;
        if (swarm_ready && swarm_failure.empty()) try {
            swarm_recorded = onyx_overlay_record_target_esp(commands, (VkImageView)image_view,
                static_cast<uint32_t>(width), static_cast<uint32_t>(height), &swarm);
            if (!swarm_recorded && *onyx_overlay_error())
                throw std::runtime_error(onyx_overlay_error());
        } catch (const std::exception& error) { swarm_failure = error.what(); }
        OnyxItemIcons icons{};
        int menu = wants_menu ? 1 : 0;
        const bool recorded = onyx_overlay_record_world_image(commands, (VkImage)color_image,
            (VkImageView)image_view, static_cast<uint32_t>(width), static_cast<uint32_t>(height),
            s.world_scale, snapshot, labels, blocks, plates, pointers, overlay, circles, trajectory,
            &icons, &menu,
            wants_container ? &container : nullptr) != 0;


        if (wants_menu && menu == 0) publish_menu_background(env, false);
        const VkResult ended = s.end_commands(commands);
        if (!recorded) throw std::runtime_error(onyx_overlay_error());
        if (ended != VK_SUCCESS) throw std::runtime_error("Unable to end the world layer command buffer");
        env->CallVoidMethod(s.encoder_ref, j.method(s.encoder_ref, "execute",
            "(Lorg/lwjgl/vulkan/VkCommandBuffer;)V"), buffer);
        j.check();
        s.world_submits[s.world_frame_index++ % s.world_submits.size()] = submit;
        if (swarm_recorded && !s.target_esp_reported) {
            s.target_esp_reported = true;
            std::fprintf(stderr, "[onyx] Target ESP active (%dx%d).\n", width, height);
        }


        if (!swarm_failure.empty()) disable_target_esp(env, swarm_failure.c_str());










        if (icons.count) try {
            jobject gui = j.get(client(env), "gui", "Lnet/minecraft/client/gui/Gui;");

            jobject screen = j.maybe(gui, "screen", "()Lnet/minecraft/client/gui/screens/Screen;");
            if (!screen) {
                jobject gui_state = j.get(gui, "guiRenderState",
                    "Lnet/minecraft/client/renderer/state/gui/GuiRenderState;");
                s.esp.draw_icons(env, gui_state, icons);
            }
            j.check();
        } catch (const std::exception& error) {
            if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
            if (!s.icons_failed) {
                s.icons_failed = true;
                std::fprintf(stderr, "[onyx] Block-item icons unavailable: %s\n", error.what());
            }
        }




        if (wants_container) try {
            if (!container.icons.empty()) {
                jobject gui = j.get(minecraft, "gui", "Lnet/minecraft/client/gui/Gui;");
                jobject gui_state = j.get(gui, "guiRenderState",
                    "Lnet/minecraft/client/renderer/state/gui/GuiRenderState;");
                s.hypixel_gui.icons(env, gui_state, container.icons);
            }
            s.hypixel_gui.click(env, container.clicks);
            s.hypixel_gui.hold_escape(container.hold_escape);
            s.hypixel_gui.log(env, container.journal);
            j.check();
        } catch (const std::exception& error) {
            if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
            std::fprintf(stderr, "[onyx] Hypixel Helper (GUI) frame failed: %s\n", error.what());
        }
    } catch (const std::exception& error) {
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        s.world_failed = true;
        publish_menu_background(env, false);
        std::fprintf(stderr, "[onyx] World layer disabled for this session: %s\n", error.what());
    } catch (...) {
        if (env->ExceptionCheck()) env->ExceptionClear();
        s.world_failed = true;
        publish_menu_background(env, false);
        std::fprintf(stderr, "[onyx] World layer disabled for this session.\n");
    }
}

jboolean JNICALL key(JNIEnv* env, jclass, jobject client, jlong window, jint action, jobject event) {
    if (env->ExceptionCheck() || !state().hook.enabled()) return JNI_FALSE;
    try {
        const auto input = read_module_key(env, client, window, action, event, state().menu_class);
        bool consumed = false;
        with_modules([&](ModuleManager& modules) { consumed = input.apply(modules); });
        return consumed ? JNI_TRUE : JNI_FALSE;
    } catch (const std::exception& error) { report(env, error.what()); }
    catch (...) { report(env, "Unexpected module keyboard failure"); }
    return JNI_FALSE;
}



jboolean JNICALL chat(JNIEnv* env, jclass, jstring message) {
    if (env->ExceptionCheck() || !message) return JNI_FALSE;
    LocalFrame frame(env, 64);
    if (!frame) return JNI_FALSE;
    std::string line;
    try {
        const char* chars = env->GetStringUTFChars(message, nullptr);
        if (env->ExceptionCheck() || !chars) { env->ExceptionClear(); return JNI_FALSE; }
        line = chars;
        env->ReleaseStringUTFChars(message, chars);
        const auto words = detail::split(line);
        if (!words.empty() && detail::equals_ignore_case(words[0], ".friend")) {
            auto reply = static_cast<jstring>(env->CallStaticObjectMethod(state().aura_class, state().aura_friend, message));
            Java{env}.check();
            if (!reply) throw std::runtime_error("Missing friend command reply");
            const char* text = env->GetStringUTFChars(reply, nullptr);
            Java{env}.check();
            if (!text) throw std::runtime_error("Cannot read friend reply");
            const std::string feedback(text);
            env->ReleaseStringUTFChars(reply, text);

            const bool failed = feedback.starts_with("Usage") || feedback.starts_with("Not a friend")
                || feedback.starts_with("Friend command failed");
            const bool changed = feedback.starts_with("Added") || feedback.starts_with("Removed");
            print_chat(env, ChatLine(feedback, failed ? chat_color::bad : changed ? chat_color::good : chat_color::body));
            return JNI_TRUE;
        }
        if (!words.empty() && detail::equals_ignore_case(words[0], ".player")) {
            const std::string name = accounts::session_name();
            if (name.empty()) print_chat(env, ChatLine("Cannot read your player name.", chat_color::bad));
            else {
                accounts::clipboard_set(name.c_str());
                print_chat(env, ChatLine("Your name: ").add(name, chat_color::accent).add(" (copied)", chat_color::good));
            }
            return JNI_TRUE;
        }
        if (!words.empty() && detail::equals_ignore_case(words[0], ".packetlog")) {
            const auto packetLogRoot=configs_directory().parent_path().u16string();
            auto& runtime=gameplay::runtime();std::string feedback;
            {
                std::lock_guard lock(runtime.mutex);
                gameplay::Api api{env,runtime.bindings};
                auto reply=api.call("plCommand",static_cast<jobject>(message),api.text(packetLogRoot));
                const char* text=env->GetStringUTFChars(static_cast<jstring>(reply),nullptr);Java{env}.check();
                feedback=text?text:"Packet log failed";if(text)env->ReleaseStringUTFChars(static_cast<jstring>(reply),text);
                runtime.packetLogging=api.call<bool>("plActive");
            }
            print_chat(env,ChatLine(feedback));return JNI_TRUE;
        }
        if (!words.empty() && detail::equals_ignore_case(words[0], ".next")) {
            const auto [sent, reply] = gameplay::next_game(env);
            print_chat(env, ChatLine(std::string(reply.begin(), reply.end()), sent ? chat_color::body : chat_color::bad));
            return JNI_TRUE;
        }

        const std::filesystem::path& configs = configs_directory();
        CommandResult result;
        with_modules([&](ModuleManager& modules) { result = run_command(line, modules, configs); });
        if (!result.handled) return JNI_FALSE;
        for (const auto& reply : result.lines) print_chat(env, reply);
        if (!result.open_path.empty()) open_folder(env, result.open_path);
        if (result.unload) {


            auto id = env->GetStaticMethodID(state().menu_class, "requestUnload", "()V");
            if (id && !env->ExceptionCheck()) env->CallStaticVoidMethod(state().menu_class, id);
            if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        }
        return JNI_TRUE;
    } catch (const std::exception& error) {
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        std::fprintf(stderr, "[onyx] Chat command failed: %s\n", error.what());
    } catch (...) {
        if (env->ExceptionCheck()) { env->ExceptionClear(); }
        std::fprintf(stderr, "[onyx] Chat command failed.\n");
    }

    std::string_view trimmed = line;
    while (!trimmed.empty() && trimmed.front() == ' ') trimmed.remove_prefix(1);
    return !trimmed.empty() && trimmed.front() == command_prefix ? JNI_TRUE : JNI_FALSE;
}


void JNICALL unload_now(JNIEnv* env, jclass) { uninstall(env); }
}

void install(JavaVM* vm, JNIEnv* env) {
    auto& s = state();
    if (s.hook.installed()) {
        if (!s.aura_class || !s.aura_start || !s.aura_stop || !s.aura_shutdown || !s.aura_friend) {
            report(env, "Incomplete gameplay installation; restart Minecraft before retrying"); return;
        }
        env->CallStaticVoidMethod(s.aura_class, s.aura_start);
        if (env->ExceptionCheck()) { report(env, "Could not restart gameplay bridge"); return; }
        accounts::resume();
        s.hook.set_enabled(env, true); return;
    }
    if (s.attempted) return;
    LocalFrame frame(env, 128);
    if (!frame) return;
    jvmtiEnv* discovery = nullptr;
    if (vm->GetEnv(reinterpret_cast<void**>(&discovery), JVMTI_VERSION_1_2) != JNI_OK) return;
    jint count = 0;
    jclass* classes = nullptr;
    jclass surface = nullptr, encoder = nullptr;
    if (discovery->GetLoadedClasses(&count, &classes) == JVMTI_ERROR_NONE) {
        for (jint i = 0; i < count; ++i) {
            char* signature = nullptr;
            if (discovery->GetClassSignature(classes[i], &signature, nullptr) == JVMTI_ERROR_NONE && signature) {
                if (std::strcmp(signature, "Lcom/mojang/blaze3d/vulkan/VulkanGpuSurface;") == 0 && !surface)
                    surface = static_cast<jclass>(env->NewLocalRef(classes[i]));
                if (std::strcmp(signature, "Lcom/mojang/blaze3d/vulkan/VulkanCommandEncoder;") == 0 && !encoder)
                    encoder = static_cast<jclass>(env->NewLocalRef(classes[i]));
                discovery->Deallocate(reinterpret_cast<unsigned char*>(signature));
            }
            env->DeleteLocalRef(classes[i]);
        }
        discovery->Deallocate(reinterpret_cast<unsigned char*>(classes));
    }
    jobject loader = nullptr;
    if (surface) discovery->GetClassLoader(surface, &loader);
    discovery->DisposeEnvironment();
    if (!surface || !encoder || !loader) {
        std::fprintf(stderr, "[onyx] No loaded Minecraft Vulkan renderer. Inject after reaching the main menu.\n");
        return;
    }
    s.attempted = true;
    try {
        Java j{env};
        s.loader = env->NewGlobalRef(loader); j.check();
        auto shared = j.load("net.minecraft.SharedConstants");
        auto version_interface = j.load("net.minecraft.WorldVersion");
        auto version_id = env->GetStaticMethodID(shared, "getCurrentVersion", "()Lnet/minecraft/WorldVersion;"); j.check();
        jobject version = env->CallStaticObjectMethod(shared, version_id); j.check();
        auto id_method = env->GetMethodID(version_interface, "id", "()Ljava/lang/String;"); j.check();
        auto id = static_cast<jstring>(env->CallObjectMethod(version, id_method)); j.check();
        if (!id) throw std::runtime_error("Missing Minecraft version");
        const char* chars = env->GetStringUTFChars(id, nullptr); j.check();
        if (!chars) throw std::runtime_error("Cannot read Minecraft version");
        bool supported = std::strcmp(chars, "26.2") == 0;
        env->ReleaseStringUTFChars(id, chars);
        if (!supported) throw std::runtime_error("Only Minecraft 26.2 is supported by these bindings");
        s.vk_class = static_cast<jclass>(env->NewGlobalRef(j.load("org.lwjgl.vulkan.VK"))); j.check();
        s.const_class = static_cast<jclass>(env->NewGlobalRef(j.load("com.mojang.blaze3d.vulkan.VulkanConst"))); j.check();
        s.minecraft_class = static_cast<jclass>(env->NewGlobalRef(j.load("net.minecraft.client.Minecraft"))); j.check();
        s.glfw_class = static_cast<jclass>(env->NewGlobalRef(j.load("org.lwjgl.glfw.GLFW"))); j.check();
        s.component_class = static_cast<jclass>(env->NewGlobalRef(j.load("net.minecraft.network.chat.Component"))); j.check();
        s.style_class = static_cast<jclass>(env->NewGlobalRef(j.load("net.minecraft.network.chat.Style"))); j.check();
        s.util_class = static_cast<jclass>(env->NewGlobalRef(j.load("net.minecraft.util.Util"))); j.check();
        jclass boolean_type = env->FindClass("java/lang/Boolean"); j.check();
        s.boolean_class = static_cast<jclass>(env->NewGlobalRef(boolean_type)); j.check();
        s.chat_screen_class = static_cast<jclass>(env->NewGlobalRef(j.load("net.minecraft.client.gui.screens.ChatScreen"))); j.check();
        s.pause_screen_class = static_cast<jclass>(env->NewGlobalRef(j.load("net.minecraft.client.gui.screens.PauseScreen"))); j.check();
        s.title_screen_class = static_cast<jclass>(env->NewGlobalRef(j.load("net.minecraft.client.gui.screens.TitleScreen"))); j.check();
        s.menu_input.init(env, s.minecraft_class, s.glfw_class);


        jclass menu = find_in_loader(env, loader, "dev.onyx.bridge.MenuScreen");
        if (!menu) { menu = env->DefineClass("dev/onyx/bridge/MenuScreen", loader,
            reinterpret_cast<const jbyte*>(menu_bytes), sizeof(menu_bytes)); j.check(); }
        s.menu_class = static_cast<jclass>(env->NewGlobalRef(menu)); j.check();
        s.menu_input.init_screen(env, s.menu_class);
        JNINativeMethod menu_natives[]{
            {const_cast<char*>("unloadNow"), const_cast<char*>("()V"), reinterpret_cast<void*>(unload_now)}};
        if (env->RegisterNatives(s.menu_class, menu_natives, 1) != JNI_OK) throw std::runtime_error("Could not bind the unload callback");
        j.check();
        JNINativeMethod methods[]{
            {const_cast<char*>("noRender"), const_cast<char*>("(ZII)I"), reinterpret_cast<void*>(no_render)},
            {const_cast<char*>("render"), const_cast<char*>("(Ljava/lang/Object;Ljava/lang/Object;Ljava/lang/Object;)V"), reinterpret_cast<void*>(render)},
            {const_cast<char*>("release"), const_cast<char*>("(Ljava/lang/Object;)V"), reinterpret_cast<void*>(release)},
            {const_cast<char*>("chat"), const_cast<char*>("(Ljava/lang/String;)Z"), reinterpret_cast<void*>(chat)},
            {const_cast<char*>("key"), const_cast<char*>("(Ljava/lang/Object;JILjava/lang/Object;)Z"), reinterpret_cast<void*>(key)},
            {const_cast<char*>("fog"), const_cast<char*>("([F)Z"), reinterpret_cast<void*>(fog)},
            {const_cast<char*>("worldRendered"), const_cast<char*>("(Ljava/lang/Object;FF[D)V"), reinterpret_cast<void*>(world_rendered)},
            {const_cast<char*>("zoom"), const_cast<char*>("([F)Z"), reinterpret_cast<void*>(zoom)},
            {const_cast<char*>("zoomHand"), const_cast<char*>("()Z"), reinterpret_cast<void*>(zoom_hand)},
            {const_cast<char*>("camera"), const_cast<char*>("([D)Z"), reinterpret_cast<void*>(camera)},
            {const_cast<char*>("skybox"), const_cast<char*>("(Ljava/lang/Object;[F)Z"), reinterpret_cast<void*>(skybox)},
            {const_cast<char*>("skyHidden"), const_cast<char*>("()Z"), reinterpret_cast<void*>(sky_hidden)},
            {const_cast<char*>("clouds"), const_cast<char*>("()Z"), reinterpret_cast<void*>(clouds_hidden)},
            {const_cast<char*>("ambience"), const_cast<char*>("([F)Z"), reinterpret_cast<void*>(ambience)},
            {const_cast<char*>("ambienceTime"), const_cast<char*>("(J)J"), reinterpret_cast<void*>(ambience_time)},
            {const_cast<char*>("ambienceFrame"), const_cast<char*>("()I"), reinterpret_cast<void*>(ambience_frame)},
            {const_cast<char*>("ambienceTint"), const_cast<char*>("(IIIII)I"), reinterpret_cast<void*>(ambience_tint)},
            {const_cast<char*>("glowOutline"), const_cast<char*>("(II)I"), reinterpret_cast<void*>(glow_outline)},
            {const_cast<char*>("glowFriend"), const_cast<char*>("(Ljava/lang/String;)Z"), reinterpret_cast<void*>(glow_friend)},
            {const_cast<char*>("glowComposite"), const_cast<char*>("(Ljava/lang/Object;Ljava/lang/Object;)Z"), reinterpret_cast<void*>(glow_composite)},
            {const_cast<char*>("handOutline"), const_cast<char*>("(Ljava/lang/Object;Ljava/lang/Object;Ljava/lang/Object;F[F)Z"), reinterpret_cast<void*>(hand_outline)},
            {const_cast<char*>("world"), const_cast<char*>("()V"), reinterpret_cast<void*>(world)}};


        for (const auto& embedded : aura_classes) {
            std::string binary(embedded.name);
            std::replace(binary.begin(), binary.end(), '/', '.');
            jclass type = find_in_loader(env, loader, binary.c_str());
            if (!type) type = env->DefineClass(embedded.name, loader,
                reinterpret_cast<const jbyte*>(embedded.bytes), static_cast<jsize>(embedded.size));
            j.check();
            if (!type) throw std::runtime_error("Could not define gameplay bridge");
            if (binary == "dev.onyx.bridge.AuraBridge") {
                s.aura_class = static_cast<jclass>(env->NewGlobalRef(type)); j.check();
                if (!s.aura_class) throw std::runtime_error("Cannot retain gameplay bridge");
            }
        }
        const JvmHook::Target targets[]{
            {"net/minecraft/client/particle/QuadParticleGroup",j.load("net.minecraft.client.particle.QuadParticleGroup")},
            {"net/minecraft/client/particle/ItemPickupParticleGroup",j.load("net.minecraft.client.particle.ItemPickupParticleGroup")},
            {"net/minecraft/client/particle/ElderGuardianParticleGroup",j.load("net.minecraft.client.particle.ElderGuardianParticleGroup")},
            {"net/minecraft/client/renderer/ScreenEffectRenderer",j.load("net.minecraft.client.renderer.ScreenEffectRenderer")},
            {"net/minecraft/client/particle/ParticleEngine",j.load("net.minecraft.client.particle.ParticleEngine")},
            {"net/minecraft/client/renderer/fog/environment/MobEffectFogEnvironment",j.load("net.minecraft.client.renderer.fog.environment.MobEffectFogEnvironment")},
            {"com/mojang/blaze3d/vulkan/VulkanGpuSurface", surface},
            {"com/mojang/blaze3d/vulkan/VulkanCommandEncoder", encoder},
            {"net/minecraft/client/gui/screens/ChatScreen", s.chat_screen_class},
            {"net/minecraft/client/gui/screens/PauseScreen", s.pause_screen_class},

            {"net/minecraft/client/gui/screens/Screen", j.load("net.minecraft.client.gui.screens.Screen")},
            {"net/minecraft/client/KeyboardHandler", j.load("net.minecraft.client.KeyboardHandler")},
            {"net/minecraft/client/Minecraft", s.minecraft_class},
            {"net/minecraft/client/player/LocalPlayer", j.load("net.minecraft.client.player.LocalPlayer")},

            {"net/minecraft/client/DeltaTracker$Timer", j.load("net.minecraft.client.DeltaTracker$Timer")},
            {"net/minecraft/client/player/KeyboardInput", j.load("net.minecraft.client.player.KeyboardInput")},
            {"net/minecraft/world/entity/Entity", j.load("net.minecraft.world.entity.Entity")},
            {"net/minecraft/world/entity/LivingEntity", j.load("net.minecraft.world.entity.LivingEntity")},
            {"net/minecraft/world/entity/player/Player", j.load("net.minecraft.world.entity.player.Player")},
            {"net/minecraft/world/entity/player/Inventory", j.load("net.minecraft.world.entity.player.Inventory")},
            {"net/minecraft/client/multiplayer/MultiPlayerGameMode", j.load("net.minecraft.client.multiplayer.MultiPlayerGameMode")},
            {"net/minecraft/network/Connection", j.load("net.minecraft.network.Connection")},
            {"net/minecraft/network/PacketProcessor$ListenerAndPacket", j.load("net.minecraft.network.PacketProcessor$ListenerAndPacket")},
            {"net/minecraft/client/multiplayer/ClientPacketListener", j.load("net.minecraft.client.multiplayer.ClientPacketListener")},
            {"net/minecraft/client/renderer/GameRenderer", j.load("net.minecraft.client.renderer.GameRenderer")},
            {"net/minecraft/client/renderer/entity/LivingEntityRenderer", j.load("net.minecraft.client.renderer.entity.LivingEntityRenderer")},
            {"net/minecraft/client/renderer/ItemInHandRenderer", j.load("net.minecraft.client.renderer.ItemInHandRenderer")},

            {"net/minecraft/client/renderer/entity/player/AvatarRenderer",
             j.load("net.minecraft.client.renderer.entity.player.AvatarRenderer")},

            {"net/minecraft/client/renderer/feature/FeatureRenderDispatcher",
             j.load("net.minecraft.client.renderer.feature.FeatureRenderDispatcher")},
            {"net/minecraft/client/renderer/fog/FogRenderer", j.load("net.minecraft.client.renderer.fog.FogRenderer")},
            {"net/minecraft/client/renderer/GameRenderer", j.load("net.minecraft.client.renderer.GameRenderer")},
            {"net/minecraft/client/Camera", j.load("net.minecraft.client.Camera")},

            {"net/minecraft/client/MouseHandler", j.load("net.minecraft.client.MouseHandler")},
            {"net/minecraft/client/renderer/SkyRenderer", j.load("net.minecraft.client.renderer.SkyRenderer")},
            {"net/minecraft/client/renderer/CloudRenderer", j.load("net.minecraft.client.renderer.CloudRenderer")},
            {"net/minecraft/client/renderer/Lightmap", j.load("net.minecraft.client.renderer.Lightmap")},
            {"net/minecraft/client/ClientClockManager", j.load("net.minecraft.client.ClientClockManager")},


            {"net/minecraft/world/level/Level", j.load("net.minecraft.world.level.Level")},
            {"net/minecraft/client/multiplayer/ClientLevel", j.load("net.minecraft.client.multiplayer.ClientLevel")},
            {"net/minecraft/client/renderer/BiomeColors", j.load("net.minecraft.client.renderer.BiomeColors")},
            {"net/minecraft/client/color/block/BlockTintSource", j.load("net.minecraft.client.color.block.BlockTintSource")},
            {"net/minecraft/client/renderer/chunk/SectionRenderDispatcher$RenderSection",
             j.load("net.minecraft.client.renderer.chunk.SectionRenderDispatcher$RenderSection")},



            {"net/minecraft/client/renderer/entity/EntityRenderDispatcher",
             j.load("net.minecraft.client.renderer.entity.EntityRenderDispatcher")},
            {"net/minecraft/client/renderer/LevelRenderer",
             j.load("net.minecraft.client.renderer.LevelRenderer")},


            {"net/minecraft/server/packs/repository/Pack",
             j.load("net.minecraft.server.packs.repository.Pack")},



            {"net/minecraft/client/gui/components/CommandSuggestions",
             j.load("net.minecraft.client.gui.components.CommandSuggestions")},
            {"net/minecraft/client/gui/screens/inventory/AbstractContainerScreen",
             j.load("net.minecraft.client.gui.screens.inventory.AbstractContainerScreen")},
            {"net/minecraft/client/gui/screens/inventory/ContainerScreen",
             j.load("net.minecraft.client.gui.screens.inventory.ContainerScreen")},


            {"net/minecraft/client/gui/Gui", j.load("net.minecraft.client.gui.Gui")},
            {"net/minecraft/client/gui/Hud", j.load("net.minecraft.client.gui.Hud")},
            {"net/minecraft/client/gui/render/GuiRenderer", j.load("net.minecraft.client.gui.render.GuiRenderer")},

            {"net/minecraft/client/gui/components/BossHealthOverlay",
             j.load("net.minecraft.client.gui.components.BossHealthOverlay")},

            {"net/minecraft/client/gui/screens/MenuScreens$ScreenConstructor",
             j.load("net.minecraft.client.gui.screens.MenuScreens$ScreenConstructor")}};
        with_modules([](ModuleManager& modules) { modules.reset_input(); });
        s.zoom.forget();
        s.zoom_timed = false;
        s.free_camera.forget();
        s.free_camera_timed = false;
        forget_ambience();






        gameplay::bind(env, s.aura_class, j.load("dev.onyx.bridge.GameAccess"),
            {aura_snapshot, aura_disable, [] { return configs_directory().parent_path().u16string(); }, autosprint_snapshot, velocity_snapshot, scaffold_snapshot, bedbreaker_snapshot, hitsound_snapshot, particles_snapshot, nodelay_snapshot, deposit_snapshot,
             [](JNIEnv* env, const std::string& text, bool good) {
                 try { print_chat(env, ChatLine(text, good ? chat_color::good : chat_color::bad)); }
                 catch (...) { if (env->ExceptionCheck()) env->ExceptionClear(); }
             }, [] {
                 AimbotSnapshot out;
                 with_modules([&](ModuleManager& modules) {
                     if (auto* aim = dynamic_cast<AimbotModule*>(modules.find("aimbot"))) out = aim->snapshot();
                 });
                 return out;
             }, [](bool hit,int count) {
                 with_modules([&](ModuleManager& modules) {modules.projectile_notice(hit,count);});
             }, [] {
                 InventoryManagerSnapshot out;
                 with_modules([&](ModuleManager& modules) {
                     if(auto* module=dynamic_cast<InventoryManagerModule*>(modules.find("inventorymanager")))out=module->snapshot();
                 });
                 return out;
             }, [] {
                 ChestStealerSnapshot out;
                 with_modules([&](ModuleManager& modules) {
                     if(auto* module=dynamic_cast<ChestStealerModule*>(modules.find("cheststealer")))out=module->snapshot();
                 });
                 return out;
             }, [](std::string_view id) {
                 with_modules([&](ModuleManager& modules) {
                     if((id=="inventorymanager" || id=="cheststealer"))
                         if(auto* module=modules.find(id))module->set_enabled(false);
                 });
             }, [] {
                 with_modules([](ModuleManager& modules) {modules.reset_activity_binds();});
             }, [] {
                 StasisSnapshot out;
                 with_modules([&](ModuleManager& modules) {
                     if(auto* module=dynamic_cast<StasisModule*>(modules.find("stasis")))out=module->snapshot();
                 });
                 return out;
              }, [] {
                   JumpResetSnapshot out;
                   with_modules([&](ModuleManager& modules) {
                       if(auto* module=dynamic_cast<JumpResetModule*>(modules.find("jumpreset")))out=module->snapshot();
                   });
                   return out;
               }, fastmine_snapshot, backtrack_snapshot, nohunger_snapshot, safewalk_snapshot,
               nofall_snapshot, noslow_snapshot});
        if (!s.hook.install(vm, env, targets, static_cast<int>(std::size(targets)),
                            methods, static_cast<int>(std::size(methods)), false))
            throw std::runtime_error("Could not install renderer/gameplay callbacks; restart before retrying");

        std::vector<std::string> block_names;
        {
            auto& runtime=gameplay::runtime();std::lock_guard lock(runtime.mutex);
            gameplay::Api api{env,runtime.bindings};
            auto entries=api.call("iterator",api.call("scBlockNames"));
            while(api.call<bool>("hasNext",entries)) {
                LocalFrame frame(env,16);
                if(!frame)throw std::runtime_error("Cannot enumerate block registry");
                const auto name=api.string(api.call("scString",api.call("next",entries)));
                block_names.emplace_back(name.begin(),name.end());
            }
        }
        with_modules([&](ModuleManager& modules) {
            if(auto* scaffold=dynamic_cast<ScaffoldModule*>(modules.find("scaffold")))scaffold->block_catalogue(block_names);
            if(auto* finder=dynamic_cast<BlockFinderModule*>(modules.find("blockesp")))finder->block_catalogue(block_names);
        });
        std::vector<InventoryManagerModule::Item> inventory_catalogue;
        {
            auto& runtime=gameplay::runtime();std::lock_guard lock(runtime.mutex);
            gameplay::Api api{env,runtime.bindings};
            auto rows=static_cast<jobjectArray>(api.call("imCatalogue"));
            for(int i=0;rows && i<env->GetArrayLength(rows);++i) {
                LocalFrame frame(env,8);if(!frame)break;
                auto row=static_cast<jstring>(env->GetObjectArrayElement(rows,i));j.check();
                const char* chars=env->GetStringUTFChars(row,nullptr);j.check();
                std::string value=chars?chars:"";if(chars)env->ReleaseStringUTFChars(row,chars);
                auto first=value.find('\t'),second=value.find('\t',first+1);
                if(first==std::string::npos || second==std::string::npos)continue;
                inventory_catalogue.push_back({std::stoi(value.substr(0,first)),value.substr(first+1,second-first-1),value.substr(second+1),{}});
            }
        }
        std::sort(inventory_catalogue.begin(),inventory_catalogue.end(),[](const auto& a,const auto& b){return a.key<b.key;});
        with_modules([&](ModuleManager& modules) {
            if(auto* inventory=dynamic_cast<InventoryManagerModule*>(modules.find("inventorymanager")))inventory->catalogue=std::move(inventory_catalogue);
        });
        s.aura_stop = env->GetStaticMethodID(s.aura_class, "requestStop", "()V"); j.check();
        s.aura_shutdown = env->GetStaticMethodID(s.aura_class, "shutdown", "()V"); j.check();
        s.aura_friend = env->GetStaticMethodID(s.aura_class, "friendCommand", "(Ljava/lang/String;)Ljava/lang/String;"); j.check();
        accounts::init(env, j.load("dev.onyx.bridge.AccountIo"), j.load("dev.onyx.bridge.AccountSession"));
        s.boxes.init(env, j.load("dev.onyx.bridge.BoxesAccess"));
        s.blocks.init(env, j.load("dev.onyx.bridge.BlockEspAccess"));
        s.block_finder.init(env, j.load("dev.onyx.bridge.BlockFinderAccess"));
        s.bed_plates.init(env, j.load("dev.onyx.bridge.BedPlatesAccess"));
        s.trajectory.init(env, j.load("dev.onyx.bridge.TrajectoryAccess"));
        s.arrows.init(env, j.load("dev.onyx.bridge.ArrowsAccess"));
        s.jump_circles.init(env, j.load("dev.onyx.bridge.JumpCirclesAccess"));
        s.block_overlay.init(env, j.load("dev.onyx.bridge.BlockOverlayAccess"));
        s.esp.init(env, j.load("dev.onyx.bridge.EspAccess"));
        s.inventory_icons=static_cast<jclass>(env->NewGlobalRef(j.load("dev.onyx.bridge.InventoryIcons")));j.check();
        s.inventory_icons_render=env->GetStaticMethodID(s.inventory_icons,"render","([I[F)J");j.check();
        s.inventory_icons_close=env->GetStaticMethodID(s.inventory_icons,"close","()V");j.check();
        s.hypixel_gui.init(env, j.load("dev.onyx.bridge.HypixelGuiAccess"));
        s.gui_animations.init(env, j.load("dev.onyx.bridge.GuiAnimationsAccess"));
        s.hand.init(env, j.load("dev.onyx.bridge.HandAccess"));
        s.hud_layout.init(env, j.load("dev.onyx.bridge.HudLayoutAccess"));
        s.target_esp.init(env, j.load("dev.onyx.bridge.TargetEspAccess"));


        s.glow_class = static_cast<jclass>(env->NewGlobalRef(j.load("dev.onyx.bridge.GlowAccess"))); j.check();
        s.glow_owns = env->GetStaticFieldID(s.glow_class, "owns", "Z"); j.check();
        s.glow_take = env->GetStaticMethodID(s.glow_class, "takeLights", "([D)I"); j.check();
        s.background_class = static_cast<jclass>(env->NewGlobalRef(j.load("dev.onyx.bridge.BackgroundAccess"))); j.check();
        s.weather_class = static_cast<jclass>(env->NewGlobalRef(j.load("dev.onyx.bridge.WeatherAccess"))); j.check();
        s.weather_heights = env->GetStaticMethodID(s.weather_class, "heights", "(IIIII[I)Z"); j.check();
        s.weather_play = env->GetStaticMethodID(s.weather_class, "play", "(IDDDFF)V"); j.check();
        s.weather.forget();
        s.weather_failed = false;
        s.weather_timed = false;
        s.weather_audio.bind(env, s.weather_class);
        s.weather_audio_failed = false;
        for (bool& noticed : s.weather_noticed) noticed = false;
        s.background_painting = env->GetStaticFieldID(s.background_class, "painting", "Z"); j.check();
        s.glow.forget();
        if (!s.camera_access_class) {
            s.camera_access_class = static_cast<jclass>(env->NewGlobalRef(j.load("dev.onyx.bridge.CameraAccess"))); j.check();
        }
        s.camera_access_type = env->GetStaticMethodID(s.camera_access_class, "cameraType", "(I)V"); j.check();
        s.aura_start = env->GetStaticMethodID(s.aura_class, "start", "()V"); j.check();
        env->CallStaticVoidMethod(s.aura_class, s.aura_start); j.check();


        {
            const auto& configs = configs_directory();
            const auto last = read_last_config(configs);
            if (!last.empty()) {
                std::string outcome;
                with_modules([&](ModuleManager& modules) { outcome = load_config(configs, last, modules); });
                if (outcome.empty()) std::fprintf(stderr, "[onyx] Loaded last config \"%s\".\n", last.c_str());
                else std::fprintf(stderr, "[onyx] Could not load last config \"%s\": %s\n", last.c_str(), outcome.c_str());
            }
        }

        s.hook.set_enabled(env, true);


        if (jclass legacy_pack = j.load("dev.onyx.bridge.LegacyPack")) {
            if (jmethodID refresh = env->GetStaticMethodID(legacy_pack, "refresh", "()V"); refresh && !env->ExceptionCheck())
                env->CallStaticVoidMethod(legacy_pack, refresh);
            if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        }
        std::fprintf(stderr, "[onyx] Minecraft 26.2 renderer, chat, pause-menu and KillAura hooks installed. Type .help in chat.\n");
    } catch (const std::exception& error) { report(env, error.what()); }
    catch (...) { report(env, "Unexpected hook setup failure"); }
}
void stop(JNIEnv* env) {
    accounts::stop(env);
    now_playing::shutdown();
    release_zoom(env);
    release_free_camera(env);
    forget_ambience();
    state().hook.set_enabled(env, false);
    with_modules([](ModuleManager& modules) { modules.reset_input(); });
    stop_aura(env);
    try { state().menu_input.request_close(env); }
    catch (...) { report(env, "Unable to restore menu input during stop"); }
}
void uninstall(JNIEnv* env) {
    accounts::stop(env);
    now_playing::shutdown();
    auto& s = state();
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    release_zoom(env);
    forget_ambience();
    s.hook.set_enabled(env, false);
    with_modules([](ModuleManager& modules) { modules.reset_input(); });
    try { s.menu_input.request_close(env); }
    catch (...) {
        if (env->ExceptionCheck()) env->ExceptionClear();
        std::fprintf(stderr, "[onyx] Unable to restore the previous screen; Escape closes it.\n");
    }
    try { cleanup(env); }
    catch (const std::exception& error) {
        if (env->ExceptionCheck()) env->ExceptionClear();
        std::fprintf(stderr, "[onyx] Renderer cleanup during unload failed: %s\n", error.what());
    }
    stop_aura(env, true);
    s.hook.uninstall(env);
    try { gameplay::unbind(env); }
    catch (...) {
        if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
        std::fprintf(stderr, "[onyx] Native gameplay reference cleanup failed.\n");
    }
    s.aura_start = s.aura_stop = s.aura_shutdown = s.aura_friend = nullptr;
    s.options_smooth = nullptr; s.minecraft_options = nullptr; s.minecraft_instance = nullptr;
    s.boxes.reset(env);
    s.blocks.reset(env);
    s.block_finder.reset(env);
    s.bed_plates.reset(env);
    s.trajectory.reset(env);
    s.arrows.reset(env);
    s.jump_circles.reset(env);
    s.block_overlay.reset(env);
    s.esp.reset(env);
    s.hypixel_gui.reset(env);
    s.gui_animations.reset(env);
    s.hud_layout.reset(env);
    s.hand.reset(env);
    s.target_esp.reset(env);


    if (s.glow_class && s.glow_owns) {
        env->SetStaticBooleanField(s.glow_class, s.glow_owns, JNI_FALSE);
        if (env->ExceptionCheck()) env->ExceptionClear();
    }
    s.glow.forget();
    s.glow_owns = nullptr;
    s.glow_claimed = false;
    s.glow_declined = false;
    s.glow_reported = false;


    if (s.background_class && s.background_painting) {
        env->SetStaticBooleanField(s.background_class, s.background_painting, JNI_FALSE);
        if (env->ExceptionCheck()) env->ExceptionClear();
    }
    s.background_painting = nullptr;
    s.weather_audio.release(env);
    s.menu_input.reset();
    for (jclass* reference : {&s.vk_class, &s.const_class, &s.minecraft_class, &s.glfw_class,
                              &s.menu_class, &s.chat_screen_class, &s.pause_screen_class,
                              &s.component_class, &s.style_class,
                              &s.boolean_class, &s.util_class, &s.aura_class, &s.inventory_icons, &s.options_class,
                              &s.glow_class, &s.background_class, &s.weather_class,
                              &s.title_screen_class}) {
        if (*reference) env->DeleteGlobalRef(*reference);
        *reference = nullptr;
    }
    if (s.loader) env->DeleteGlobalRef(s.loader);
    s.loader = nullptr;
    if (s.encoder_ref) { env->DeleteGlobalRef(s.encoder_ref); s.encoder_ref = nullptr; }
    s.attempted = false;
    s.world_failed = false;
    s.configs.clear();
    s.intro_seconds = 0;
    s.home = {};
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); }
    std::fprintf(stderr, "[onyx] Unloaded: stock bytecode restored, hooks and GPU resources released. Re-inject to start again.\n");
    onyx_stop();
}
}
