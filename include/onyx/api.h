#pragma once
#include <stdint.h>
#include <vulkan/vulkan.h>

#if defined(_WIN32)
# if defined(ONYX_BUILD)
#  define ONYX_API __declspec(dllexport)
# else
#  define ONYX_API __declspec(dllimport)
# endif
#else
# define ONYX_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum OnyxRuntimeState {
    ONYX_STOPPED = 0, ONYX_WAITING_FOR_JVM, ONYX_ATTACHED, ONYX_FAILED
} OnyxRuntimeState;


ONYX_API void onyx_start(void);

ONYX_API void onyx_stop(void);
ONYX_API OnyxRuntimeState onyx_runtime_state(void);
ONYX_API int onyx_java_major_version(void);

ONYX_API int onyx_vulkan_loader_present(void);

typedef struct OnyxVulkanConfig {
    uint32_t struct_size;
    uint32_t api_version;
    VkInstance instance;
    VkPhysicalDevice physical_device;
    VkDevice device;
    uint32_t queue_family;
    VkQueue queue;
    VkRenderPass render_pass;
    uint32_t subpass;
    uint32_t min_image_count;
    uint32_t image_count;
    VkSampleCountFlagBits samples;
    PFN_vkGetInstanceProcAddr get_instance_proc_addr;
    PFN_vkGetDeviceProcAddr get_device_proc_addr;
} OnyxVulkanConfig;



typedef struct OnyxInputEvent {
    int type;
    int code;
    int down;
    int modifiers;
} OnyxInputEvent;




typedef struct OnyxHome {
    uint32_t struct_size;
    int active;
    int start;
    float seconds;
    int covered;
    int action;

    int open_proxy;
} OnyxHome;




typedef struct OnyxFog {
    uint32_t struct_size;
    float m22;
    float m32;
    float distance;
    float fade;
    float strength;
    float red;
    float green;
    float blue;
    float opacity;
    float visibility;
} OnyxFog;






typedef struct OnyxShaderLight {
    float x, y, z;
    float radius;
    float red, green, blue;
    float intensity;
    float ring;
    float span, body;
    float half_x, half_y, half_z;
} OnyxShaderLight;




typedef struct OnyxShaders {
    uint32_t struct_size;
    float m00, m11;
    float m22, m32;
    float sun_u, sun_v;
    float rays;
    float daylight;
    float sun_red, sun_green, sun_blue;
    float fog_red, fog_green, fog_blue;
    float submerged;
    int32_t preset;
    float occlusion, bloom, exposure, saturation, contrast, warmth, haze, vignette;
    float visibility;
    int32_t grade;
    float view_projection[16];
    double camera[3];

    const OnyxShaderLight* lights;
    uint32_t light_count;

    float target_intensity, target_radius;
    float jump_intensity, jump_radius;
    float jump_red, jump_green, jump_blue, jump_lifetime;
    float jump_ring;
    float block_intensity, block_radius;
    float light_tint;
} OnyxShaders;








typedef struct OnyxWeatherFrame {
    float view_projection[16];
    float inverse[16];
    float camera[4];
    float screen[4];
    float rain[4];
    float motion[4];
    float phase[4];
    float depth[4];
    int32_t field[4];
    float sky[4];
    float extra[4];
    float counts[4];
    float haze[4];
    float fog[4];
    float fog_color[4];
} OnyxWeatherFrame;
typedef struct OnyxWeather {
    uint32_t struct_size;
    int stage;
    OnyxWeatherFrame frame;
    const float* heights;
    const float* items;
    uint32_t item_count;
} OnyxWeather;










typedef struct OnyxTargetEsp {
    uint32_t struct_size;
    int valid;
    int32_t entity_id;
    float view_projection[16];
    float x, y, z;


    float width, height;


    float speed;
    float size;
    float tail;
    float glow;
    float red, green, blue;
    float visibility;




    float model_bottom, model_top;
    float model_reach[16];


    float orbit;
} OnyxTargetEsp;













typedef struct OnyxGlow {
    uint32_t struct_size;


    int mode;



    float radius;
    float intensity;
    float time;


    float centre[4];
} OnyxGlow;





typedef struct OnyxHandGlass {
    uint32_t struct_size;
    float hand[4];
    float frame[4];
    float up[4];
    float sun[4];
    float zenith[4];
    float horizon[4];
    float tint[4];
} OnyxHandGlass;










typedef struct OnyxSkybox {
    uint32_t struct_size;
    float inverse[16];
    float phase;
    float sky_red;
    float sky_green;
    float sky_blue;
    float red;
    float green;
    float blue;
    float brightness;
    float coverage;
    int32_t style;
    int32_t detail;
    int32_t divisor;
} OnyxSkybox;




typedef struct OnyxBoxEntity {
    float x, y, z;
    float width, height;
    float distance;
    uint32_t flags;
    int32_t id;
} OnyxBoxEntity;

