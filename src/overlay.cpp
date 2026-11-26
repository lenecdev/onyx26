#include "onyx/api.h"
#include "imgui.h"
#include "imgui_impl_vulkan.h"
#include "imgui_input.hpp"
#include <algorithm>
#include <array>
#include "menu_ui.hpp"
#include "hud_ui.hpp"
#include "boxes_ui.hpp"
#include "block_esp_ui.hpp"
#include "block_overlay_ui.hpp"
#include "bed_plates_ui.hpp"
#include "arrows_ui.hpp"
#include "trajectory_ui.hpp"
#include "jump_circles_ui.hpp"
#include "jump_lens_pass.hpp"
#include "hand_glass_pass.hpp"
#include "arrow_sprites.hpp"
#include "additive_pass.hpp"
#include "esp_ui.hpp"
#include "hypixel_gui/ui.hpp"
#include "config_directory.hpp"
#include "modules/hypixel_gui.hpp"
#include "world_textures.hpp"
#include "cover_texture.hpp"
#include "now_playing/now_playing.hpp"
#include "home_icons.hpp"
#include "home_ui.hpp"
#include "home_background.hpp"
#include "ui/preferences.hpp"
#include "modules/builtin_modules.hpp"
#include "overlay_modules.hpp"
#include "menu_fonts.hpp"
#include "inject_intro.hpp"
#include "intro_backdrop.hpp"
#include "fog_pass.hpp"
#include "shaders_pass.hpp"
#include "shaders_policy.hpp"
#include "weather_pass.hpp"
#include "skybox_pass.hpp"
#include "glow_pass.hpp"
#include "target_esp_pass.hpp"
#include "target_esp/motion.hpp"
#include "client_font_bytes.hpp"
#include "client_bold_font_bytes.hpp"
#include "client_mark_font_bytes.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>

namespace {
struct Overlay {
    std::mutex mutex;
    ImGuiContext* context{};




    ImGuiContext* world{};
    onyx::MenuUi menu;



    float applied_gui_scale = 1;
    onyx::HudUi hud;
    float hud_screen_reveal{};


    onyx::WorldTextures target_textures;
    onyx::WorldTextures inventory_textures;


    onyx::CoverTexture cover;
    onyx::now_playing::Track track;
    ImTextureID cover_id{};
    onyx::HomeUi home;
    onyx::HomeBackground home_background;




    onyx::HomeBackground menu_background;




    onyx::HomeBackgroundClock background_clock;
    bool menu_reported{};
    onyx::HomeIcons icons;

    onyx::ModuleManager modules = onyx::make_module_manager();
    onyx::MenuFonts fonts;
    ImFont* intro_font{};
    onyx::IntroLogo intro_logo;
    onyx::IntroBackdrop backdrop;





    onyx::IntroBackdrop glass_backdrop;


    onyx::IntroBackdrop hud_backdrop;


    onyx::IntroBackdrop account_backdrop;
    onyx::IntroBackdrop inventory_backdrop;
    bool account_blur_reported{};






    onyx::IntroBackdrop world_backdrop;
    onyx::MenuFonts world_fonts;
    onyx::WorldTextures world_textures;




    onyx::hypixel_gui::Ui container_ui;
    onyx::hypixel_gui::Catalog shop_catalog;

    onyx::hypixel_gui::Favourites favourites;





    onyx::EntityFades<onyx::BoxTrail> box_fades;
    onyx::EntityFades<onyx::EspTrail> label_fades, item_fades;
    onyx::EntityFades<onyx::BlockTrail> storage_fades, bed_fades, finder_fades;
    onyx::EntityFades<onyx::BedPlateTrail> bed_plate_fades;

    onyx::block_overlay::Animator block_overlay_motion;


    onyx::ArrowRing arrow_ring;
    onyx::ArrowSprites arrow_sprites;
    onyx::ArrowArt arrow_art;
    bool arrow_art_ready{};

    onyx::JumpTracker jump_tracker;


    onyx::JumpLensPass jump_lens;
    bool jump_lens_failed{};
    onyx::AdditivePass additive, fire, hurt;

    onyx::EspOrder world_order;
    std::chrono::steady_clock::time_point world_clock{};



    float world_seconds{};
    onyx::FogPass fog;
    onyx::ShadersPass shaders;




    struct KeptLight { float x, y, z, red, green, blue, strength; };
    KeptLight swarm_lights[onyx::target_esp::max_blobs]{};
    int swarm_light_count{};
    bool swarm_lights_fresh{};
    double shaders_camera[3]{};
    bool shaders_camera_known{};


    struct BlockLight { onyx::block_overlay::Box box; float red{}, green{}, blue{}, strength{}; };
    BlockLight block_light;
    std::chrono::steady_clock::time_point shaders_clock{};
    bool shaders_timed{};
    onyx::WeatherPass weather;
    onyx::SkyboxPass skybox;
    onyx::GlowPass glow;
    onyx::GlowPass hand_glow;



    onyx::IntroBackdrop hand_backdrop;
    ImTextureID hand_scene{};
    onyx::HandGlassPass hand_glass;
    onyx::TargetEspPass target_esp;



    onyx::target_esp::SwarmMotion swarm_motion;
    std::thread::id owner;
    OnyxVulkanConfig config{};
    VkFormat color_format = VK_FORMAT_UNDEFINED;
    bool flip_y{};
    PFN_vkCmdBeginRenderingKHR begin_rendering{};
    PFN_vkCmdEndRenderingKHR end_rendering{};
    PFN_vkCmdPipelineBarrier barrier{};
};
Overlay& overlay() { static auto* value = new Overlay; return *value; }


onyx::ui::Sprite menu_logo(const Overlay& o, float scale) {
    const auto& image = o.intro_logo.for_menu(scale);
    if (!image.valid()) return {};
    return {ImGui::GetIO().Fonts->TexID, image.uv_min, image.uv_max, onyx::IntroLogo::aspect, true};
}
thread_local std::string error;
thread_local const char* missing_function = nullptr;
int fail(const char* message) { error = message; return 0; }
struct ContextScope {
    ImGuiContext* previous = ImGui::GetCurrentContext();
    explicit ContextScope(ImGuiContext* context) { ImGui::SetCurrentContext(context); }
    ~ContextScope() { ImGui::SetCurrentContext(previous); }
};
struct VulkanFailure { VkResult result; };
void check_vk(VkResult result) {
    if (result < 0) throw VulkanFailure{result};
}
void cleanup(Overlay& o) {
    o.modules.cancel_binding();
    if (o.world) {
        ContextScope scope(o.world);


        o.world_textures.shutdown();
        o.world_backdrop.shutdown();
        o.additive.shutdown();
        o.fire.shutdown();o.hurt.shutdown();
        o.arrow_art = {};
        o.arrow_art_ready = false;
        o.jump_tracker.forget();
        o.jump_lens.shutdown();
        o.jump_lens_failed = false;
        if (ImGui::GetIO().BackendRendererUserData) ImGui_ImplVulkan_Shutdown();
        ImGui::DestroyContext(o.world);
        o.world = nullptr;
    }
    if (!o.context) return;
    o.fog.shutdown();
    o.shaders.shutdown();
    o.weather.shutdown();
    o.skybox.shutdown();
    o.glow.shutdown();
    o.hand_glow.shutdown();
    o.hand_backdrop.shutdown();
    o.hand_scene = {};
    o.hand_glass.shutdown();
    o.target_esp.shutdown();
    o.backdrop.shutdown();
    o.glass_backdrop.shutdown();
    o.hud_backdrop.shutdown();
    o.account_backdrop.shutdown();
    o.inventory_backdrop.shutdown();
    o.account_blur_reported = false;
    o.home_background.shutdown();
    o.menu_background.shutdown();
    o.intro_font = nullptr;
    ContextScope scope(o.context);
    o.target_textures.shutdown();
    o.inventory_textures.shutdown();
    o.cover.shutdown();
    o.cover_id = 0;
    if (ImGui::GetIO().BackendRendererUserData) ImGui_ImplVulkan_Shutdown();
    ImGui::DestroyContext(o.context);
    o.context = nullptr;
    o.owner = {};
    o.config = {};
}
PFN_vkVoidFunction load_function(const char* name, void* data) {
    auto& c = *static_cast<OnyxVulkanConfig*>(data);

    if (auto function = c.get_device_proc_addr(c.device, name)) return function;
    auto function = c.get_instance_proc_addr(c.instance, name);
    if (!function) missing_function = name;
    return function;
}
}

