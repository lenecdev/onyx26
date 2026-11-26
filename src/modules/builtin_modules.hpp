#pragma once
#include "module_manager.hpp"
#include "../ui/layout.hpp"
#include "boxes.hpp"
#include "esp.hpp"
#include "glow.hpp"
#include "item_esp.hpp"
#include "killaura.hpp"
#include "aimbot.hpp"
#include "bedbreaker.hpp"
#include "hitsound.hpp"
#include "particles.hpp"
#include "autosprint.hpp"
#include "velocity.hpp"
#include "jumpreset.hpp"
#include "nohunger.hpp"
#include "safewalk.hpp"
#include "nofall.hpp"
#include "noslow.hpp"
#include "stasis.hpp"
#include "fog.hpp"
#include "shaders.hpp"
#include "zoom.hpp"
#include "freecam.hpp"
#include "freelook.hpp"
#include "skybox.hpp"
#include "ambience.hpp"
#include "scaffold.hpp"
#include "target_esp.hpp"
#include "storage_esp.hpp"
#include "block_finder.hpp"
#include "bed_esp.hpp"
#include "bed_plates.hpp"
#include "block_overlay.hpp"
#include "arrows.hpp"
#include "trajectory.hpp"
#include "jump_circles.hpp"
#include "arraylist.hpp"
#include "hud_info.hpp"
#include "hypixel_gui.hpp"
#include "nodelay.hpp"
#include "fastmine.hpp"
#include "backtrack.hpp"
#include "deposit.hpp"
#include "inventory_manager.hpp"
#include "cheststealer.hpp"
#include "gui_animations.hpp"
#include "hand.hpp"
#include "norender.hpp"