#define ONYX_BOX_PLAYER   1u
#define ONYX_BOX_LIVING   2u
#define ONYX_BOX_ITEM     4u
#define ONYX_BOX_HOSTILE  8u
#define ONYX_BOX_SELF    16u




#define ONYX_BOX_VISIBLE 32u





#define ONYX_BOX_ENCHANTED 64u






#define ONYX_BOX_TEAM 128u



#define ONYX_BOX_INERT 256u



#define ONYX_BOX_FRIEND 512u




typedef struct OnyxWorld {
    uint32_t struct_size;
    int valid;
    float view_projection[16];
    uint32_t entity_count;
    const OnyxBoxEntity* entities;
} OnyxWorld;





typedef struct OnyxBlockBox {
    float x, y, z;
    float sx, sy, sz;
    float distance;
    uint32_t kind;
    int32_t id;
    int32_t extra;
} OnyxBlockBox;


#define ONYX_BLOCK_CHEST           0u
#define ONYX_BLOCK_TRAPPED_CHEST   1u
#define ONYX_BLOCK_COPPER_CHEST    2u
#define ONYX_BLOCK_ENDER_CHEST     3u
#define ONYX_BLOCK_SHULKER_BOX     4u
#define ONYX_BLOCK_BARREL          5u
#define ONYX_BLOCK_HOPPER          6u
#define ONYX_BLOCK_DISPENSER       7u
#define ONYX_BLOCK_FURNACE         8u
#define ONYX_BLOCK_BREWING_STAND   9u
#define ONYX_BLOCK_CRAFTER        10u
#define ONYX_BLOCK_DECORATED_POT  11u
#define ONYX_BLOCK_SHELF          12u
#define ONYX_BLOCK_CHEST_MINECART 13u
#define ONYX_BLOCK_HOPPER_MINECART 14u
#define ONYX_BLOCK_CHEST_BOAT     15u
#define ONYX_BLOCK_BED            16u
#define ONYX_BLOCK_KINDS          17u


#define ONYX_BLOCK_BEDS_ANYWHERE  (1u << ONYX_BLOCK_KINDS)


#define ONYX_BLOCK_FOUND          32u

typedef struct OnyxBlockWorld {
    uint32_t struct_size;
    int valid;
    float view_projection[16];


    int32_t own_bed_color;
    uint32_t count;
    const OnyxBlockBox* boxes;
} OnyxBlockWorld;






typedef struct OnyxBlockOverlay {
    uint32_t struct_size;
    int valid;
    float view_projection[16];
    double camera[3];
    int has_target;
    int32_t id;
    double min[3], max[3];
    float progress;


    int scaffolding;
    int trail_count;
    int32_t trail_id[3];
    double trail_min[3][3], trail_max[3][3];
    uint32_t hidden_faces, trail_hidden_faces[3];
} OnyxBlockOverlay;




#define ONYX_BED_PLATE_ROWS 5
typedef struct OnyxBedPlateRow {
    int32_t item;
    int32_t count;
} OnyxBedPlateRow;
typedef struct OnyxBedPlate {
    float x, y, z;
    float distance;
    int32_t id;
    int32_t own;
    int32_t total;
    uint32_t rows;
    int32_t overflow;
    OnyxBedPlateRow entries[ONYX_BED_PLATE_ROWS];
} OnyxBedPlate;
typedef struct OnyxBedPlates {
    uint32_t struct_size;
    int valid;
    float view_projection[16];
    uint32_t count;
    const OnyxBedPlate* plates;
} OnyxBedPlates;



typedef struct OnyxArrowPlayer {
    float x, z;
    uint32_t flags;
} OnyxArrowPlayer;

typedef struct OnyxTrajectoryPoint { double position[3]; } OnyxTrajectoryPoint;
typedef struct OnyxTrajectoryPath { uint32_t first, count, impact, preview; } OnyxTrajectoryPath;
typedef struct OnyxTrajectory {
    uint32_t struct_size, valid;
    float view_projection[16];
    double camera[3];
    uint32_t path_count, point_count;
    const OnyxTrajectoryPath* paths;
    const OnyxTrajectoryPoint* points;
} OnyxTrajectory;

typedef struct OnyxArrows {
    uint32_t struct_size;
    int valid;
    int first_person;
    int inventory;
    float yaw;
    float gui_scale;
    uint32_t count;
    const OnyxArrowPlayer* players;
} OnyxArrows;






typedef struct OnyxJumpPlayer {
    int32_t id;
    int32_t on_ground;
    double x, y, z;
    float rise;
} OnyxJumpPlayer;
typedef struct OnyxJumpCircles {
    uint32_t struct_size;
    int valid;
    float view_projection[16];
    double camera[3];
    int32_t level;
    uint32_t count;
    const OnyxJumpPlayer* players;
} OnyxJumpCircles;