static int init_overlay(const OnyxVulkanConfig* config, VkFormat color_format, bool flip_y) {
    error.clear();
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    if (o.context) return fail("Overlay already initialized; shut down on its render thread first.");
    if (!config || config->struct_size != sizeof(OnyxVulkanConfig)) return fail("Invalid config / ABI size.");
    const auto& c = *config;
    if (!c.instance || !c.physical_device || !c.device || !c.queue ||
        (color_format == VK_FORMAT_UNDEFINED ? !c.render_pass : c.render_pass != VK_NULL_HANDLE) ||
        !c.get_instance_proc_addr || !c.get_device_proc_addr)
        return fail("Missing Vulkan handles or dispatch functions; loader detection alone is insufficient.");
    if (c.api_version < VK_API_VERSION_1_0 || c.min_image_count < 2 || c.image_count < c.min_image_count)
        return fail("Invalid Vulkan version or swapchain image counts.");
    if (c.samples != VK_SAMPLE_COUNT_1_BIT && c.samples != VK_SAMPLE_COUNT_2_BIT &&
        c.samples != VK_SAMPLE_COUNT_4_BIT && c.samples != VK_SAMPLE_COUNT_8_BIT &&
        c.samples != VK_SAMPLE_COUNT_16_BIT && c.samples != VK_SAMPLE_COUNT_32_BIT &&
        c.samples != VK_SAMPLE_COUNT_64_BIT) return fail("Invalid sample count.");
    o.config = c;
    o.color_format = color_format;
    o.flip_y = flip_y;
    if (color_format != VK_FORMAT_UNDEFINED) {
        if (c.api_version < VK_API_VERSION_1_2 || c.samples != VK_SAMPLE_COUNT_1_BIT)
            return fail("Source overlay requires Vulkan 1.2+ and a single-sample color image.");
        o.begin_rendering = reinterpret_cast<PFN_vkCmdBeginRenderingKHR>(c.get_device_proc_addr(c.device, "vkCmdBeginRenderingKHR"));
        o.end_rendering = reinterpret_cast<PFN_vkCmdEndRenderingKHR>(c.get_device_proc_addr(c.device, "vkCmdEndRenderingKHR"));
        o.barrier = reinterpret_cast<PFN_vkCmdPipelineBarrier>(c.get_device_proc_addr(c.device, "vkCmdPipelineBarrier"));
        if (!o.begin_rendering || !o.end_rendering || !o.barrier)
            return fail("Missing VK_KHR_dynamic_rendering dispatch. Extension must be enabled by the host.");
    }
    IMGUI_CHECKVERSION();
    ContextScope context(nullptr);
    o.context = ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().LogFilename = nullptr;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::GetIO().GetClipboardTextFn = [](void*) { return onyx::accounts::clipboard_get(); };
    ImGui::GetIO().SetClipboardTextFn = [](void*, const char* text) { onyx::accounts::clipboard_set(text); };
    o.menu = {};
    o.hud = {};
    o.fonts.init(ImGui::GetIO());
    ImFontConfig title_config{};
    title_config.FontDataOwnedByAtlas = false;
    title_config.OversampleH = title_config.OversampleV = 1;
    static const ImWchar title_ranges[]{0x20, 0x20, 'C', 'C', 'O', 'O', 'e', 'e',
        'i', 'i', 'l', 'l', 'n', 'n', 't', 't', 'x', 'y', 0};


    o.intro_font = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(onyx::client_mark_font_bytes), sizeof(onyx::client_mark_font_bytes),
        512.0f, &title_config, title_ranges);
    if (!o.intro_font) { cleanup(o); return fail("Unable to load injection title font."); }


    o.intro_logo.reserve(*ImGui::GetIO().Fonts);
    o.icons.reserve(*ImGui::GetIO().Fonts);
    o.home.reserve_account_icons(*ImGui::GetIO().Fonts);
    if (!o.home.fill_account_icons(*ImGui::GetIO().Fonts)) {
        cleanup(o); return fail("Unable to pack the Accounts login icon into the font atlas.");
    }
    if (!o.icons.fill(*ImGui::GetIO().Fonts)) {
        cleanup(o); return fail("Unable to pack the home screen's icons into the font atlas.");
    }
    if (!o.intro_logo.fill(*ImGui::GetIO().Fonts)) {
        cleanup(o); return fail("Unable to pack injection logo into the font atlas.");
    }
    ImGui::StyleColorsDark();
    try {
        missing_function = nullptr;
        if (!ImGui_ImplVulkan_LoadFunctions(c.api_version, load_function, &o.config)) {
            cleanup(o);
            error = std::string("Missing Vulkan dispatch function: ") + (missing_function ? missing_function : "unknown");
            return 0;
        }
        ImGui_ImplVulkan_InitInfo info{};
        info.ApiVersion = c.api_version;
        info.Instance = c.instance;
        info.PhysicalDevice = c.physical_device;
        info.Device = c.device;
        info.QueueFamily = c.queue_family;
        info.Queue = c.queue;


        info.DescriptorPoolSize = 256;
        info.RenderPass = c.render_pass;
        info.Subpass = c.subpass;
        info.MinImageCount = c.min_image_count;
        info.ImageCount = c.image_count;
        info.MSAASamples = c.samples;
        info.CheckVkResultFn = check_vk;
        if (color_format != VK_FORMAT_UNDEFINED) {
            info.UseDynamicRendering = true;
            info.PipelineRenderingCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
            info.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
            info.PipelineRenderingCreateInfo.pColorAttachmentFormats = &o.color_format;
        }
        if (!ImGui_ImplVulkan_Init(&info) || !ImGui_ImplVulkan_CreateFontsTexture()) {
            cleanup(o);
            return fail("ImGui Vulkan initialization failed.");
        }



        {
            ContextScope world(nullptr);
            o.world = ImGui::CreateContext();
            ImGui::GetIO().IniFilename = ImGui::GetIO().LogFilename = nullptr;



            o.world_fonts.init(ImGui::GetIO(), false);


            o.arrow_sprites.reserve(*ImGui::GetIO().Fonts);
            o.arrow_art_ready = o.arrow_sprites.fill(*ImGui::GetIO().Fonts, o.arrow_art);
            if (!o.arrow_art_ready)
                std::fprintf(stderr, "[onyx] Arrows artwork could not be packed; the pointers are off.\n");
            ImGui::StyleColorsDark();
            if (!ImGui_ImplVulkan_Init(&info) || !ImGui_ImplVulkan_CreateFontsTexture()) {
                cleanup(o);
                return fail("ImGui Vulkan initialization failed for the world layer.");
            }
        }
        o.additive.init(c, o.color_format);
        o.fire.init(c, o.color_format, true);o.hurt.init(c,o.color_format,false,true);
        o.owner = std::this_thread::get_id();
        return 1;
    } catch (const VulkanFailure& failure) {
        cleanup(o);
        error = "Vulkan initialization failed: " + std::to_string(failure.result);
        return 0;
    }
}

int onyx_overlay_init(const OnyxVulkanConfig* config) {
    return init_overlay(config, VK_FORMAT_UNDEFINED, false);
}
int onyx_overlay_init_dynamic(const OnyxVulkanConfig* config, VkFormat format, int flip_y) {
    if (format == VK_FORMAT_UNDEFINED) return fail("Dynamic rendering requires a color format.");
    return init_overlay(config, format, flip_y != 0);
}



struct AccountCapture {
    Overlay* owner;
    VkCommandBuffer commands;
    VkImage source;
    uint32_t width, height;
    const VkRenderingInfo* rendering;
    onyx::ui::BlurScale blur;
    onyx::IntroBackdrop* target{};
    static void draw(const ImDrawList*, const ImDrawCmd* command) {
        const auto& capture = *static_cast<const AccountCapture*>(command->UserCallbackData);
        auto& o = *capture.owner;
        o.end_rendering(capture.commands);
        (capture.target?*capture.target:o.account_backdrop).record(capture.commands, capture.source, capture.width, capture.height,
                                  capture.blur.spread, 960, capture.blur.levels);


        o.begin_rendering(capture.commands, capture.rendering);
    }
};

