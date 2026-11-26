#pragma once
#include "onyx/api.h"
#include "onyx/jni.hpp"
#include "modules/esp.hpp"
#include "display_name.hpp"
#include "entity_label.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <jni.h>
#include <string>
#include <cstdlib>
#include <unordered_map>
#include <vector>

namespace onyx {


enum class EspMaterial { None, Leather, Chainmail, Copper, Iron, Gold, Diamond, Netherite, Turtle };




inline const char* esp_material_texture(EspMaterial material) {
    switch (material) {
        case EspMaterial::Leather: return "leather";
        case EspMaterial::Chainmail: return "iron_nugget";
        case EspMaterial::Copper: return "copper_ingot";
        case EspMaterial::Iron: return "iron_ingot";
        case EspMaterial::Gold: return "gold_ingot";
        case EspMaterial::Diamond: return "diamond";
        case EspMaterial::Netherite: return "netherite_ingot";
        case EspMaterial::Turtle: return "turtle_scute";
        default: return nullptr;
    }
}





inline EspMaterial esp_material_of(const std::string& path) {
    struct Entry { const char* prefix; EspMaterial material; };
    static constexpr Entry table[]{
        {"leather_", EspMaterial::Leather}, {"chainmail_", EspMaterial::Chainmail},
        {"copper_", EspMaterial::Copper}, {"iron_", EspMaterial::Iron}, {"golden_", EspMaterial::Gold},
        {"diamond_", EspMaterial::Diamond}, {"netherite_", EspMaterial::Netherite},
        {"turtle_", EspMaterial::Turtle}};
    for (const auto& entry : table)
        if (path.rfind(entry.prefix, 0) == 0) return entry.material;
    return EspMaterial::None;
}








namespace esp_items {
struct Named { const char* path; int32_t kind; };

inline bool ends_with(const std::string& path, const char* suffix) {
    const size_t length = std::char_traits<char>::length(suffix);
    return path.size() > length && path.compare(path.size() - length, length, suffix) == 0;
}






inline int32_t gear(const std::string& path) {
    static constexpr const char* pieces[]{
        "_sword", "_spear", "_pickaxe", "_axe", "_shovel", "_hoe",
        "_helmet", "_chestplate", "_leggings", "_boots", "_armor"};
    bool is_gear = false;
    for (const char* piece : pieces) is_gear = is_gear || ends_with(path, piece);
    if (!is_gear) return ONYX_ESP_ITEM_NONE;
    static constexpr Named materials[]{
        {"wooden_", ONYX_ESP_ITEM_WOOD}, {"stone_", ONYX_ESP_ITEM_STONE},
        {"leather_", ONYX_ESP_ITEM_LEATHER}, {"chainmail_", ONYX_ESP_ITEM_CHAINMAIL},
        {"copper_", ONYX_ESP_ITEM_COPPER}, {"iron_", ONYX_ESP_ITEM_IRON},
        {"golden_", ONYX_ESP_ITEM_GOLD}, {"diamond_", ONYX_ESP_ITEM_DIAMOND},
        {"netherite_", ONYX_ESP_ITEM_NETHERITE}, {"turtle_", ONYX_ESP_ITEM_TURTLE}};
    for (const auto& entry : materials)
        if (path.rfind(entry.path, 0) == 0) return entry.kind;


    return ONYX_ESP_ITEM_NONE;
}






inline int32_t substance(std::string path) {
    for (const char* shape : {"_block", "_ingot", "_nugget"})
        if (ends_with(path, shape)) {
            path.resize(path.size() - std::char_traits<char>::length(shape));
            break;
        }
    if (path.rfind("raw_", 0) == 0) path.erase(0, 4);
    static constexpr Named table[]{
        {"copper", ONYX_ESP_ITEM_COPPER}, {"iron", ONYX_ESP_ITEM_IRON},
        {"gold", ONYX_ESP_ITEM_GOLD}, {"diamond", ONYX_ESP_ITEM_DIAMOND},
        {"netherite", ONYX_ESP_ITEM_NETHERITE}, {"netherite_scrap", ONYX_ESP_ITEM_NETHERITE},
        {"emerald", ONYX_ESP_ITEM_EMERALD}, {"lapis_lazuli", ONYX_ESP_ITEM_LAPIS},
        {"lapis", ONYX_ESP_ITEM_LAPIS}, {"redstone", ONYX_ESP_ITEM_REDSTONE},
        {"amethyst", ONYX_ESP_ITEM_AMETHYST}, {"amethyst_shard", ONYX_ESP_ITEM_AMETHYST},
        {"quartz", ONYX_ESP_ITEM_QUARTZ}, {"coal", ONYX_ESP_ITEM_COAL},
        {"charcoal", ONYX_ESP_ITEM_COAL}};
    for (const auto& entry : table)
        if (path == entry.path) return entry.kind;
    return ONYX_ESP_ITEM_NONE;
}




inline int32_t named(const std::string& path) {
    static constexpr Named table[]{
        {"mace", ONYX_ESP_ITEM_MACE}, {"trident", ONYX_ESP_ITEM_TRIDENT},
        {"elytra", ONYX_ESP_ITEM_ELYTRA}, {"totem_of_undying", ONYX_ESP_ITEM_TOTEM},
        {"end_crystal", ONYX_ESP_ITEM_CRYSTAL}, {"nether_star", ONYX_ESP_ITEM_STAR},
        {"wind_charge", ONYX_ESP_ITEM_WIND}, {"golden_apple", ONYX_ESP_ITEM_APPLE},
        {"enchanted_golden_apple", ONYX_ESP_ITEM_ENCHANTED_APPLE},
        {"golden_carrot", ONYX_ESP_ITEM_CARROT},
        {"obsidian", ONYX_ESP_ITEM_OBSIDIAN}, {"crying_obsidian", ONYX_ESP_ITEM_OBSIDIAN}};
    for (const auto& entry : table)
        if (path == entry.path) return entry.kind;
    return ONYX_ESP_ITEM_NONE;
}




inline bool bottled(const std::string& path) {
    return path == "potion" || path == "splash_potion" || path == "lingering_potion";
}




inline int32_t brew(const std::string& potion) {
    return potion.find("strength") != std::string::npos ? ONYX_ESP_ITEM_STRENGTH
                                                        : ONYX_ESP_ITEM_NONE;
}
}

inline int32_t esp_item_of(const std::string& path) {
    if (const int32_t kind = esp_items::gear(path)) return kind;
    if (const int32_t kind = esp_items::named(path)) return kind;
    return esp_items::substance(path);
}










class EspSource {
    jclass access_{};
    jmethodID snapshot_{}, item_{}, potion_{}, sprite_{}, item_sprite_{}, atlas_{}, icons_{}, block_item_{};
    std::vector<jdouble> buffer_;
    std::vector<OnyxEspEntity> entities_;
    std::vector<std::string> names_;
    std::unordered_map<int, std::string> paths_;
    std::unordered_map<int, std::string> potions_;
    std::unordered_map<std::string, OnyxSprite> sprites_;
    std::unordered_map<int, OnyxSprite> item_sprites_;

