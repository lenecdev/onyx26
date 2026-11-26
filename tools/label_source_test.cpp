#include "esp_source.hpp"
#include "menu_input.hpp"
#include <cassert>
#include <cstring>
#include <iostream>

int main(int argc, char** argv) {
    assert(argc == 2);
    std::string classpath = std::string("-Djava.class.path=") + argv[1];
    JavaVMOption option{classpath.data(), nullptr};
    JavaVMInitArgs args{};
    args.version = JNI_VERSION_1_8;
    args.nOptions = 1;
    args.options = &option;
    JavaVM* vm{};
    JNIEnv* env{};
    assert(JNI_CreateJavaVM(&vm, reinterpret_cast<void**>(&env), &args) == JNI_OK);
    auto fixture = env->FindClass("LabelSnapshotFixture");
    assert(fixture && !env->ExceptionCheck());
    auto mode = env->GetStaticFieldID(fixture, "mode", "I");
    assert(mode && !env->ExceptionCheck());
    {
        onyx::EspSource esp;
        esp.init(env, fixture);

        env->SetStaticIntField(fixture, mode, -1);
        for (int i = 0; i < 65; ++i) assert(!esp.frame(env, 64, 100, false, false));
        env->SetStaticIntField(fixture, mode, 0);
        const auto* world = esp.frame(env, 64, 100, false, false);
        assert(world && world->valid && world->entity_count == 4);


        assert(world->entities[0].id == 2 && std::strcmp(world->entities[0].name, "Player_123") == 0);
        assert(world->entities[1].id == 3 && std::strcmp(world->entities[1].name, "Игрок") == 0);
        assert(world->entities[2].id == 4 && std::strcmp(world->entities[2].name, "[NPC] Sword") == 0);

        assert(world->entities[3].id == 5 && std::strcmp(world->entities[3].name, "Zombie") == 0);
        assert(onyx::box_kind(world->entities[3].flags) == onyx::BoxKind::Hostile);


        for (int count : {128, 129, 1024, 1025}) {
            env->SetStaticIntField(fixture, mode, count);
            for (bool icons : {false, true}) {
                world = esp.frame(env, 64, onyx::esp_initial_capacity, icons, false);
                assert(world && world->valid && world->entity_count == unsigned(count - 1));
                for (int i = 0; i < count - 2; ++i) {
                    const auto& item = world->entities[i];
                    assert(item.id == i + 2);
                    assert(std::string(item.name) == "Item_" + std::to_string(i + 1));
                }
                const auto& zombie = world->entities[world->entity_count - 1];
                assert(zombie.id == count && std::strcmp(zombie.name, "Zombie") == 0);
                assert(onyx::box_kind(zombie.flags) == onyx::BoxKind::Hostile);
                assert(zombie.health == 15 && zombie.max_health == 20);
                assert(bool(zombie.armour[4].valid) == icons);
                for (int slot : {0, 1, 2, 3, 5}) assert(!zombie.armour[slot].valid);
                assert(!env->ExceptionCheck());
            }
        }
        env->SetStaticIntField(fixture, mode, 0);
        world = esp.frame(env, 64, onyx::esp_initial_capacity, false, false);
        assert(world && world->entity_count == 4);
        assert(std::strcmp(world->entities[3].name, "Zombie") == 0);
        esp.reset(env);

        onyx::MenuInput input;
        input.init_screen(env, fixture);

        auto target = input.target(env, fixture, .2f);
        assert(!target.valid && !target.texture_view);
        env->SetStaticIntField(fixture, mode, 1);
        target = input.target(env, fixture, .2f);
        assert(target.valid && target.id == 2 && target.texture_view == 101);
        assert(std::strcmp(target.name, "Player_123") == 0);

        assert(target.face_u0 == .625f && target.face_v0 == .375f);
        assert(target.face_u1 == .75f && target.face_v1 == .625f && target.face_aspect == .5f);
        assert(target.absorption == 2 && target.self_health == 18 && target.self_max_health == 20);
        env->SetStaticIntField(fixture, mode, 0);
        target = input.target(env, fixture, .2f);


        assert(!target.valid && target.id == 2 && target.texture_view == 101);
        input.forget_target();
        target = input.target(env, fixture, .2f);
        assert(!target.valid && !target.texture_view);
        env->SetStaticIntField(fixture, mode, 2);
        target = input.target(env, fixture, .2f);
        assert(target.valid && std::strcmp(target.name, "Игрок") == 0);
        env->SetStaticIntField(fixture, mode, -1);
        target = input.target(env, fixture, 0);
        assert(!target.valid && !target.texture_view);
        input.reset();
    }
    assert(!env->ExceptionCheck());
    env->DeleteLocalRef(fixture);
    assert(vm->DestroyJavaVM() == JNI_OK);
    std::cout << "PASS: ESP and TargetHUD JNI label filtering, crowded snapshots, held swords, UTF-8 names, portrait faces and target transitions\n";
}