static int record_overlay(VkCommandBuffer commands, uint32_t width, uint32_t height,
                          float delta_seconds, const OnyxInput* input,
                          float intro_seconds = onyx::intro_duration, ImTextureID backdrop = 0,
                          ImTextureID glass_backdrop = 0,
                          OnyxHome* home = nullptr, ImTextureID account_backdrop = 0,
                          AccountCapture* account_capture = nullptr, ImTextureID hud_backdrop = 0,
                          ImTextureID inventory_backdrop = 0, AccountCapture* inventory_capture = nullptr) {
    error.clear();
    auto& o = overlay();
    if (!o.context) return fail("Overlay not initialized.");
    if (o.owner != std::this_thread::get_id()) return fail("Overlay called from a different render thread.");
    if (!commands || !width || !height || !std::isfinite(delta_seconds) || delta_seconds <= 0)
        return fail("Invalid command buffer, extent, or delta time.");
    if (input && (!std::isfinite(input->mouse_x) || !std::isfinite(input->mouse_y) ||
                  !std::isfinite(input->wheel_x) || !std::isfinite(input->wheel_y)))
        return fail("Non-finite input coordinates.");
    if (input && (!std::isfinite(input->game_scale) || input->game_scale < 0 || input->game_scale > 64))
        return fail("Invalid Minecraft GUI scale.");
    if (input && (!std::isfinite(input->gui_scale) || input->gui_scale < 0 || input->gui_scale > 64 ||
                  (input->gui_scale > 0 && input->gui_scale < 1) || input->event_count > 256 ||
                  (input->event_count && !input->events))) return fail("Invalid GUI scale or input event queue.");
    ContextScope context(o.context);
    auto& io = ImGui::GetIO();
    const bool home_active = home && home->active;



    OnyxInput scaled_input;
    if (input && input->gui_scale > 0) {
        if (!ImGui::IsAnyItemActive()) o.applied_gui_scale = onyx::ui::preferences(o.modules).gui_scale;
        const float wanted = o.applied_gui_scale;
        const float amount = 1 + (wanted - 1) * std::clamp(o.menu.opacity(), 0.0f, 1.0f);
        if (std::isfinite(amount) && amount != 1) {
            scaled_input = *input;
            scaled_input.gui_scale = std::clamp(input->gui_scale * amount, 1.0f, 8.0f);
            input = &scaled_input;
        }
    }
    onyx::apply_imgui_input(io, width, height, input, &o.modules, home_active);
    o.fonts.select(io, io.DisplayFramebufferScale.x);
    io.DeltaTime = delta_seconds;
    try {
        ImGui_ImplVulkan_NewFrame();
        ImGui::NewFrame();
        const bool menu_visible = !input || input->menu_visible;
        const bool interactive = input && input->input_active;
        const float gui_scale = io.DisplayFramebufferScale.x;










        const float ratio = input && input->display_density > 0 ? input->display_density : 1;
        const float reported = input && input->game_scale > 0 ? input->game_scale : gui_scale;
        const float wanted = std::round(std::max(ratio * 2.0f, reported * 0.5f));


        const float holds = std::min(width / 200.0f, height / 240.0f);
        const float density = std::clamp(std::floor(std::min(wanted, holds)), 1.0f, 4.0f);


        const float home_scale = density / gui_scale;




        auto* background = ImGui::GetBackgroundDrawList();
        const bool intro_active = onyx::intro_frame(intro_seconds).backdrop > 0;
        if (backdrop) onyx::draw_intro_backdrop(background, intro_seconds, backdrop, ImVec2(1, 1), o.flip_y);
        onyx::HomeFrame home_frame{};
        std::array<onyx::ui::Sprite, onyx::HomeIcons::count> button_icons{};
        for (int i = 0; i < onyx::HomeIcons::count; ++i) {
            const auto& art = o.icons.get(i, density);
            if (art.valid()) button_icons[i] = {io.Fonts->TexID, art.uv_min, art.uv_max, 1, true};
        }
        if (!home_active) o.home.leave();
        if (home_active) {
            home_frame = onyx::home_frame(home->seconds, static_cast<onyx::HomeStart>(home->start),
                                          intro_active, onyx::ui::preferences(o.modules).reduced);
            home->covered = home_frame.covered ? 1 : 0;
            if (o.home_background.ready())
                o.home_background.draw(background, commands, width, height,
                    o.background_clock.advance(delta_seconds, onyx::ui::preferences(o.modules).reduced),
                    home_frame.wipe, gui_scale, o.flip_y);


            if (home->open_proxy) o.home.open_proxy();
            home->action = o.home.draw(o.modules, home_frame,
                                       onyx::HomeUi::slot(io.DisplaySize, home_scale), o.intro_font,
                                       interactive && !menu_visible, home_scale, delta_seconds,
                                       background, button_icons.data(), o.home_background.ready(),
                                       {account_backdrop, io.DisplaySize, o.flip_y},
                                       reported * .5f / gui_scale);
        }



        const auto slot = onyx::HomeUi::slot(io.DisplaySize, home_scale);




        onyx::draw_intro_mark(intro_seconds, o.intro_font, o.intro_logo,
                              home_active && home->start == static_cast<int>(onyx::HomeStart::Intro)
                                  ? &slot : nullptr, density);


        const float mark_alpha = home_frame.mark * (1 - o.home.accounts_cover());
        if (home_active && mark_alpha > 0)
            onyx::draw_mark(background, slot, o.intro_font, io.Fonts->TexID,
                            o.intro_logo.for_home(density), mark_alpha, onyx::intro_duration, false);



        if (home_active && account_capture) {
            background->AddCallback(AccountCapture::draw, account_capture);
            background->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
        }


        std::array<ImTextureID,2> inventory_atlases{};
        if(input)for(int i=0;i<2;++i)if(input->inventory_atlas_views[i]) {
            if(!o.inventory_textures.ready())o.inventory_textures.init(o.config);
            inventory_atlases[i]=o.inventory_textures.bind(i,(VkImageView)input->inventory_atlas_views[i]);
        }
        o.inventory_textures.advance();
        o.menu.inventory_atlases=inventory_atlases;
        o.menu.inventory_blur=inventory_backdrop;
        o.menu.inventory_capture=inventory_capture?AccountCapture::draw:nullptr;
        o.menu.inventory_capture_data=inventory_capture;
        o.menu.draw(o.modules, menu_visible, interactive, delta_seconds, backdrop, glass_backdrop,
                    o.flip_y, o.fonts.heading(gui_scale), menu_logo(o, gui_scale),
                    home_active && onyx::HomeUi::opaque(home_frame));
        const auto& hud_logo = o.intro_logo.for_hud(gui_scale);
        ImTextureID portrait = 0;
        auto* target_module = o.modules.find("targethud");
        if (target_module && input && input->hud_present && o.hud_screen_reveal>0 && !home_active && !intro_active
            && o.hud.target_visible(o.modules, &input->hud_target) && input->hud_target.texture_view) {
            try {
                if (!o.target_textures.ready()) o.target_textures.init(o.config);
                portrait = o.target_textures.bind(0, (VkImageView)input->hud_target.texture_view);
            } catch (const std::exception& failure) {
                std::fprintf(stderr, "[onyx] TargetHUD disabled: %s\n", failure.what());
                target_module->set_enabled(false);
            } catch (const VulkanFailure& failure) {
                std::fprintf(stderr, "[onyx] TargetHUD disabled: Vulkan %d\n", int(failure.result));
                target_module->set_enabled(false);
            }
        }


        ImTextureID effect_atlas = 0;
        auto* potions_module = o.modules.find("potions");
        if (potions_module && potions_module->enabled() && input && input->hud_present && o.hud_screen_reveal>0
            && !home_active && !intro_active && input->effect_atlas_view) {
            try {
                if (!o.target_textures.ready()) o.target_textures.init(o.config);
                effect_atlas = o.target_textures.bind(1, (VkImageView)input->effect_atlas_view);
            } catch (const std::exception& failure) {
                std::fprintf(stderr, "[onyx] Potions disabled: %s\n", failure.what());
                potions_module->set_enabled(false);
            } catch (const VulkanFailure& failure) {
                std::fprintf(stderr, "[onyx] Potions disabled: Vulkan %d\n", int(failure.result));
                potions_module->set_enabled(false);
            }
        }


        onyx::HudUi::ScaffoldRun scaffold_run{};
        if (input && input->hud_present && o.hud_screen_reveal>0 && !home_active && !intro_active && input->scaffold_serial) {
            scaffold_run = {input->scaffold_serial, input->scaffold_blocks, input->scaffold_icon, 0, input->scaffold_bps};
            if (input->scaffold_icon.valid && input->scaffold_atlas_view) {

                static bool reported = false;
                try {
                    if (!o.target_textures.ready()) o.target_textures.init(o.config);
                    scaffold_run.atlas = o.target_textures.bind(2, (VkImageView)input->scaffold_atlas_view);
                } catch (const std::exception& failure) {
                    if (!std::exchange(reported, true))
                        std::fprintf(stderr, "[onyx] Scaffold block icon unavailable: %s\n", failure.what());
                } catch (const VulkanFailure& failure) {
                    if (!std::exchange(reported, true))
                        std::fprintf(stderr, "[onyx] Scaffold block icon unavailable: Vulkan %d\n", int(failure.result));
                }
            }
        }
        onyx::HudUi::BedRun bed_run{};
        if (input) bed_run = {input->bedbreaker_serial, input->bedbreaker_broken,
                              input->bedbreaker_mining != 0, input->bedbreaker_progress};

        o.target_textures.advance();







        o.hud.draw(o.modules, input && input->hud_present && o.hud_screen_reveal > 0 && !home_active && !intro_active,
                   input && input->hud_present,
                   o.hud_screen_reveal * (1 - o.menu.opacity()),
                   {hud_backdrop, io.DisplaySize, o.flip_y},
                   o.fonts.hud_headings[onyx::MenuFonts::index(gui_scale)],
                   {io.Fonts->TexID, hud_logo.uv_min, hud_logo.uv_max,
                    onyx::IntroLogo::aspect, hud_logo.valid()},
                   input && input->hud_chat_input ? input : nullptr,
                   input ? &input->hud_target : nullptr, portrait,
                   o.fonts.hud_keys[onyx::MenuFonts::index(gui_scale)],
                   effect_atlas, input ? input->effects : nullptr, input ? input->effect_count : 0,
                   scaffold_run, bed_run,
                   {input && input->hud_info.valid ? &input->hud_info : nullptr, &o.track, o.cover_id});


        if (auto* hand = dynamic_cast<onyx::HandModule*>(o.modules.find("hand"))) {
            const bool chat = input && input->hud_chat_input && !home_active && !intro_active;
            hand->chat_frame({chat, chat ? input->mouse_x : 0, chat ? input->mouse_y : 0,
                              chat && input->mouse_left != 0},
                             delta_seconds, {static_cast<float>(width), static_cast<float>(height)},
                             onyx::ui::preferences(o.modules).reduced,
                             !o.hud.chat_dragging());
        }
        ImGui::Render();
        ImDrawData* draw = ImGui::GetDrawData();



        const auto scale = draw->FramebufferScale;
        for (ImDrawList* list : draw->CmdLists) for (ImDrawCmd& command : list->CmdBuffer) {
            command.ClipRect.x = std::ceil(command.ClipRect.x * scale.x) / scale.x;
            command.ClipRect.y = std::ceil(command.ClipRect.y * scale.y) / scale.y;
            command.ClipRect.z = std::max(command.ClipRect.x, std::floor(command.ClipRect.z * scale.x) / scale.x);
            command.ClipRect.w = std::max(command.ClipRect.y, std::floor(command.ClipRect.w * scale.y) / scale.y);
        }
        if (o.flip_y) {


            const float bottom = draw->DisplayPos.y * 2.0f + draw->DisplaySize.y;
            for (ImDrawList* list : draw->CmdLists) {
                for (ImDrawVert& vertex : list->VtxBuffer) vertex.pos.y = bottom - vertex.pos.y;
                for (ImDrawCmd& command : list->CmdBuffer) {
                    const float top = command.ClipRect.y;
                    command.ClipRect.y = bottom - command.ClipRect.w;
                    command.ClipRect.w = bottom - top;
                }
            }
        }
        ImGui_ImplVulkan_RenderDrawData(draw, commands);
        return 1;
    } catch (const VulkanFailure& failure) {
        error = "Vulkan recording failed: " + std::to_string(failure.result);
        return 0;
    }
}

int onyx_overlay_record_target_esp(VkCommandBuffer commands, VkImageView color_view,
                                   uint32_t width, uint32_t height, const OnyxTargetEsp* esp) {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    error.clear();


    if (!o.context || o.color_format == VK_FORMAT_UNDEFINED) return 0;
    if (o.owner != std::this_thread::get_id())
        return fail("Target ESP pass must run on the render thread.");
    if (!commands || !color_view || !width || !height) return fail("Invalid Target ESP arguments.");
    if (!esp || esp->struct_size != sizeof(OnyxTargetEsp)) return fail("Invalid Target ESP record / ABI size.");

    struct DropDepth {
        onyx::TargetEspPass& pass;
        ~DropDepth() { pass.drop_depth(); }
    } drop_depth{o.target_esp};
    onyx::boxes::Matrix matrix;
    for (int i = 0; i < 16; ++i) {



        if (!std::isfinite(esp->view_projection[i])) return fail("Target ESP matrix is not finite.");
        matrix.m[i] = esp->view_projection[i];
    }
    const bool valid = esp->valid != 0 && std::isfinite(esp->x) && std::isfinite(esp->y)
        && std::isfinite(esp->z) && std::isfinite(esp->width) && std::isfinite(esp->height);
    onyx::target_esp::ModelProfile shape;
    static_assert(onyx::target_esp::profile_bands == sizeof(esp->model_reach) / sizeof(float));
    shape.bottom = esp->model_bottom;
    shape.top = esp->model_top;
    for (int i = 0; i < onyx::target_esp::profile_bands; ++i) shape.reach[i] = esp->model_reach[i];

    if (!shape.valid()) shape = {};
    const auto incoming = onyx::target_esp::target_from_feet({esp->x, esp->y, esp->z},
                                                            esp->width, esp->height, shape);


    const auto step = o.swarm_motion.tick(valid, esp->entity_id, incoming, esp->speed);

    o.swarm_light_count = 0;
    o.swarm_lights_fresh = true;
    const float visibility = std::isfinite(esp->visibility) ? std::clamp(esp->visibility, 0.0f, 1.0f) : 0;
    if (!step.draws || !(visibility > 0)) return 1;
    onyx::target_esp::SwarmSettings settings{};
    settings.blob_size = esp->size;
    settings.tail_length = esp->tail;
    settings.glow = esp->glow;
    settings.orbit_scale = esp->orbit;
    settings.red = esp->red; settings.green = esp->green; settings.blue = esp->blue;
    settings.fade = step.fade * visibility;
    auto swarm = onyx::target_esp::swarm(matrix, o.swarm_motion.target,
                                        {static_cast<float>(width), static_cast<float>(height)},
                                        o.swarm_motion.seconds, settings);
    for (int i = 0; i < std::clamp(swarm.head_count, 0, int(std::size(swarm.heads))); ++i) {
        const auto& head = swarm.heads[i];
        o.swarm_lights[o.swarm_light_count++] = {head.x, head.y, head.z, settings.red, settings.green,
                                                 settings.blue, settings.fade * settings.glow};
    }
    if (swarm.count <= 0) return 1;







    swarm.count = std::clamp(swarm.count, 0, int(std::size(swarm.blobs)));
    for (int i = 1; i < swarm.count; ++i) {
        const auto blob = swarm.blobs[i];
        int j = i;
        while (j > 0 && swarm.blobs[j - 1].distance < blob.distance) {
            swarm.blobs[j] = swarm.blobs[j - 1];
            --j;
        }
        swarm.blobs[j] = blob;
    }




    if (o.flip_y) {
        const float bottom = static_cast<float>(height);
        for (int i = 0; i < swarm.count; ++i) {
            auto& blob = swarm.blobs[i];
            blob.head.y = bottom - blob.head.y;
            blob.bend.y = bottom - blob.bend.y;
            blob.tip.y = bottom - blob.tip.y;
            const float top = blob.quad_min.y;
            blob.quad_min.y = bottom - blob.quad_max.y;
            blob.quad_max.y = bottom - top;
        }
    }

    ContextScope context(o.context);
    try {
        if (!o.target_esp.ready()) o.target_esp.init(o.config, o.color_format);
        o.target_esp.record(commands, color_view, width, height, swarm);
        return 1;
    } catch (const std::exception& exception) {


        if (!o.target_esp.ready()) o.target_esp.shutdown();
        error = exception.what();
        return 0;
    } catch (const VulkanFailure& failure) {
        if (!o.target_esp.ready()) o.target_esp.shutdown();
        error = "Target ESP pass failed: " + std::to_string(failure.result);
        return 0;
    }
}