typedef struct OnyxSprite {
    float u0, v0, u1, v1;
    float overlay_u0, overlay_v0, overlay_u1, overlay_v1;
    uint32_t tint;
    int valid;
    int overlay;
    int atlas;



    int model;
} OnyxSprite;






typedef struct OnyxItemIcon {
    int32_t entity;
    int32_t slot;

    float x, y, size;
} OnyxItemIcon;
#define ONYX_ESP_MODEL_ICONS 64
#define ONYX_ICON_ITEM (-2)
typedef struct OnyxItemIcons {
    uint32_t struct_size;
    uint32_t count;
    OnyxItemIcon items[ONYX_ESP_MODEL_ICONS];
} OnyxItemIcons;




#define ONYX_ESP_ATLAS_ITEMS  0
#define ONYX_ESP_ATLAS_BLOCKS 1
#define ONYX_ESP_ATLASES      2






#define ONYX_ESP_ITEM_NONE            0
#define ONYX_ESP_ITEM_WOOD            1
#define ONYX_ESP_ITEM_STONE           2
#define ONYX_ESP_ITEM_LEATHER         3
#define ONYX_ESP_ITEM_CHAINMAIL       4
#define ONYX_ESP_ITEM_COPPER          5
#define ONYX_ESP_ITEM_IRON            6
#define ONYX_ESP_ITEM_GOLD            7
#define ONYX_ESP_ITEM_DIAMOND         8
#define ONYX_ESP_ITEM_NETHERITE       9
#define ONYX_ESP_ITEM_TURTLE          10
#define ONYX_ESP_ITEM_EMERALD         11
#define ONYX_ESP_ITEM_LAPIS           12
#define ONYX_ESP_ITEM_REDSTONE        13
#define ONYX_ESP_ITEM_AMETHYST        14
#define ONYX_ESP_ITEM_QUARTZ          15
#define ONYX_ESP_ITEM_COAL            16
#define ONYX_ESP_ITEM_OBSIDIAN        17
#define ONYX_ESP_ITEM_MACE            18
#define ONYX_ESP_ITEM_TRIDENT         19
#define ONYX_ESP_ITEM_ELYTRA          20
#define ONYX_ESP_ITEM_TOTEM           21
#define ONYX_ESP_ITEM_CRYSTAL         22
#define ONYX_ESP_ITEM_STAR            23
#define ONYX_ESP_ITEM_WIND            24
#define ONYX_ESP_ITEM_APPLE           25
#define ONYX_ESP_ITEM_ENCHANTED_APPLE 26
#define ONYX_ESP_ITEM_CARROT          27
#define ONYX_ESP_ITEM_STRENGTH        28




#define ONYX_ESP_SLOTS 6
#define ONYX_ESP_ARMOUR_SLOTS 4





typedef struct OnyxEspEntity {
    float x, y, z;
    float width, height;
    float distance;
    uint32_t flags;
    float health, max_health, absorption;
    OnyxSprite armour[ONYX_ESP_SLOTS];
    OnyxSprite material;
    OnyxSprite icon;
    int32_t kind;



    int32_t protection;
    const char* name;
    int32_t id;
} OnyxEspEntity;





typedef struct OnyxEspWorld {
    uint32_t struct_size;
    int valid;
    float view_projection[16];
    uint32_t entity_count;
    const OnyxEspEntity* entities;


    uint64_t atlas_views[ONYX_ESP_ATLASES];
} OnyxEspWorld;





typedef struct OnyxHudTarget {
    int valid;
    int32_t id;
    float health, max_health;
    float hurt;



    float face_u0, face_v0, face_u1, face_v1, face_aspect;
    float absorption;

    float self_health, self_max_health, self_absorption;
    int player;



    int32_t combat_id;
    uint64_t texture_view;
    char name[256];
} OnyxHudTarget;





typedef struct OnyxHudEffect {
    int32_t id;
    int32_t amplifier;
    float seconds;
    int infinite, ambient, beneficial, icon;
    float u0, v0, u1, v1;
    char name[64];
} OnyxHudEffect;
#define ONYX_HUD_EFFECTS 32




typedef struct OnyxHudInfo {
    int32_t valid;
    int32_t fps;
    int32_t ping;
    char name[64];
    char server[128];
} OnyxHudInfo;