    std::unordered_map<std::string, int> block_items_;
    OnyxEspWorld world_{};
    uint64_t atlas_views_[ONYX_ESP_ATLASES]{};
    bool failed_{};


    int failures_{};
public:
    static constexpr jsize header = 17, stride = 32;

    static constexpr jsize slot_cells = 3;
    void init(JNIEnv* env, jclass access) {
        reset(env);
        if (!access) return;
        access_ = static_cast<jclass>(env->NewGlobalRef(access));
        if (!access_ || env->ExceptionCheck()) { env->ExceptionClear(); access_ = nullptr; return; }
        snapshot_ = env->GetStaticMethodID(access_, "snapshot", "(DIZ)[Ljava/lang/Object;");
        icons_ = env->GetStaticMethodID(access_, "icons",
            "(Lnet/minecraft/client/renderer/state/gui/GuiRenderState;[I[I[F)V");
        item_ = env->GetStaticMethodID(access_, "item", "(I)Ljava/lang/String;");
        potion_ = env->GetStaticMethodID(access_, "potion", "(I)Ljava/lang/String;");
        sprite_ = env->GetStaticMethodID(access_, "sprite", "(Ljava/lang/String;)[D");
        item_sprite_ = env->GetStaticMethodID(access_, "itemSprite", "(I)[D");
        atlas_ = env->GetStaticMethodID(access_, "atlas", "()[J");
        block_item_ = env->GetStaticMethodID(access_, "blockItem", "(Ljava/lang/String;)I");
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            snapshot_ = item_ = potion_ = sprite_ = item_sprite_ = atlas_ = icons_ = block_item_ = nullptr;
        }
    }