int onyx_overlay_record_target_depth(VkCommandBuffer commands, VkImage depth, uint32_t format,
                                     uint32_t width, uint32_t height, float m22, float m32) {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    error.clear();
    if (!o.context || o.color_format == VK_FORMAT_UNDEFINED) return 0;
    if (o.owner != std::this_thread::get_id())
        return fail("Target ESP depth copy must run on the render thread.");
    if (!commands || !depth || !format || !width || !height)
        return fail("Invalid Target ESP depth arguments.");


    if (!std::isfinite(m22) || !std::isfinite(m32) || m32 == 0)
        return fail("Target ESP depth needs a perspective projection.");
    ContextScope context(o.context);
    try {
        if (!o.target_esp.ready()) o.target_esp.init(o.config, o.color_format);
        o.target_esp.snapshot(commands, depth, static_cast<VkFormat>(format), width, height, m22, m32);
        return 1;
    } catch (const std::exception& exception) {
        if (!o.target_esp.ready()) o.target_esp.shutdown();
        error = exception.what();
        return 0;
    } catch (const VulkanFailure& failure) {
        if (!o.target_esp.ready()) o.target_esp.shutdown();
        error = "Target ESP depth copy failed: " + std::to_string(failure.result);
        return 0;
    }
}

int onyx_overlay_record_fog(VkCommandBuffer commands, VkImage color, VkImageView color_view,
                            VkImage depth, VkImageView depth_view, uint32_t width, uint32_t height,
                            const OnyxFog* fog) {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    error.clear();



    if (!o.context || o.color_format == VK_FORMAT_UNDEFINED) return 0;
    if (o.owner != std::this_thread::get_id()) return fail("Fog pass must run on the render thread.");
    if (!commands || !color || !color_view || !depth_view || !width || !height) return fail("Invalid fog pass arguments.");
    if (!fog || fog->struct_size != sizeof(OnyxFog)) return fail("Invalid fog record / ABI size.");
    onyx::FogSnapshot settings{};
    settings.enabled = true;
    settings.mode = static_cast<int>(onyx::FogMode::Blur);
    settings.blur_distance = fog->distance;
    settings.blur_fade = fog->fade;
    settings.blur_strength = fog->strength;
    settings.tint_red = fog->red;
    settings.tint_green = fog->green;
    settings.tint_blue = fog->blue;
    settings.tint_alpha = fog->opacity;



    settings.disable_on_zoom = true;
    settings.zoom = 1 - fog->visibility;
    if (!(fog->visibility > 0)) return fail("Fog blur has nothing to draw at zero visibility.");
    const auto pass = onyx::fog_blur_pass(settings, fog->m22, fog->m32);

    if (!pass.valid()) return fail("Fog blur needs a perspective projection with a usable depth range.");
    ContextScope context(o.context);
    try {
        if (!o.fog.ready()) o.fog.init(o.config, o.color_format);
        o.fog.record(commands, color, color_view, depth_view, width, height, pass, depth);
        return 1;
    } catch (const std::exception& exception) {



        if (!o.fog.ready()) o.fog.shutdown();
        error = exception.what();
        return 0;
    } catch (const VulkanFailure& failure) {
        if (!o.fog.ready()) o.fog.shutdown();
        error = "Fog pass failed: " + std::to_string(failure.result);
        return 0;
    }
}

int onyx_overlay_record_shaders(VkCommandBuffer commands, VkImage color, VkImageView color_view,
                                VkImageView depth_view, uint32_t width, uint32_t height,
                                const OnyxShaders* shaders) {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    error.clear();

    if (!o.context || o.color_format == VK_FORMAT_UNDEFINED) return 0;
    if (o.owner != std::this_thread::get_id()) return fail("Shaders pass must run on the render thread.");
    if (!commands || !color || !color_view || !depth_view || !width || !height)
        return fail("Invalid shaders pass arguments.");
    if (!shaders || shaders->struct_size != sizeof(OnyxShaders)) return fail("Invalid shaders record / ABI size.");
    if (!(shaders->visibility > 0)) return fail("Shaders have nothing to draw at zero visibility.");

    if (!std::isfinite(shaders->m22) || !std::isfinite(shaders->m32) || shaders->m32 == 0 ||
        !std::isfinite(shaders->m00) || !std::isfinite(shaders->m11) || shaders->m00 == 0 || shaders->m11 == 0)
        return fail("Shaders need a perspective projection.");
    const auto& v = *shaders;
    const onyx::ShadersPass::Constants constants{
        {v.m00, v.m11, v.m22, v.m32},
        {v.sun_u, v.sun_v, v.rays, v.daylight},
        {v.sun_red, v.sun_green, v.sun_blue, v.warmth},
        {v.fog_red, v.fog_green, v.fog_blue, v.haze},
        {v.occlusion, v.bloom, v.exposure, v.saturation},
        {v.contrast, v.vignette, std::min(v.visibility, 1.0f), static_cast<float>(v.preset)},
        {1.0f / static_cast<float>(width), 1.0f / static_cast<float>(height),
         static_cast<float>(width) / static_cast<float>(height), v.submerged}};


    std::vector<OnyxShaderLight> lights;
    if (v.lights && v.light_count)
        lights.assign(v.lights, v.lights + std::min<uint32_t>(v.light_count, onyx::shaders_max_lights));
    const auto room = [&] { return lights.size() < static_cast<size_t>(onyx::shaders_max_lights); };
    const bool camera_ok = std::isfinite(v.camera[0]) && std::isfinite(v.camera[1]) && std::isfinite(v.camera[2]);
    if (v.target_intensity > 0 && o.swarm_lights_fresh && o.shaders_camera_known && camera_ok) {

        const float step[3]{static_cast<float>(o.shaders_camera[0] - v.camera[0]),
                            static_cast<float>(o.shaders_camera[1] - v.camera[1]),
                            static_cast<float>(o.shaders_camera[2] - v.camera[2])};
        for (int i = 0; i < o.swarm_light_count && room(); ++i) {
            const auto& kept = o.swarm_lights[i];
            if (!(kept.strength > 0)) continue;
            lights.push_back({kept.x + step[0], kept.y + step[1], kept.z + step[2], v.target_radius,
                              kept.red, kept.green, kept.blue, v.target_intensity * kept.strength, 0, 0, 0, 0, 0, 0});
        }
    }
    o.swarm_lights_fresh = false;
    if (camera_ok) {
        for (int i = 0; i < 3; ++i) o.shaders_camera[i] = v.camera[i];
        o.shaders_camera_known = true;
    }
    if (v.jump_intensity > 0 && camera_ok && v.jump_lifetime > 0 && v.jump_ring > 0) {
        for (const auto& circle : o.jump_tracker.circles()) {
            if (!room()) break;
            const float age = std::clamp(circle.age / v.jump_lifetime, 0.0f, 1.0f);
            const float left = 1 - age;



            const float rising = std::clamp(circle.age / 0.18f, 0.0f, 1.0f);
            const float arrival = rising * rising * (3 - 2 * rising);
            lights.push_back({static_cast<float>(circle.x - v.camera[0]),
                              static_cast<float>(circle.y - v.camera[1]) + 0.15f,
                              static_cast<float>(circle.z - v.camera[2]),
                              v.jump_radius,
                              v.jump_red, v.jump_green, v.jump_blue,
                              v.jump_intensity * arrival * left * std::sqrt(left),
                              onyx::jump_circle_radius(v.jump_ring, age), 0, 0, 0, 0, 0});
        }
    }
    const auto now = std::chrono::steady_clock::now();
    const float delta = o.shaders_timed
        ? std::clamp(std::chrono::duration<float>(now - o.shaders_clock).count(), 0.0f, 0.25f) : 0.0f;
    o.shaders_clock = now;
    o.shaders_timed = true;
    if (v.block_intensity > 0 && camera_ok) {


        onyx::block_overlay::Layer layers[2]{};
        int count = 0;
        float red = 1, green = 1, blue = 1;
        if (auto* module = dynamic_cast<onyx::BlockOverlayModule*>(o.modules.find("blockoverlay"))) {
            const auto config = module->snapshot(onyx::ui::preferences(o.modules).accent);
            red = static_cast<float>((config.rgb >> 16) & 0xFFu) / 255.0f;
            green = static_cast<float>((config.rgb >> 8) & 0xFFu) / 255.0f;
            blue = static_cast<float>(config.rgb & 0xFFu) / 255.0f;
            if (config.active()) {
                count = o.block_overlay_motion.layers(config, layers);
                for (int i = 0; i < count; ++i) layers[i].alpha *= config.fade;
            }
        }
        const auto box_light = [&](const onyx::block_overlay::Box& box, float strength) {
            if (!room() || !(strength > 0)) return;
            lights.push_back({static_cast<float>(box.centre(0) - v.camera[0]),
                              static_cast<float>(box.centre(1) - v.camera[1]),
                              static_cast<float>(box.centre(2) - v.camera[2]),
                              v.block_radius, red, green, blue, v.block_intensity * strength, 0, 0, 0,
                              static_cast<float>(box.size(0) * 0.5), static_cast<float>(box.size(1) * 0.5),
                              static_cast<float>(box.size(2) * 0.5)});
        };
        if (count > 0) {
            for (int i = 0; i < count; ++i) box_light(layers[i].box, layers[i].alpha);
            o.block_light = {layers[count - 1].box, red, green, blue, layers[count - 1].alpha};
        } else if (o.block_light.strength > 0) {
            o.block_light.strength = std::max(0.0f, o.block_light.strength - delta / 0.25f);
            box_light(o.block_light.box, o.block_light.strength);
        }
    } else {
        o.block_light.strength = 0;
    }
    std::array<float, 16> matrix{};
    for (int i = 0; i < 16; ++i) matrix[i] = v.view_projection[i];
    float inverse[16]{};


    if (!onyx::weather::invert(matrix, inverse)) lights.clear();
    ContextScope context(o.context);
    try {
        if (!o.shaders.ready()) o.shaders.init(o.config, o.color_format);
        o.shaders.record(commands, color, color_view, depth_view, width, height, constants,
                         inverse, v.grade != 0, v.light_tint, lights.data(), static_cast<uint32_t>(lights.size()));
        return 1;
    } catch (const std::exception& exception) {


        if (!o.shaders.ready()) o.shaders.shutdown();
        error = exception.what();
        return 0;
    } catch (const VulkanFailure& failure) {
        if (!o.shaders.ready()) o.shaders.shutdown();
        error = "Shaders pass failed: " + std::to_string(failure.result);
        return 0;
    }
}