namespace onyx {



class AppearanceModule final : public Module {
public:
    AppearanceModule() : Module("appearance", "Appearance", Category::Client) {}
    bool announces() const override { return false; }
    bool setting_visible(std::string_view id) const override {
        if (id == "strength") return setting<BooleanSetting>("blur").value;
        if (id == "glass_strength") return setting<BooleanSetting>("glass").value;


        if (id.starts_with("hud_") && id != "hud_inherit" && id != "hud_rounding"
            && id != "hud_gradient" && setting<BooleanSetting>("hud_inherit").value) return false;
        if (id == "hud_strength") return setting<BooleanSetting>("hud_blur").value;


        if (id == "esp_inherit") return !setting<BooleanSetting>("hud_inherit").value;
        return true;
    }
};

class HudModule final : public Module {
public:
    HudModule(std::string key, std::string label)
        : Module(std::move(key), std::move(label), Category::Visual) {}
    bool setting_visible(std::string_view id) const override {
        return id != "x" && id != "y";
    }
    bool announces() const override { return false; }
};

class TargetHudModule final : public Module {
public:
    TargetHudModule() : Module("targethud", "TargetHUD", Category::Visual) {}
    bool announces() const override { return false; }
    bool setting_visible(std::string_view id) const override {
        if (id == "x" || id == "y") return false;
        if (id == "outcome_by")
            return setting<BooleanSetting>("outcome_label").value || setting<BooleanSetting>("outcome_bar").value;
        return true;
    }
};



class NotificationsModule final : public Module {
public:
    NotificationsModule() : Module("notifications", "Notifications", Category::Visual) {
        settings = {
            {"x", "X", NumberSetting{100, 0, 100, 0.001}},
            {"y", "Y", NumberSetting{100, 0, 100, 0.001}},
            {"duration", "Duration (ms)", NumberSetting{1500, 500, 5000, 50}},
            {"max", "Max shown", NumberSetting{5, 1, 10, 1}},
            {"scaffold_counter", "Scaffold counter", BooleanSetting{true}},
            {"scaffold_bps", "Scaffold speed (BPS)", BooleanSetting{false}},
            {"scaffold_speed_graph", "Speed graph", BooleanSetting{true}},
            {"low_warning", "Low blocks warning", NumberSetting{16, 0, 64, 1}},
            {"bed_progress", "BedBreaker progress", BooleanSetting{true}},
            {"bed_broken", "Bed broken", BooleanSetting{true}}
        };
    }
    bool setting_visible(std::string_view id) const override {
        if (id == "x" || id == "y") return false;
        if (id == "low_warning" || id == "scaffold_bps") return setting<BooleanSetting>("scaffold_counter").value;
        if (id == "scaffold_speed_graph") return setting<BooleanSetting>("scaffold_counter").value && setting<BooleanSetting>("scaffold_bps").value;
        return true;
    }
    bool announces() const override { return false; }
};
inline ModuleManager make_module_manager() {
    ModuleManager manager;
    auto appearance = std::make_unique<AppearanceModule>();
    appearance->settings = {

        {"blur", "Scene blur", BooleanSetting{true}},
        {"strength", "Scene blur strength", NumberSetting{1, 0.25, 4, 0.05}},


        {"glass", "Panel blur", BooleanSetting{true}},
        {"glass_strength", "Panel blur strength", NumberSetting{1, 0.25, 4, 0.05}},



        {"opacity", "Panel opacity", NumberSetting{ui::layout::panel_glass, 0.2, 1, 0.01}},
        {"dim", "Background dim", NumberSetting{0.28, 0, 0.65, 0.01}},

        {"gui_scale", "GUI scale", NumberSetting{1, 0.75, 1.5, 0.05}},
        {"accent", "Accent", ColorSetting{0x30D163, AccentUse::None}},
        {"hud_inherit", "HUD inherit ESP style", BooleanSetting{true}},
        {"hud_blur", "HUD blur", BooleanSetting{true}},
        {"hud_strength", "HUD blur strength", NumberSetting{1, 0.25, 4, 0.05}},
        {"hud_opacity", "HUD opacity", NumberSetting{ui::layout::panel_glass, 0, 1, 0.01}},
        {"hud_primary", "HUD colour", ColorSetting{0xFFFFFF}},
        {"hud_secondary", "HUD secondary", ColorSetting{0x999999}},
        {"hud_background", "HUD blur colour", ColorSetting{0x111112}},
        {"hud_rounding", "HUD rounding", NumberSetting{6, 0, 15, 0.5}},
        {"hud_gradient", "HUD gradient text", BooleanSetting{false}},
        {"esp_inherit", "ESP inherit HUD style", BooleanSetting{false}},

        {"friend_color", "Friend colour", ColorSetting{0x5CFF8A}},
        {"motion", "Motion", SelectSetting{{"Full", "Reduced"}}},
        {"details", "Details", MultiSelectSetting{{"Shadows", "Borders"}, {true, true}}}
    };
    appearance->set_enabled(true);
    manager.add(std::move(appearance));


    struct Hud { const char* id; const char* label; double y; };
    for (const Hud entry : {Hud{"watermark", "Watermark", 0}, Hud{"keybinds", "Keybinds", 10},
                            Hud{"potions", "Potions", 40}}) {
        const bool watermark = std::string_view(entry.id) == "watermark";
        auto hud = std::make_unique<HudModule>(entry.id, entry.label);



        hud->settings = {
            {"x", "X", NumberSetting{0, 0, 100, 0.001}},
            {"y", "Y", NumberSetting{entry.y, 0, 100, 0.001}}
        };
        if (!watermark) {
            hud->settings.push_back({"mode", "Mode", SelectSetting{{"Compact", "Normal"}}});


            hud->settings.push_back({"key_side", "Key position", SelectSetting{{"Left", "Right"}}});
        }
        if (std::string_view(entry.id) == "potions")
            hud->settings.push_back({"hide_empty", "Hide when empty", BooleanSetting{false}});
        hud->set_enabled(true);
        manager.add(std::move(hud));
    }
    auto hud_module = std::make_unique<HudInfoModule>();
    hud_module->set_enabled(true);
    manager.add(std::move(hud_module));
    auto targethud = std::make_unique<TargetHudModule>();
    targethud->settings = {
        {"x", "X", NumberSetting{50, 0, 100, 0.001}},
        {"y", "Y", NumberSetting{65, 0, 100, 0.001}},
        {"fade_time", "Fade time (ms)", NumberSetting{ui::layout::target_fade_seconds * 1000, 0, 1000, 10}},
        {"bold_name", "Bold name", BooleanSetting{false}},

        {"gradient_name", "Gradient name", BooleanSetting{false}},


        {"particles", "Hit particles", BooleanSetting{false}},


        {"outcome_label", "Outcome label", BooleanSetting{true}},
        {"outcome_bar", "Outcome bar", BooleanSetting{false}},



        {"outcome_by", "Outcome by", SelectSetting{{"Health", "Damage rate", "Time to kill"}, 2, true}}
    };
    targethud->set_enabled(true);
    manager.add(std::move(targethud));
    auto notifications = std::make_unique<NotificationsModule>();
    notifications->set_enabled(true);
    manager.add(std::move(notifications));
    manager.add(std::make_unique<ArrayListModule>());
    manager.add(std::make_unique<NoRenderModule>());

    manager.add(std::make_unique<HandModule>());
    manager.add(std::make_unique<KillAuraModule>());
    manager.add(std::make_unique<AimbotModule>());
    manager.add(std::make_unique<BedBreakerModule>());
    manager.add(std::make_unique<HitSoundModule>());
    manager.add(std::make_unique<ParticlesModule>());
    manager.add(std::make_unique<AutoSprintModule>());
    manager.add(std::make_unique<VelocityModule>());
    manager.add(std::make_unique<JumpResetModule>());
    manager.add(std::make_unique<SafeWalkModule>());
    manager.add(std::make_unique<StasisModule>());
    manager.add(std::make_unique<NoSlowModule>());
    manager.add(std::make_unique<FogModule>());
    manager.add(std::make_unique<ShadersModule>());
    manager.add(std::make_unique<ZoomModule>());
    manager.add(std::make_unique<FreeCamModule>());
    manager.add(std::make_unique<FreeLookModule>());
    manager.add(std::make_unique<SkyboxModule>());
    manager.add(std::make_unique<AmbienceModule>());
    manager.add(std::make_unique<ScaffoldModule>());
    manager.add(std::make_unique<NoDelayModule>());
    manager.add(std::make_unique<FastMineModule>());
    manager.add(std::make_unique<NoHungerModule>());
    manager.add(std::make_unique<NoFallModule>());
    manager.add(std::make_unique<BacktrackModule>());
    manager.add(std::make_unique<DepositModule>());
    manager.add(std::make_unique<InventoryManagerModule>());
    manager.add(std::make_unique<ChestStealerModule>());
    manager.add(std::make_unique<BoxesModule>());
    manager.add(std::make_unique<EspModule>());
    manager.add(std::make_unique<ItemEspModule>());
    manager.add(std::make_unique<GlowModule>());
    manager.add(std::make_unique<TargetEspModule>());
    manager.add(std::make_unique<StorageEspModule>());
    manager.add(std::make_unique<BedEspModule>());
    manager.add(std::make_unique<BlockFinderModule>());
    manager.add(std::make_unique<BedPlatesModule>());
    manager.add(std::make_unique<ArrowsModule>());
    manager.add(std::make_unique<TrajectoryModule>());
    manager.add(std::make_unique<JumpCirclesModule>());
    manager.add(std::make_unique<BlockOverlayModule>());
    manager.add(std::make_unique<HypixelGuiModule>());
    manager.add(std::make_unique<GuiAnimationsModule>());
    return manager;
}
}