typedef struct OnyxInput {
    uint64_t inventory_atlas_views[2];
    float mouse_x;
    float mouse_y;
    float wheel_x;
    float wheel_y;
    int mouse_left;
    int mouse_right;
    int menu_visible;


    float gui_scale;





    float game_scale;




    float display_density;
    int input_active;
    int event_input;
    uint32_t event_count;
    const OnyxInputEvent* events;
    int hud_present;
    int hud_visible;
    int hud_chat_input;
    int hud_target_visible;
    OnyxHudTarget hud_target;

    uint32_t effect_count;
    const OnyxHudEffect* effects;
    uint64_t effect_atlas_view;




    uint64_t scaffold_serial;
    int32_t scaffold_blocks;
    float scaffold_bps;
    OnyxSprite scaffold_icon;
    uint64_t scaffold_atlas_view;



    uint64_t bedbreaker_serial;
    uint64_t bedbreaker_broken;
    int32_t bedbreaker_mining;
    float bedbreaker_progress;
    OnyxHudInfo hud_info;
} OnyxInput;





ONYX_API int onyx_overlay_init(const OnyxVulkanConfig* config);


ONYX_API int onyx_overlay_init_dynamic(const OnyxVulkanConfig* config, VkFormat color_format, int flip_y);



ONYX_API int onyx_overlay_record_image(VkCommandBuffer commands, VkImageView view,
                                      uint32_t width, uint32_t height, float delta_seconds,
                                      const OnyxInput* input);








ONYX_API int onyx_overlay_record_intro_image(VkCommandBuffer commands, VkImage image, VkImageView view,
                                            uint32_t width, uint32_t height, float delta_seconds,
                                            float intro_seconds, const OnyxInput* input);




ONYX_API int onyx_overlay_record_home_image(VkCommandBuffer commands, VkImage image, VkImageView view,
                                           uint32_t width, uint32_t height, float delta_seconds,
                                           float intro_seconds, const OnyxInput* input, OnyxHome* home);



ONYX_API int onyx_overlay_record_shaders(VkCommandBuffer commands, VkImage color, VkImageView color_view,
                                         VkImageView depth_view, uint32_t width, uint32_t height,
                                         const OnyxShaders* shaders);








ONYX_API int onyx_overlay_record_fog(VkCommandBuffer commands, VkImage color, VkImageView color_view,
                                     VkImage depth, VkImageView depth_view,
                                     uint32_t width, uint32_t height, const OnyxFog* fog);




ONYX_API int onyx_overlay_record_weather(VkCommandBuffer commands, VkImage color, VkImageView color_view,
                                         VkImageView depth_view, uint32_t width, uint32_t height,
                                         const OnyxWeather* weather);






ONYX_API int onyx_overlay_record_target_depth(VkCommandBuffer commands, VkImage depth, uint32_t format,
                                              uint32_t width, uint32_t height, float m22, float m32);











ONYX_API int onyx_overlay_record_target_esp(VkCommandBuffer commands, VkImageView color_view,
                                            uint32_t width, uint32_t height,
                                            const OnyxTargetEsp* esp);







ONYX_API int onyx_overlay_record_skybox(VkCommandBuffer commands, VkImageView color_view,
                                        uint32_t width, uint32_t height, const OnyxSkybox* sky);





















typedef struct OnyxContainerFrame OnyxContainerFrame;



ONYX_API int onyx_overlay_container_fading(void);
ONYX_API int onyx_overlay_record_world_image(VkCommandBuffer commands, VkImage color,
                                             VkImageView view,
                                             uint32_t width, uint32_t height, float gui_scale,
                                             const OnyxWorld* world, const OnyxEspWorld* esp,
                                             const OnyxBlockWorld* blocks,
                                             const OnyxBedPlates* bed_plates,
                                             const OnyxArrows* arrows,
                                             const OnyxBlockOverlay* block_overlay,
                                             const OnyxJumpCircles* jump_circles,
                                             const OnyxTrajectory* trajectory,
                                             OnyxItemIcons* icons, int* menu_background,
                                             OnyxContainerFrame* container);












ONYX_API int onyx_overlay_record_glow(VkCommandBuffer commands, VkImageView outline_view,
                                      VkImageView color_view, uint32_t width, uint32_t height,
                                      const OnyxGlow* glow);



ONYX_API int onyx_overlay_record_hand_outline(VkCommandBuffer commands, VkImageView mask_view,
                                              VkImageView color_view, uint32_t width, uint32_t height,
                                              const OnyxGlow* glow, float edge);




ONYX_API int onyx_overlay_record_hand_glass(VkCommandBuffer commands, VkImageView mask_view,
                                            VkImageView depth_view, VkImage color, VkImageView color_view,
                                            uint32_t width, uint32_t height, const OnyxHandGlass* glass);




ONYX_API int onyx_overlay_record_hand_scene(VkCommandBuffer commands, VkImage color, uint32_t width,
                                            uint32_t height, float frost);


ONYX_API int onyx_overlay_record(VkCommandBuffer commands, uint32_t width,
                                 uint32_t height, float delta_seconds,
                                 const OnyxInput* input);


ONYX_API void onyx_overlay_shutdown(void);

ONYX_API const char* onyx_overlay_error(void);

#ifdef __cplusplus
}
#endif