    void draw_icons(JNIEnv* env, jobject state, const OnyxItemIcons& icons) {
        if (!access_ || !icons_ || !state || !env || env->ExceptionCheck()) return;
        const auto count = static_cast<jsize>(std::min<uint32_t>(icons.count, ONYX_ESP_MODEL_ICONS));
        if (count <= 0) return;
        LocalFrame locals(env, 8);
        if (!locals) return;
        std::vector<jint> entities(static_cast<size_t>(count)), slots(static_cast<size_t>(count));
        std::vector<jfloat> rects(static_cast<size_t>(count) * 3);
        for (jsize i = 0; i < count; ++i) {
            const OnyxItemIcon& request = icons.items[i];
            entities[static_cast<size_t>(i)] = request.entity;
            slots[static_cast<size_t>(i)] = request.slot;
            rects[static_cast<size_t>(i) * 3] = request.x;
            rects[static_cast<size_t>(i) * 3 + 1] = request.y;
            rects[static_cast<size_t>(i) * 3 + 2] = request.size;
        }
        jintArray ids = env->NewIntArray(count);
        jintArray places = env->NewIntArray(count);
        jfloatArray boxes = env->NewFloatArray(count * 3);
        if (!ids || !places || !boxes || env->ExceptionCheck()) { env->ExceptionClear(); return; }
        env->SetIntArrayRegion(ids, 0, count, entities.data());
        env->SetIntArrayRegion(places, 0, count, slots.data());
        env->SetFloatArrayRegion(boxes, 0, count * 3, rects.data());
        if (env->ExceptionCheck()) { env->ExceptionClear(); return; }
        env->CallStaticVoidMethod(access_, icons_, state, ids, places, boxes);
        if (env->ExceptionCheck()) env->ExceptionClear();
    }
    void reset(JNIEnv* env) {
        if (env && access_) env->DeleteGlobalRef(access_);
        access_ = nullptr;
        snapshot_ = item_ = potion_ = sprite_ = item_sprite_ = atlas_ = icons_ = block_item_ = nullptr;
        failed_ = false;
        failures_ = 0;
        buffer_.clear();
        entities_.clear();
        names_.clear();
        paths_.clear();
        potions_.clear();
        sprites_.clear();
        item_sprites_.clear();
        block_items_.clear();
        world_ = {};
        for (auto& view : atlas_views_) view = 0;
    }