int onyx_overlay_record_weather(VkCommandBuffer commands, VkImage color, VkImageView color_view,
                                VkImageView depth_view, uint32_t width, uint32_t height,
                                const OnyxWeather* weather) {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    error.clear();

    if (!o.context || o.color_format == VK_FORMAT_UNDEFINED) return 0;
    if (o.owner != std::this_thread::get_id()) return fail("Weather pass must run on the render thread.");
    if (!commands || !color || !color_view || !depth_view || !width || !height)
        return fail("Invalid weather pass arguments.");
    if (!weather || weather->struct_size != sizeof(OnyxWeather)) return fail("Invalid weather record / ABI size.");
    if (weather->stage != 0 && weather->stage != 1) return fail("Invalid weather stage.");
    const float m22 = weather->frame.depth[0], m32 = weather->frame.depth[1];
    if (!std::isfinite(m22) || !std::isfinite(m32) || m32 == 0)
        return fail("Weather needs a perspective projection.");
    ContextScope context(o.context);
    try {
        if (!o.weather.ready()) o.weather.init(o.config, o.color_format);
        o.weather.record(commands, color, color_view, depth_view, width, height, *weather);
        return 1;
    } catch (const std::exception& exception) {

        if (!o.weather.ready()) o.weather.shutdown();
        error = exception.what();
        return 0;
    } catch (const VulkanFailure& failure) {
        if (!o.weather.ready()) o.weather.shutdown();
        error = "Weather pass failed: " + std::to_string(failure.result);
        return 0;
    }
}

int onyx_overlay_record_skybox(VkCommandBuffer commands, VkImageView color_view,
                               uint32_t width, uint32_t height, const OnyxSkybox* sky) {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    error.clear();



    if (!o.context || o.color_format == VK_FORMAT_UNDEFINED) return 0;
    if (o.owner != std::this_thread::get_id()) return fail("Skybox pass must run on the render thread.");
    if (!commands || !color_view || !width || !height) return fail("Invalid skybox pass arguments.");
    if (!sky || sky->struct_size != sizeof(OnyxSkybox)) return fail("Invalid skybox record / ABI size.");
    onyx::SkyboxFrame frame{};
    for (int i = 0; i < 16; ++i) frame.inverse[i] = sky->inverse[i];
    frame.phase = sky->phase;
    frame.sky_red = sky->sky_red;
    frame.sky_green = sky->sky_green;
    frame.sky_blue = sky->sky_blue;
    frame.red = sky->red;
    frame.green = sky->green;
    frame.blue = sky->blue;
    frame.brightness = sky->brightness;
    frame.coverage = sky->coverage;
    frame.style = sky->style;
    frame.detail = sky->detail;
    frame.divisor = sky->divisor;




    if (!frame.valid()) return fail("Skybox needs an invertible view projection and a sane pass size.");
    ContextScope context(o.context);
    try {
        if (!o.skybox.ready()) o.skybox.init(o.config, o.color_format);
        o.skybox.record(commands, color_view, width, height, frame);
        return 1;
    } catch (const std::exception& exception) {



        if (!o.skybox.ready()) o.skybox.shutdown();
        error = exception.what();
        return 0;
    } catch (const VulkanFailure& failure) {
        if (!o.skybox.ready()) o.skybox.shutdown();
        error = "Skybox pass failed: " + std::to_string(failure.result);
        return 0;
    }
}

static int record_glow_pass(onyx::GlowPass Overlay::* which, VkCommandBuffer commands,
                            VkImageView outline_view, VkImageView color_view, uint32_t width,
                            uint32_t height, const OnyxGlow* glow, float edge) {
    auto& o = overlay();
    auto& pass = o.*which;
    std::lock_guard lock(o.mutex);
    error.clear();






    if (!o.context || o.color_format == VK_FORMAT_UNDEFINED) return 0;
    if (o.owner != std::this_thread::get_id()) return fail("Glow pass must run on the render thread.");
    if (!commands || !outline_view || !color_view || !width || !height)
        return fail("Invalid glow pass arguments.");
    if (!glow || glow->struct_size != sizeof(OnyxGlow)) return fail("Invalid glow record / ABI size.");
    if (glow->mode != onyx::GlowPass::outline_mode && glow->mode != onyx::GlowPass::fill_mode
        && glow->mode != onyx::GlowPass::flare_mode)
        return fail("Unknown glow mode.");
    if (!(glow->intensity > 0)) return fail("Glow has nothing to show at zero intensity.");
    if (glow->mode != onyx::GlowPass::fill_mode &&
        (!std::isfinite(glow->radius) || glow->radius < 1 || glow->radius > 64))
        return fail("Glow radius is outside what the blur can reach.");
    if (!std::isfinite(glow->time)) return fail("Glow animation clock is not a number.");
    ContextScope context(o.context);
    try {
        if (!pass.ready()) pass.init(o.config, o.color_format);
        pass.record(commands, outline_view, color_view, width, height, *glow, edge);
        return 1;
    } catch (const std::exception& exception) {



        if (!pass.ready()) pass.shutdown();
        error = exception.what();
        return 0;
    } catch (const VulkanFailure& failure) {
        if (!pass.ready()) pass.shutdown();
        error = "Glow pass failed: " + std::to_string(failure.result);
        return 0;
    }
}

int onyx_overlay_record_glow(VkCommandBuffer commands, VkImageView outline_view,
                             VkImageView color_view, uint32_t width, uint32_t height,
                             const OnyxGlow* glow) {
    return record_glow_pass(&Overlay::glow, commands, outline_view, color_view, width, height, glow, 1);
}

int onyx_overlay_record_hand_outline(VkCommandBuffer commands, VkImageView mask_view,
                                     VkImageView color_view, uint32_t width, uint32_t height,
                                     const OnyxGlow* glow, float edge) {
    if (!std::isfinite(edge)) return fail("Hand outline edge is not a number.");
    return record_glow_pass(&Overlay::hand_glow, commands, mask_view, color_view, width, height, glow, edge);
}

int onyx_overlay_record_hand_glass(VkCommandBuffer commands, VkImageView mask_view, VkImageView depth_view,
                                   VkImage color, VkImageView color_view, uint32_t width, uint32_t height,
                                   const OnyxHandGlass* glass) {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    error.clear();


    const auto scene = (VkDescriptorSet)o.hand_scene;
    o.hand_scene = {};
    if (!o.context || o.color_format == VK_FORMAT_UNDEFINED) return 0;
    if (o.owner != std::this_thread::get_id()) return fail("Hand glass must run on the render thread.");
    if (!commands || !mask_view || !depth_view || !color || !color_view || !width || !height)
        return fail("Invalid hand glass arguments.");
    if (!glass || glass->struct_size != sizeof(OnyxHandGlass)) return fail("Invalid hand glass record / ABI size.");
    for (const float* block : {glass->hand, glass->frame, glass->up, glass->sun, glass->zenith, glass->horizon,
                               glass->tint})
        for (int i = 0; i < 4; ++i)
            if (!std::isfinite(block[i])) return fail("Hand glass record holds a value that is not a number.");
    if (!(glass->hand[0] > 0) || !(glass->hand[1] > 0) || !(glass->hand[3] > 0))
        return fail("Hand glass projection is degenerate.");
    if (!scene) return 0;
    ContextScope context(o.context);
    try {
        if (!o.hand_glass.ready()) o.hand_glass.init(o.config, o.color_format);
        o.hand_glass.record(commands, mask_view, depth_view, color, color_view, width, height, scene, *glass);
        return 1;
    } catch (const std::exception& exception) {
        if (!o.hand_glass.ready()) o.hand_glass.shutdown();
        error = exception.what();
        return 0;
    } catch (const VulkanFailure& failure) {
        if (!o.hand_glass.ready()) o.hand_glass.shutdown();
        error = "Hand glass failed: " + std::to_string(failure.result);
        return 0;
    }
}

int onyx_overlay_record_hand_scene(VkCommandBuffer commands, VkImage color, uint32_t width,
                                   uint32_t height, float frost) {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    error.clear();
    o.hand_scene = {};

    if (!o.context || o.color_format == VK_FORMAT_UNDEFINED) return 0;
    if (o.owner != std::this_thread::get_id()) return fail("Glass scene must run on the render thread.");
    if (!commands || !color || !width || !height) return fail("Invalid glass scene arguments.");
    if (!std::isfinite(frost)) return fail("Glass frost is not a number.");
    ContextScope context(o.context);
    try {
        if (!o.hand_backdrop.ready()) o.hand_backdrop.init(o.config, o.color_format);

        const auto blur = onyx::ui::blur_scale(0.5f + 5.5f * std::clamp(frost, 0.0f, 1.0f));
        o.hand_scene = o.hand_backdrop.record(commands, color, width, height, blur.spread, 960, blur.levels);
        return o.hand_scene ? 1 : 0;
    } catch (const std::exception& exception) {
        if (!o.hand_backdrop.ready()) o.hand_backdrop.shutdown();
        error = exception.what();
        return 0;
    } catch (const VulkanFailure& failure) {
        if (!o.hand_backdrop.ready()) o.hand_backdrop.shutdown();
        error = "Glass scene failed: " + std::to_string(failure.result);
        return 0;
    }
}