    const OnyxEspWorld* frame(JNIEnv* env, double range, int initial_capacity, bool want_icons,
                              bool want_sight) {
        if (!access_ || !snapshot_ || failed_ || !env || env->ExceptionCheck()) return nullptr;
        if (!std::isfinite(range) || range <= 0 || initial_capacity <= 0) return nullptr;
        LocalFrame locals(env, 16);
        if (!locals) return nullptr;
        refresh_atlas(env);
        auto pair = static_cast<jobjectArray>(env->CallStaticObjectMethod(
            access_, snapshot_, static_cast<jdouble>(range), static_cast<jint>(initial_capacity),
            want_sight ? JNI_TRUE : JNI_FALSE));
        if (env->ExceptionCheck()) return give_up(env, "snapshot call failed");
        if (!pair) return nullptr;
        if (env->GetArrayLength(pair) != 3) return give_up(env, "malformed snapshot fields");
        auto data = static_cast<jdoubleArray>(env->GetObjectArrayElement(pair, 0));
        auto labels = static_cast<jobjectArray>(env->GetObjectArrayElement(pair, 1));
        auto display_labels = static_cast<jobjectArray>(env->GetObjectArrayElement(pair, 2));
        if (env->ExceptionCheck() || !data || !labels || !display_labels)
            return give_up(env, "malformed snapshot fields");
        const jsize length = env->GetArrayLength(data);
        if (length < header || (length - header) % stride) return give_up(env, "malformed snapshot");
        buffer_.resize(static_cast<size_t>(header));
        env->GetDoubleArrayRegion(data, 0, header, buffer_.data());
        if (env->ExceptionCheck()) return give_up(env, "unreadable snapshot header");
        const auto capacity = static_cast<jsize>((length - header) / stride);
        const double reported = buffer_[0];
        if (!std::isfinite(reported) || reported < 0 || reported > capacity)
            return give_up(env, "snapshot reported an impossible entity count");
        const auto count = static_cast<jsize>(reported);
        world_ = {};
        world_.struct_size = sizeof(OnyxEspWorld);
        for (int i = 0; i < 16; ++i) {
            if (!std::isfinite(buffer_[static_cast<size_t>(i) + 1])) return nullptr;
            world_.view_projection[i] = static_cast<float>(buffer_[static_cast<size_t>(i) + 1]);
        }
        entities_.clear();
        names_.clear();
        if (count) {
            buffer_.resize(static_cast<size_t>(header + count * stride));
            env->GetDoubleArrayRegion(data, header, count * stride, buffer_.data() + header);
            if (env->ExceptionCheck()) return give_up(env, "unreadable snapshot entities");
            entities_.reserve(static_cast<size_t>(count));
            names_.reserve(static_cast<size_t>(count));
            for (jsize i = 0; i < count; ++i) {
                const double* row = buffer_.data() + header + i * stride;
                bool finite = true;
                for (jsize field = 0; field < 7; ++field) finite = finite && std::isfinite(row[field]);
                if (!finite) continue;
                OnyxEspEntity entity{};
                entity.x = static_cast<float>(row[0]);
                entity.y = static_cast<float>(row[1]);
                entity.z = static_cast<float>(row[2]);
                entity.width = static_cast<float>(row[3]);
                entity.height = static_cast<float>(row[4]);
                entity.distance = static_cast<float>(row[5]);
                entity.flags = static_cast<unsigned>(row[6]);
                entity.health = reading(row[7]);
                entity.max_health = reading(row[8]);
                entity.absorption = reading(row[9]);
                entity.id = static_cast<int32_t>(row[stride - 1]);
                auto name = entity_label(text(env, labels, i), text(env, display_labels, i),
                                         (entity.flags & ONYX_BOX_LIVING) != 0);
                if (!name) continue;
                if (want_icons) fill_icons(env, row, entity);
                names_.push_back(std::move(*name));
                entities_.push_back(entity);
            }


            for (size_t i = 0; i < entities_.size() && i < names_.size(); ++i)
                entities_[i].name = names_[i].empty() ? nullptr : names_[i].c_str();
        }
        world_.entity_count = static_cast<uint32_t>(entities_.size());
        world_.entities = entities_.empty() ? nullptr : entities_.data();
        for (int i = 0; i < ONYX_ESP_ATLASES; ++i) world_.atlas_views[i] = atlas_views_[i];
        failures_ = 0;
        world_.valid = 1;
        return &world_;
    }





    bool block_icon(JNIEnv* env, const std::string& block, OnyxSprite& sprite, uint64_t& view) {
        if (!access_ || !block_item_ || block.empty() || !env || env->ExceptionCheck()) return false;
        LocalFrame locals(env, 8);
        if (!locals) return false;

        refresh_atlas(env);
        auto found = block_items_.find(block);
        if (found == block_items_.end()) {
            jstring name = env->NewStringUTF(block.c_str());
            if (!name || env->ExceptionCheck()) { env->ExceptionClear(); return false; }
            const jint id = env->CallStaticIntMethod(access_, block_item_, name);
            if (env->ExceptionCheck()) { env->ExceptionClear(); return false; }
            found = block_items_.emplace(block, static_cast<int>(id)).first;
        }
        if (found->second < 0) return false;
        const OnyxSprite resolved = item_sprite_of(env, found->second);
        if (!resolved.valid || resolved.atlas < 0 || resolved.atlas >= ONYX_ESP_ATLASES
            || !atlas_views_[resolved.atlas]) return false;
        sprite = resolved;
        view = atlas_views_[resolved.atlas];
        return true;
    }
private:


    static float reading(double value) {
        return std::isfinite(value) ? static_cast<float>(value) : -1.0f;
    }



    OnyxSprite slot_sprite(JNIEnv* env, const double* cells, std::string* out_path) {
        OnyxSprite sprite{};
        if (!std::isfinite(cells[0]) || cells[0] < 0) return sprite;
        const int id = static_cast<int>(cells[0]);
        if (out_path) *out_path = path_of(env, id);
        sprite = item_sprite_of(env, id);
        if (sprite.overlay && std::isfinite(cells[1]) && cells[1] >= 0)
            sprite.tint = static_cast<unsigned>(cells[1]) & 0xFFFFFFu;
        return sprite;
    }




    static int reading_at(const double* cells, int fallback) {
        return std::isfinite(cells[2]) && cells[2] >= 0 ? static_cast<int>(cells[2]) : fallback;
    }









    OnyxSprite item_sprite_of(JNIEnv* env, int id) {
        if (auto found = item_sprites_.find(id); found != item_sprites_.end()) return found->second;
        OnyxSprite sprite{};
        if (item_sprite_ && loaded()) sprite = read_sprite(env, item_sprite_, static_cast<jint>(id));
        if (!sprite.valid) return sprite;
        return item_sprites_.emplace(id, sprite).first->second;
    }
    void fill_icons(JNIEnv* env, const double* row, OnyxEspEntity& entity) {
        EspMaterial best = EspMaterial::None;
        for (int slot = 0; slot < ONYX_ESP_SLOTS; ++slot) {
            const double* cells = row + 10 + slot * slot_cells;
            std::string path;
            entity.armour[slot] = slot_sprite(env, cells, &path);



            if (slot < ONYX_ESP_ARMOUR_SLOTS && !path.empty()) {
                const EspMaterial material = esp_material_of(path);
                if (material > best) best = material;
                entity.protection = std::max(entity.protection, reading_at(cells, 0));
            }
        }
        if (const char* texture = esp_material_texture(best))
            entity.material = sprite_of(env, texture);



        const double* carried_cells = row + 10 + ONYX_ESP_SLOTS * slot_cells;
        std::string carried;
        entity.icon = slot_sprite(env, carried_cells, &carried);
        entity.kind = esp_item_of(carried);


        if (esp_items::bottled(carried)) {
            const int potion = reading_at(carried_cells, -1);
            if (potion >= 0) entity.kind = esp_items::brew(potion_of(env, potion));
        }
    }
    const std::string& path_of(JNIEnv* env, int id) { return name_of(env, paths_, item_, id); }
    const std::string& potion_of(JNIEnv* env, int id) { return name_of(env, potions_, potion_, id); }



    const std::string& name_of(JNIEnv* env, std::unordered_map<int, std::string>& cache,
                               jmethodID method, int id) {
        static const std::string nothing;
        if (auto found = cache.find(id); found != cache.end()) return found->second;
        if (!method) return nothing;
        auto value = static_cast<jstring>(
            env->CallStaticObjectMethod(access_, method, static_cast<jint>(id)));
        if (env->ExceptionCheck()) { env->ExceptionClear(); return nothing; }
        std::string path;
        if (value) {
            if (const char* chars = env->GetStringUTFChars(value, nullptr)) {
                path = chars;
                env->ReleaseStringUTFChars(value, chars);
            }
            env->DeleteLocalRef(value);
        }
        return cache.emplace(id, std::move(path)).first->second;
    }
    OnyxSprite sprite_of(JNIEnv* env, const std::string& texture) {
        if (auto found = sprites_.find(texture); found != sprites_.end()) return found->second;
        OnyxSprite sprite{};
        if (sprite_ && loaded()) {
            jstring name = env->NewStringUTF(texture.c_str());
            if (name && !env->ExceptionCheck()) {
                sprite = read_sprite(env, sprite_, name);
                env->DeleteLocalRef(name);
            } else env->ExceptionClear();
        }



        if (!sprite.valid) return sprite;
        return sprites_.emplace(texture, sprite).first->second;
    }