int onyx_overlay_record_world_image(VkCommandBuffer commands, VkImage color, VkImageView view,
                                    uint32_t width, uint32_t height, float gui_scale,
                                    const OnyxWorld* world, const OnyxEspWorld* esp,
                                    const OnyxBlockWorld* blocks,
                                    const OnyxBedPlates* bed_plates, const OnyxArrows* arrows,
                                    const OnyxBlockOverlay* block_overlay,
                                    const OnyxJumpCircles* jump_circles,
                                    const OnyxTrajectory* trajectory,
                                    OnyxItemIcons* icons, int* menu_background,
                                    OnyxContainerFrame* container) {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    error.clear();
    if (!o.context || !o.world || o.color_format == VK_FORMAT_UNDEFINED)
        return fail("World overlay not initialized.");
    if (o.owner != std::this_thread::get_id()) return fail("World recording must run on the render thread.");
    if (!commands || !view || !width || !height) return fail("Invalid world recording arguments.");
    if (world && world->struct_size != sizeof(OnyxWorld)) return fail("Invalid world record.");
    if (esp && esp->struct_size != sizeof(OnyxEspWorld)) return fail("Invalid ESP record.");
    if (blocks && blocks->struct_size != sizeof(OnyxBlockWorld)) return fail("Invalid block record.");
    if (bed_plates && bed_plates->struct_size != sizeof(OnyxBedPlates)) return fail("Invalid bed plate record.");
    if (trajectory && trajectory->struct_size != sizeof(OnyxTrajectory)) return fail("Invalid trajectory record.");
    if (arrows && arrows->struct_size != sizeof(OnyxArrows)) return fail("Invalid arrows record.");
    if (block_overlay && block_overlay->struct_size != sizeof(OnyxBlockOverlay))
        return fail("Invalid block overlay record.");
    if (jump_circles && jump_circles->struct_size != sizeof(OnyxJumpCircles))
        return fail("Invalid jump circles record.");
    if (!std::isfinite(gui_scale) || gui_scale < 1 || gui_scale > 64) return fail("Invalid GUI scale.");






    if (icons) { icons->struct_size = sizeof(OnyxItemIcons); icons->count = 0; }


    const bool wants_menu = menu_background && *menu_background;
    if (menu_background) *menu_background = 0;
    const onyx::ui::Preferences prefs = onyx::ui::preferences(o.modules);
    const unsigned accent = prefs.accent;
    auto* boxes = dynamic_cast<onyx::BoxesModule*>(o.modules.find("boxes"));
    auto* esp_module = dynamic_cast<onyx::EspModule*>(o.modules.find("esp"));
    auto* item_module = dynamic_cast<onyx::ItemEspModule*>(o.modules.find("itemesp"));
    onyx::BoxesSnapshot config{};
    onyx::EspSnapshot labels{}, items{};


    if (boxes && world && world->valid) config = boxes->snapshot(accent);
    if (esp_module && esp && esp->valid)
        labels = esp_module->snapshot(accent,
            {prefs.esp_inherit, prefs.hud_background, prefs.hud_opacity});
    if (item_module && esp && esp->valid) items = item_module->snapshot(accent);
    auto* storage_module = dynamic_cast<onyx::StorageEspModule*>(o.modules.find("storageesp"));
    auto* bed_module = dynamic_cast<onyx::BedEspModule*>(o.modules.find("bedesp"));
    auto* finder_module = dynamic_cast<onyx::BlockFinderModule*>(o.modules.find("blockesp"));
    onyx::BlockEspSnapshot storage{}, beds{}, found{};
    if (storage_module && blocks && blocks->valid) storage = storage_module->snapshot(accent);
    if (bed_module && blocks && blocks->valid) beds = bed_module->snapshot(accent);
    if (finder_module && blocks && blocks->valid) found = finder_module->snapshot(accent);
    const bool drawing_storage = storage.active(), drawing_beds = beds.active(), drawing_found = found.active();
    auto* plates_module = dynamic_cast<onyx::BedPlatesModule*>(o.modules.find("bedplates"));
    auto* arrows_module = dynamic_cast<onyx::ArrowsModule*>(o.modules.find("arrows"));
    onyx::BedPlatesSnapshot plates{};
    onyx::ArrowsSnapshot pointers{};
    onyx::TrajectorySnapshot trajectory_config{};
    if (auto* module = dynamic_cast<onyx::TrajectoryModule*>(o.modules.find("trajectory"));
        module && trajectory && trajectory->valid) trajectory_config = module->snapshot(accent);
    const bool drawing_trajectory = trajectory_config.active();
    if (plates_module && bed_plates && bed_plates->valid) plates = plates_module->snapshot(accent);
    if (arrows_module && arrows && arrows->valid) pointers = arrows_module->snapshot(accent);
    pointers.friend_color = prefs.friend_color;

    plates.blur = prefs.hud_blur;
    plates.background = prefs.hud_background;
    plates.opacity = prefs.hud_opacity;
    plates.rounding = prefs.hud_rounding;
    plates.border = prefs.hud_inherit || prefs.borders;
    const bool drawing_plates = plates.active(), drawing_arrows = pointers.active();
    auto* overlay_module = dynamic_cast<onyx::BlockOverlayModule*>(o.modules.find("blockoverlay"));
    onyx::BlockOverlaySnapshot target_overlay{};
    if (overlay_module && block_overlay && block_overlay->valid) target_overlay = overlay_module->snapshot(accent);
    const bool drawing_overlay = target_overlay.active();
    auto* circles_module = dynamic_cast<onyx::JumpCirclesModule*>(o.modules.find("jumpcircles"));
    onyx::JumpCirclesSnapshot circles{};
    if (circles_module && jump_circles && jump_circles->valid) circles = circles_module->snapshot(accent);
    const bool drawing_circles = circles.active();


    labels.blur = items.blur = prefs.glass;
    const bool drawing_boxes = config.active();


    const bool drawing_labels = labels.active(), drawing_items = items.active();
    const bool drawing_panels = drawing_labels || drawing_items || drawing_plates;


    const auto now = std::chrono::steady_clock::now();
    const float measured = o.world_clock.time_since_epoch().count() == 0
        ? 1.0f / 60
        : std::chrono::duration<float>(now - o.world_clock).count();
    o.world_clock = now;


    const float delta = std::clamp(measured, 0.0f, 0.25f);
    o.world_seconds = std::fmod(o.world_seconds + delta, 3600.0f);
    if (!drawing_boxes) o.box_fades.forget();
    if (!drawing_labels) o.label_fades.forget();
    if (!drawing_items) o.item_fades.forget();
    if (!drawing_storage) o.storage_fades.forget();
    if (!drawing_beds) o.bed_fades.forget();
    if (!drawing_found) o.finder_fades.forget();
    if (!drawing_plates) o.bed_plate_fades.forget();
    if (!drawing_arrows) o.arrow_ring = {};
    if (!drawing_overlay) o.block_overlay_motion.forget();


    if (drawing_circles) o.jump_tracker.update(*jump_circles, delta, circles.lifetime);
    else o.jump_tracker.forget();


    auto* gui_module = dynamic_cast<onyx::HypixelGuiModule*>(o.modules.find("hypixelgui"));
    const onyx::HypixelGuiSnapshot gui_settings = gui_module ? gui_module->snapshot() : onyx::HypixelGuiSnapshot{};
    const bool drawing_container = container && container->view && gui_settings.enabled;

    const bool fading_container = !drawing_container && gui_settings.enabled && o.container_ui.fading();
    if (!drawing_container && !fading_container) o.container_ui.idle(delta);
    auto* no=dynamic_cast<onyx::NoRenderModule*>(o.modules.find("norender"));
    if(no)no->tick_hurt(delta);
    const bool custom_fire=no && no->burning && ((no->flags()>>20)&3)==3;
    const float fire_goal=custom_fire?1.f:0.f;


    if(no)no->fire_reveal+=(fire_goal-no->fire_reveal)*(-std::expm1(-delta/(custom_fire?.16f:.24f)));
    if(no && no->fire_reveal<.001f && !custom_fire)no->fire_reveal=0;
    if (!drawing_boxes && !drawing_panels && !drawing_storage && !drawing_beds && !drawing_found && !drawing_arrows
        && !drawing_trajectory && !drawing_overlay && !drawing_circles && !wants_menu && !drawing_container && !fading_container && (!no || (no->fire_reveal<=0 && !no->hurt_visible())))
        return 1;
    ContextScope context(o.world);
    auto& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(width / gui_scale, height / gui_scale);
    io.DisplayFramebufferScale = ImVec2(gui_scale, gui_scale);
    io.DeltaTime = 1.0f / 60;
    o.world_fonts.select(io, gui_scale);



    ImTextureID backdrop = 0;
    ImTextureID atlases[ONYX_ESP_ATLASES]{};



    if (wants_menu && !o.menu_background.ready()) {
        try {
            o.menu_background.init(o.config, o.color_format);
        } catch (const std::exception& exception) {
            o.menu_background.shutdown();
            if (!o.menu_reported) {
                o.menu_reported = true;
                std::fprintf(stderr, "[onyx] Menu background unavailable: %s\n", exception.what());
            }
        }
    }
    const bool drawing_menu = wants_menu && o.menu_background.ready();
    if (drawing_panels || drawing_container || fading_container) {
        try {
            if ((labels.frosted() || items.frosted() || plates.frosted()
                 || (drawing_container && prefs.glass && !container->input.hotkeys_only) || (fading_container && prefs.glass))
                && color) {
                if (!o.world_backdrop.ready()) o.world_backdrop.init(o.config, o.color_format);
                const auto blur = onyx::ui::blur_scale(prefs.glass_strength);
                backdrop = o.world_backdrop.record(commands, color, width, height,
                                                   blur.spread, 960, blur.levels);
            }
            for (int i = 0; esp && i < ONYX_ESP_ATLASES; ++i) {
                if (!esp->atlas_views[i]) continue;
                if (!o.world_textures.ready()) o.world_textures.init(o.config);
                atlases[i] = o.world_textures.bind(
                    static_cast<size_t>(i), reinterpret_cast<VkImageView>(esp->atlas_views[i]));
            }
            if (o.world_textures.ready()) o.world_textures.advance();
        } catch (const std::exception& exception) {



            if (!o.world_backdrop.ready()) o.world_backdrop.shutdown();
            std::fprintf(stderr, "[onyx] ESP backdrop unavailable: %s\n", exception.what());
            backdrop = 0;
        } catch (const VulkanFailure& failure) {
            if (!o.world_backdrop.ready()) o.world_backdrop.shutdown();
            std::fprintf(stderr, "[onyx] ESP backdrop unavailable: %d\n", failure.result);
            backdrop = 0;
        }
    }






    onyx::JumpLensFrame lenses{};
    const bool wants_lens = drawing_circles && circles.distortion && color && !o.jump_lens_failed;
    if (wants_lens) {
        try {
            if (!o.jump_lens.ready()) o.jump_lens.init(o.config, o.color_format);
            o.jump_lens.warm(width, height);
            if (onyx::jump_lenses(*jump_circles, circles, o.jump_tracker, lenses))
                o.jump_lens.record(commands, color, view, width, height, lenses, circles.blur, circles.warp,
                                   o.flip_y);
        } catch (const std::exception& exception) {
            if (!o.jump_lens.ready()) o.jump_lens.shutdown();
            o.jump_lens_failed = true;
            std::fprintf(stderr, "[onyx] JumpCircles distortion unavailable: %s\n", exception.what());
        } catch (const VulkanFailure& failure) {
            if (!o.jump_lens.ready()) o.jump_lens.shutdown();
            o.jump_lens_failed = true;
            std::fprintf(stderr, "[onyx] JumpCircles distortion unavailable: %d\n", failure.result);
        }
    }
    VkMemoryBarrier dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    dependency.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    o.barrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
              0, 1, &dependency, 0, nullptr, 0, nullptr);
    VkRenderingAttachmentInfo attachment{};
    attachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    attachment.imageView = view;
    attachment.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkRenderingInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    rendering.renderArea.extent = {width, height};
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &attachment;
    o.begin_rendering(commands, &rendering);
    int result = 1;
    try {
        ImGui_ImplVulkan_NewFrame();
        ImGui::NewFrame();



        if (drawing_menu) {
            o.menu_background.draw(ImGui::GetBackgroundDrawList(), commands, width, height,
                                   o.background_clock.advance(delta, prefs.reduced),
                                   1.0f, gui_scale, o.flip_y);
            if (menu_background) *menu_background = 1;
        }

        if (drawing_storage)
            onyx::draw_block_boxes(ImGui::GetBackgroundDrawList(), blocks, storage, io.DisplaySize,
                                   o.storage_fades, delta);
        if (drawing_beds)
            onyx::draw_block_boxes(ImGui::GetBackgroundDrawList(), blocks, beds, io.DisplaySize,
                                   o.bed_fades, delta);
        if (drawing_found)
            onyx::draw_block_boxes(ImGui::GetBackgroundDrawList(), blocks, found, io.DisplaySize,
                                   o.finder_fades, delta);

        if (drawing_overlay)
            onyx::draw_block_overlay(ImGui::GetBackgroundDrawList(), block_overlay, target_overlay,
                                     io.DisplaySize, o.block_overlay_motion, delta);

        if (drawing_circles) {


            ImFont* letters = nullptr;
            for (ImFont* face : io.Fonts->Fonts)
                if (!letters || face->FontSize > letters->FontSize) letters = face;
            onyx::draw_jump_circles(ImGui::GetBackgroundDrawList(), jump_circles, circles, o.jump_tracker,
                                    io.DisplaySize, letters, {&onyx::AdditivePass::begin, &o.additive});


            if (o.jump_tracker.circles().empty() && !o.additive.settled()) {
                ImGui::GetBackgroundDrawList()->AddCallback(&onyx::AdditivePass::begin, &o.additive);
                ImGui::GetBackgroundDrawList()->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
            }
        }
        if (drawing_boxes)
            onyx::draw_boxes(ImGui::GetBackgroundDrawList(), world, config, io.DisplaySize,
                             o.box_fades, delta);
        if (drawing_panels) {
            const onyx::ui::Painter painter{ImGui::GetBackgroundDrawList(), 1};




            o.world_order.begin(painter.draw);
            if (drawing_items)
                onyx::draw_esp(painter, esp, items, io.DisplaySize, atlases, backdrop, o.flip_y,
                               o.item_fades, delta, o.world_seconds, icons, o.world_order);
            if (drawing_labels)
                onyx::draw_esp(painter, esp, labels, io.DisplaySize, atlases, backdrop, o.flip_y,
                               o.label_fades, delta, o.world_seconds, icons, o.world_order);
            if (drawing_plates)
                onyx::draw_bed_plates(painter, bed_plates, plates, io.DisplaySize, backdrop, o.flip_y,
                                      o.bed_plate_fades, delta, icons, o.world_order);
            o.world_order.end(painter.draw);
        }


        if(no && no->hurt_visible()) {
            auto* draw=ImGui::GetBackgroundDrawList();
            draw->AddCallback(&onyx::AdditivePass::begin,&o.hurt);
            if(o.hurt.available()) {
                const auto rgb=no->setting<onyx::ColorSetting>("hurt_color").resolve(accent);
                const float packed=std::floor(io.DisplaySize.x/std::max(1.f,io.DisplaySize.y)*64)*2;
                draw->AddImage(io.Fonts->TexID,{0,0},io.DisplaySize,{packed,0},{packed+1,1},
                    IM_COL32((rgb>>16)&255,(rgb>>8)&255,rgb&255,int(255*no->hurt_strength())));
            }
            draw->AddCallback(ImDrawCallback_ResetRenderState,nullptr);
        }
        if(no && no->fire_reveal>0) {
            auto* draw=ImGui::GetBackgroundDrawList();
            draw->AddCallback(&onyx::AdditivePass::begin,&o.fire);
            if(o.fire.available()) {
                const auto rgb=no->setting<onyx::ColorSetting>("fire_color").resolve(accent);
                const float phase=float(std::fmod(o.world_seconds,64.0)*60.0);
                const float time=std::floor(phase)*2;
                const float reveal=no->fire_reveal*no->fire_reveal*(3-2*no->fire_reveal);
                const float height=std::clamp(io.DisplaySize.y*.20f,85.f,220.f)*(.55f+.45f*reveal);
                draw->AddImage(io.Fonts->TexID,{0,io.DisplaySize.y-height},io.DisplaySize,
                    {time,1},{time+1,0},IM_COL32((rgb>>16)&255,(rgb>>8)&255,rgb&255,int(255*reveal)));
            }
            draw->AddCallback(ImDrawCallback_ResetRenderState,nullptr);
        }
        if (drawing_trajectory)
            onyx::draw_trajectory(ImGui::GetBackgroundDrawList(), trajectory, trajectory_config, io.DisplaySize);
        if (drawing_arrows && o.arrow_art_ready) {
            o.arrow_art.texture = io.Fonts->TexID;
            onyx::draw_arrows(ImGui::GetBackgroundDrawList(), arrows, pointers, io.DisplaySize, gui_scale,
                              o.arrow_art, o.arrow_ring, delta,
                              {&onyx::AdditivePass::begin, &o.additive});
        }



        if (drawing_container || fading_container) {
            onyx::ui::Painter painter{ImGui::GetBackgroundDrawList(), 1};
            painter.accent = accent;
            painter.glass = {backdrop, io.DisplaySize, o.flip_y};
            painter.surface_opacity = prefs.glass ? prefs.panel_opacity : std::max(prefs.panel_opacity, 0.92f);
            onyx::hypixel_gui::Style style;
            style.scale = gui_settings.scale;
            style.resources = gui_settings.resources;
            style.reduced = prefs.reduced;
            try {
                const auto folder = onyx::shared_configs_directory().parent_path();
                o.favourites.load(folder / "hypixel-favourites.txt");
                o.shop_catalog.load(folder / "hypixel-shop.txt");
            } catch (const std::exception&) {

            }
            if (fading_container)
                o.container_ui.fade(painter, style, io.DisplaySize, gui_scale, delta, o.favourites, o.shop_catalog);
            else if (container->input.hotkeys_only)
                o.container_ui.hotkeys(*container->view, container->input, delta, o.shop_catalog, container->clicks,
                                       container->journal);
            else o.container_ui.draw(painter, *container->view, container->input, style, io.DisplaySize, gui_scale, delta,
                                o.favourites, o.shop_catalog, container->clicks, container->icons,
                                container->hold_escape, container->journal);
        }





        if (icons)
            for (uint32_t i = 0; i < icons->count && i < ONYX_ESP_MODEL_ICONS; ++i) {
                icons->items[i].x *= gui_scale;
                icons->items[i].y *= gui_scale;
                icons->items[i].size *= gui_scale;
            }
        ImGui::Render();
        ImDrawData* draw = ImGui::GetDrawData();




        const auto framebuffer = draw->FramebufferScale;
        for (ImDrawList* list : draw->CmdLists) for (ImDrawCmd& command : list->CmdBuffer) {
            command.ClipRect.x = std::ceil(command.ClipRect.x * framebuffer.x) / framebuffer.x;
            command.ClipRect.y = std::ceil(command.ClipRect.y * framebuffer.y) / framebuffer.y;
            command.ClipRect.z = std::max(command.ClipRect.x,
                                          std::floor(command.ClipRect.z * framebuffer.x) / framebuffer.x);
            command.ClipRect.w = std::max(command.ClipRect.y,
                                          std::floor(command.ClipRect.w * framebuffer.y) / framebuffer.y);
        }


        if (o.flip_y) {
            const float bottom = draw->DisplayPos.y * 2.0f + draw->DisplaySize.y;
            for (ImDrawList* list : draw->CmdLists) {
                for (ImDrawVert& vertex : list->VtxBuffer) vertex.pos.y = bottom - vertex.pos.y;
                for (ImDrawCmd& command : list->CmdBuffer) {
                    const float top = command.ClipRect.y;
                    command.ClipRect.y = bottom - command.ClipRect.w;
                    command.ClipRect.w = bottom - top;
                }
            }
        }
        ImGui_ImplVulkan_RenderDrawData(draw, commands);
    } catch (const VulkanFailure& failure) {
        error = "World recording failed: " + std::to_string(failure.result);
        result = 0;
    }
    o.end_rendering(commands);
    dependency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dependency.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    o.barrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
              0, 1, &dependency, 0, nullptr, 0, nullptr);
    return result;
}

int onyx_overlay_record(VkCommandBuffer commands, uint32_t width, uint32_t height,
                        float delta_seconds, const OnyxInput* input) {
    std::lock_guard lock(overlay().mutex);
    return record_overlay(commands, width, height, delta_seconds, input);
}

static int record_image(VkCommandBuffer commands, VkImageView view, uint32_t width,
                        uint32_t height, float delta_seconds, const OnyxInput* input,
                        VkImage source = VK_NULL_HANDLE, float intro_seconds = onyx::intro_duration,
                        OnyxHome* home = nullptr) {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    error.clear();
    if (!o.context || o.color_format == VK_FORMAT_UNDEFINED) return fail("Dynamic overlay not initialized.");
    if (o.owner != std::this_thread::get_id()) return fail("Image recording must run on the render thread.");
    if (!commands || !view || !width || !height || !std::isfinite(delta_seconds) || delta_seconds <= 0)
        return fail("Invalid image recording arguments.");
    if (!std::isfinite(intro_seconds) || intro_seconds < 0) return fail("Invalid intro time.");
    if (home && (home->struct_size != sizeof(OnyxHome) || !std::isfinite(home->seconds) ||
                 home->seconds < 0 || home->start < 0 || home->start > 2))
        return fail("Invalid home screen record.");
    if (home) home->covered = home->action = 0;
    if (home && home->active && !o.home_background.ready()) {
        try {
            o.home_background.init(o.config, o.color_format);
        } catch (const std::exception& exception) {
            error = exception.what();
            return 0;
        }
    }


    const bool home_opaque = home && home->active &&
        onyx::HomeUi::opaque(onyx::home_frame(home->seconds, static_cast<onyx::HomeStart>(home->start),
                                              onyx::intro_frame(intro_seconds).backdrop > 0,
                                              onyx::ui::preferences(o.modules).reduced));
    ImTextureID backdrop = 0, glass_backdrop = 0;
    const bool intro_active = onyx::intro_frame(intro_seconds).backdrop > 0;
    const bool menu_open = !input || input->menu_visible;
    const auto prefs = onyx::ui::preferences(o.modules);
    const float hud_goal=input && input->hud_visible && !(home && home->active) && !intro_active ? 1.f : 0.f;
    if(!input || !input->hud_present)o.hud_screen_reveal=0;
    else if(prefs.reduced)o.hud_screen_reveal=hud_goal;
    else {
        const float dt=std::clamp(delta_seconds,0.f,.1f);
        o.hud_screen_reveal+=(hud_goal-o.hud_screen_reveal)*(-std::expm1(-dt/.09f));
        if(std::abs(o.hud_screen_reveal-hud_goal)<.001f)o.hud_screen_reveal=hud_goal;
    }




    const auto scene_blur = intro_active ? onyx::ui::BlurScale{}
                                         : onyx::ui::blur_scale(prefs.blur_strength);
    const auto panel_blur = onyx::ui::blur_scale(prefs.glass_strength);
    if (source && !home_opaque && (intro_active ||
                   o.menu.needs_backdrop(o.modules, menu_open, home_opaque))) {
        ContextScope context(o.context);
        try {
            if (!o.backdrop.ready()) o.backdrop.init(o.config, o.color_format);
            backdrop = o.backdrop.record(commands, source, width, height,
                                         scene_blur.spread, 960, scene_blur.levels);
        } catch (const std::exception& exception) {
            if (!o.backdrop.ready()) o.backdrop.shutdown();
            error = exception.what();
            return 0;
        } catch (const VulkanFailure& failure) {
            if (!o.backdrop.ready()) o.backdrop.shutdown();
            error = "Backdrop initialization failed: " + std::to_string(failure.result);
            return 0;
        }
    }
    if (source && !home_opaque && o.menu.needs_glass(o.modules, menu_open, home_opaque)) {




        if (backdrop && !intro_active && panel_blur == scene_blur) glass_backdrop = backdrop;
        else {
            ContextScope context(o.context);
            try {
                if (!o.glass_backdrop.ready()) o.glass_backdrop.init(o.config, o.color_format);
                glass_backdrop = o.glass_backdrop.record(commands, source, width, height,
                                                         panel_blur.spread, 960, panel_blur.levels);
            } catch (const std::exception& exception) {
                if (!o.glass_backdrop.ready()) o.glass_backdrop.shutdown();
                error = exception.what();
                return 0;
            } catch (const VulkanFailure& failure) {
                if (!o.glass_backdrop.ready()) o.glass_backdrop.shutdown();
                error = "Panel backdrop initialization failed: " + std::to_string(failure.result);
                return 0;
            }
        }
    }
    ImTextureID hud_texture = 0;

    const bool hud_glass = input && input->hud_present && o.hud_screen_reveal>0 && !(home && home->active)
        && !intro_active && prefs.hud_blur && o.menu.opacity() < 1
        && o.hud.active(o.modules, input->hud_present, &input->hud_target, input->hud_chat_input != 0);
    if (source && hud_glass) {
        const auto hud_blur = onyx::ui::blur_scale(prefs.hud_strength);


        if (glass_backdrop && hud_blur == panel_blur) hud_texture = glass_backdrop;
        else if (backdrop && hud_blur == scene_blur) hud_texture = backdrop;
        else {
            ContextScope context(o.context);
            try {
                if (!o.hud_backdrop.ready()) o.hud_backdrop.init(o.config, o.color_format);
                hud_texture = o.hud_backdrop.record(commands, source, width, height,
                                                     hud_blur.spread, 960, hud_blur.levels);
            } catch (const std::exception& exception) {
                if (!o.hud_backdrop.ready()) o.hud_backdrop.shutdown();
                error = exception.what();
                return 0;
            } catch (const VulkanFailure& failure) {
                if (!o.hud_backdrop.ready()) o.hud_backdrop.shutdown();
                error = "HUD backdrop initialization failed: " + std::to_string(failure.result);
                return 0;
            }
        }
    }
    ImTextureID inventory_texture=0;
    if(source && o.menu.inventory_visible(o.modules)) {
        ContextScope context(o.context);
        try {
            if(!o.inventory_backdrop.ready())o.inventory_backdrop.init(o.config,o.color_format);
            inventory_texture=o.inventory_backdrop.prepare(width,height,960,panel_blur.levels);
        } catch(const std::exception& exception) {error=exception.what();return 0;}
        catch(const VulkanFailure& failure) {error="Inventory blur initialization failed: "+std::to_string(failure.result);return 0;}
    }
    ImTextureID account_texture = 0;
    if (source && home && home->active && o.home.accounts_visible() && prefs.glass) {
        ContextScope context(o.context);
        try {
            if (!o.account_backdrop.ready()) o.account_backdrop.init(o.config, o.color_format);
            account_texture = o.account_backdrop.prepare(width, height, 960, panel_blur.levels);
        } catch (const std::exception& exception) {
            if (!o.account_backdrop.ready()) o.account_backdrop.shutdown();
            if (!o.account_blur_reported) {
                o.account_blur_reported = true;
                std::fprintf(stderr, "[onyx] Account glass unavailable: %s\n", exception.what());
            }

        } catch (const VulkanFailure& failure) {
            if (!o.account_backdrop.ready()) o.account_backdrop.shutdown();
            if (!o.account_blur_reported) {
                o.account_blur_reported = true;
                std::fprintf(stderr, "[onyx] Account glass unavailable: %d\n", failure.result);
            }
        }
    }



    o.cover_id = 0;
    {
        const auto* hud = o.modules.find("hud");
        const bool player = hud && hud->enabled() && hud->setting<onyx::BooleanSetting>("player").value;
        onyx::now_playing::want(player);
        if (player) {
            onyx::now_playing::snapshot(o.track, o.cover.shown_version());
            if (input && input->hud_present && o.hud_screen_reveal>0 && !(home && home->active) && !intro_active) {
                ContextScope context(o.context);
                try {
                    if (!o.cover.ready()) o.cover.init(o.config, onyx::now_playing::art_size);
                    o.cover_id = o.cover.update(commands, o.track.art_version, o.track.art);
                } catch (const std::exception& exception) {
                    static bool reported = false;
                    if (!std::exchange(reported, true))
                        std::fprintf(stderr, "[onyx] HUD cover unavailable: %s\n", exception.what());
                    o.cover.shutdown();
                } catch (const VulkanFailure& failure) {
                    static bool reported = false;
                    if (!std::exchange(reported, true))
                        std::fprintf(stderr, "[onyx] HUD cover unavailable: Vulkan %d\n", int(failure.result));
                    o.cover.shutdown();
                }
            }
        } else {
            o.track = {};
        }
    }
    VkMemoryBarrier dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    dependency.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkPipelineStageFlags destination=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    if(input && (input->inventory_atlas_views[0] || input->inventory_atlas_views[1])) {

        dependency.dstAccessMask|=VK_ACCESS_SHADER_READ_BIT;
        destination|=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    }
    o.barrier(commands, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, destination,
              0, 1, &dependency, 0, nullptr, 0, nullptr);
    VkRenderingAttachmentInfo attachment{};
    attachment.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
    attachment.imageView = view;
    attachment.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
    attachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkRenderingInfo rendering{};
    rendering.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
    rendering.renderArea.extent = {width, height};
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &attachment;
    o.begin_rendering(commands, &rendering);
    AccountCapture capture{&o, commands, source, width, height, &rendering, panel_blur};
    AccountCapture inventory_capture{&o,commands,source,width,height,&rendering,panel_blur,&o.inventory_backdrop};
    const int result = record_overlay(commands, width, height, delta_seconds, input, intro_seconds,
                                      backdrop, glass_backdrop, home, account_texture,
                                      account_texture ? &capture : nullptr, hud_texture, inventory_texture,inventory_texture?&inventory_capture:nullptr);
    o.end_rendering(commands);
    dependency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dependency.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    o.barrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
              0, 1, &dependency, 0, nullptr, 0, nullptr);
    return result;
}