    template <class Arg>
    OnyxSprite read_sprite(JNIEnv* env, jmethodID method, Arg argument) {
        OnyxSprite sprite{};
        auto value = static_cast<jdoubleArray>(env->CallStaticObjectMethod(access_, method, argument));
        if (env->ExceptionCheck()) { env->ExceptionClear(); return sprite; }
        if (!value) return sprite;
        if (env->GetArrayLength(value) >= 12) {
            jdouble cells[12]{};
            env->GetDoubleArrayRegion(value, 0, 12, cells);
            if (env->ExceptionCheck()) env->ExceptionClear();
            else {
                bool finite = true;
                for (double cell : cells) finite = finite && std::isfinite(cell);
                if (finite && cells[8] > 0) {
                    sprite.u0 = static_cast<float>(cells[0]);
                    sprite.v0 = static_cast<float>(cells[1]);
                    sprite.u1 = static_cast<float>(cells[2]);
                    sprite.v1 = static_cast<float>(cells[3]);
                    sprite.overlay_u0 = static_cast<float>(cells[4]);
                    sprite.overlay_v0 = static_cast<float>(cells[5]);
                    sprite.overlay_u1 = static_cast<float>(cells[6]);
                    sprite.overlay_v1 = static_cast<float>(cells[7]);
                    sprite.tint = 0xFFFFFFu;
                    sprite.valid = 1;
                    sprite.overlay = cells[9] > 0 ? 1 : 0;
                    const int atlas = static_cast<int>(cells[10]);
                    sprite.atlas = atlas >= 0 && atlas < ONYX_ESP_ATLASES ? atlas : ONYX_ESP_ATLAS_ITEMS;


                    sprite.model = cells[11] > 0 ? 1 : 0;
                }
            }
        }
        env->DeleteLocalRef(value);
        return sprite;
    }
    bool loaded() const {
        for (uint64_t view : atlas_views_) if (view) return true;
        return false;
    }
    std::string text(JNIEnv* env, jobjectArray labels, jsize index) {
        std::string value;
        if (index >= env->GetArrayLength(labels)) return value;
        auto label = static_cast<jstring>(env->GetObjectArrayElement(labels, index));
        if (env->ExceptionCheck()) { env->ExceptionClear(); return value; }
        if (!label) return value;
        if (const char* chars = env->GetStringUTFChars(label, nullptr)) {
            value = strip_formatting(chars);
            env->ReleaseStringUTFChars(label, chars);
        }
        env->DeleteLocalRef(label);
        return value;
    }


    void refresh_atlas(JNIEnv* env) {
        if (!atlas_) return;
        auto handles = static_cast<jlongArray>(env->CallStaticObjectMethod(access_, atlas_));
        if (env->ExceptionCheck()) { env->ExceptionClear(); return; }
        uint64_t views[ONYX_ESP_ATLASES]{};
        if (handles) {
            const jsize length = env->GetArrayLength(handles);
            if (length >= ONYX_ESP_ATLASES) {
                jlong cells[ONYX_ESP_ATLASES]{};
                env->GetLongArrayRegion(handles, 0, ONYX_ESP_ATLASES, cells);
                if (env->ExceptionCheck()) env->ExceptionClear();
                else for (int i = 0; i < ONYX_ESP_ATLASES; ++i) views[i] = static_cast<uint64_t>(cells[i]);
            }
            env->DeleteLocalRef(handles);
        }
        bool moved = false;
        for (int i = 0; i < ONYX_ESP_ATLASES; ++i) moved = moved || views[i] != atlas_views_[i];
        if (moved) {

            sprites_.clear();
            item_sprites_.clear();
            for (int i = 0; i < ONYX_ESP_ATLASES; ++i) atlas_views_[i] = views[i];
        }
    }






    static constexpr int tolerated_failures = 60;
    const OnyxEspWorld* give_up(JNIEnv* env, const char* reason) {
        if (env->ExceptionCheck()) {
            if (!failures_) env->ExceptionDescribe();
            env->ExceptionClear();
        }
        if (!failures_) std::fprintf(stderr, "[onyx] ESP snapshot failed: %s\n", reason);
        if (++failures_ >= tolerated_failures) {
            failed_ = true;
            std::fprintf(stderr, "[onyx] ESP disabled for this session: %s\n", reason);
        }
        return nullptr;
    }
};
}