int onyx_overlay_record_image(VkCommandBuffer commands, VkImageView view, uint32_t width,
                              uint32_t height, float delta_seconds, const OnyxInput* input) {
    return record_image(commands, view, width, height, delta_seconds, input);
}
int onyx_overlay_record_intro_image(VkCommandBuffer commands, VkImage image, VkImageView view,
                                    uint32_t width, uint32_t height, float delta_seconds,
                                    float intro_seconds, const OnyxInput* input) {
    if (!image) return fail("Missing intro source image.");
    return record_image(commands, view, width, height, delta_seconds, input, image, intro_seconds);
}
int onyx_overlay_record_home_image(VkCommandBuffer commands, VkImage image, VkImageView view,
                                   uint32_t width, uint32_t height, float delta_seconds,
                                   float intro_seconds, const OnyxInput* input, OnyxHome* home) {
    if (!image) return fail("Missing intro source image.");
    return record_image(commands, view, width, height, delta_seconds, input, image, intro_seconds, home);
}

void onyx_overlay_shutdown() {
    error.clear();
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    if (!o.context) return;
    if (o.owner != std::this_thread::get_id()) { fail("Shutdown must run on the render thread."); return; }
    ContextScope context(o.context);
    cleanup(o);
}
const char* onyx_overlay_error() { return error.c_str(); }
int onyx_overlay_container_fading() {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    return o.container_ui.fading() ? 1 : 0;
}

namespace onyx {
void with_modules(const std::function<void(ModuleManager&)>& action) {
    auto& o = overlay();
    std::lock_guard lock(o.mutex);
    action(o.modules);
}
}
