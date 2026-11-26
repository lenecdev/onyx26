#include "gameplay/lag.hpp"
#include "onyx/jni.hpp"
#include "modules/backtrack.hpp"
#include "modules/config.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>

using namespace onyx;
using namespace onyx::gameplay;

namespace {


struct Env {
    JNIEnv* env;
    jclass fixture;
    Bindings bindings;
    lag::Runtime lag;
    explicit Env(JNIEnv* e) : env(e) {
        fixture = env->FindClass("LagFixture"); check(env); assert(fixture);
        bindings.type = fixture;
    }
    Api api() { return Api{env, bindings}; }
    void flag(const char* name, bool v) {
        auto f = env->GetStaticFieldID(fixture, name, "Z"); check(env);
        env->SetStaticBooleanField(fixture, f, v); check(env);
    }
    void flag(const char* name, int v) {
        auto f = env->GetStaticFieldID(fixture, name, "I"); check(env);
        env->SetStaticIntField(fixture, f, v); check(env);
    }
    void time(jlong ns) {
        auto f = env->GetStaticFieldID(fixture, "now", "J"); check(env);
        env->SetStaticLongField(fixture, f, ns); check(env);
    }
    jobject entity(const char* which) {
        auto f = env->GetStaticFieldID(fixture, which, "LLagFixture$Ent;"); check(env);
        auto e = env->GetStaticObjectField(fixture, f); check(env);
        return e;
    }
    void entityField(const char* which, const char* field, double v) {
        auto e = entity(which);
        auto cls = env->GetObjectClass(e);
        auto f = env->GetFieldID(cls, field, "D"); check(env);
        env->SetDoubleField(e, f, v); check(env);
    }
    void entityField(const char* which, const char* field, bool v) {
        auto e = entity(which);
        auto cls = env->GetObjectClass(e);
        auto f = env->GetFieldID(cls, field, "Z"); check(env);
        env->SetBooleanField(e, f, v); check(env);
    }
    std::u16string events() {
        auto f = env->GetStaticFieldID(fixture, "events", "Ljava/lang/String;"); check(env);
        return api().string(env->GetStaticObjectField(fixture, f));
    }
    void clearEvents() {
        auto f = env->GetStaticFieldID(fixture, "events", "Ljava/lang/String;"); check(env);
        env->SetStaticObjectField(fixture, f, env->NewStringUTF("")); check(env);
    }
    void reset() {
        lag.drop(env);
        lag = lag::Runtime{};
        auto g = api();
        lag.player.reset(env, g.call("player"));
        lag.deps.player = lag.player.value;
        lag.deps.playerId = g.call<int>("id", lag.player.value);
        lag.deps.isFriend = [](Api&, jobject) { return false; };
        lag.deps.isTeammate = [](Api&, jobject) { return false; };
        flag("enemyPresent", false); flag("single", false); flag("screen", false);
        flag("mayfly", false); flag("adventure", false); flag("itemKind", 0);
        time(0);
        clearEvents();
    }
    jobject packet(const char* kind) {
        auto m = env->GetStaticMethodID(fixture, "pkt", "(Ljava/lang/String;)LLagFixture$Pkt;"); check(env);
        auto r = env->CallStaticObjectMethod(fixture, m, env->NewStringUTF(kind)); check(env); return r;
    }
    jobject move(int id, double x, double y, double z, bool abs) {
        auto m = env->GetStaticMethodID(fixture, "move", "(IDDDZ)LLagFixture$Pkt;"); check(env);
        auto r = env->CallStaticObjectMethod(fixture, m, id, x, y, z, abs); check(env); return r;
    }
    void enemyAt(double x) { entityField("ENEMY", "x", x); }
};

BacktrackSnapshot backtrackOn() { BacktrackSnapshot s; s.enabled = true; s.epoch = 1; return s; }

void backtrack(Env& t) {
    auto g = t.api();
    auto conn = g.call("connection");
    t.reset();
    t.flag("enemyPresent", true);
    t.enemyAt(3.5);
    lag::Runtime& lag = t.lag;
    lag.configure(g, backtrackOn());
    lag.tick(g);
    assert(lag.backtrack.ready && lag.backtrack.target.value);

    assert(lag.receive(g, t.move(7, 0.6, 0, 0, false), conn));
    assert(lag.backtrack.holding);
    assert(lag.receive(g, t.packet("other"), conn));
    assert(!lag.receive(g, t.packet("chat"), conn));
    assert(!lag.receive(g, t.packet("health"), conn));
    assert(t.events().empty());
    lag.tick(g); lag.tick(g); lag.tick(g);
    assert(t.events().empty());
    lag.tick(g);
    assert(t.events() == u"replay:entitymove,replay:other,");

    assert(lag.receive(g, t.move(7, 0.6, 0, 0, false), conn));
    assert(lag.backtrack.holding);
    t.clearEvents();
    assert(!lag.receive(g, t.packet("position"), conn));
    assert(!lag.backtrack.holding);
    assert(t.events() == u"replay:entitymove,");

    t.reset(); t.flag("enemyPresent", true); t.enemyAt(3.5);
    lag.configure(g, backtrackOn());
    lag.tick(g);
    assert(lag.receive(g, t.move(7, 0.6, 0, 0, false), conn));
    assert(lag.backtrack.holding);
    t.clearEvents();
    assert(!lag.receive(g, t.move(7, -1.5, 0, 0, false), conn));
    assert(!lag.backtrack.holding);
    assert(t.events() == u"replay:entitymove,");

    t.reset(); t.flag("enemyPresent", true); t.enemyAt(3.5);
    BacktrackSnapshot moves = backtrackOn(); moves.onlyMovement = true;
    lag.configure(g, moves);
    lag.tick(g);
    assert(lag.receive(g, t.move(7, 0.6, 0, 0, false), conn));
    assert(!lag.receive(g, t.packet("other"), conn));
    assert(lag.receive(g, t.move(7, 0.6, 0, 0, false), conn));
}

}

int main(int argc, char** argv) {
    assert(argc == 2);

    {
        ModuleManager modules;
        auto& backtrack = static_cast<BacktrackModule&>(modules.add(std::make_unique<BacktrackModule>()));
        assert(backtrack.category == Category::Player);
        assert(backtrack.snapshot().delay == 150 && std::abs(backtrack.snapshot().distanceMin - 2.7) < 1e-9
            && std::abs(backtrack.snapshot().distanceMax - 5) < 1e-9 && backtrack.snapshot().flushOnDamage);
        backtrack.set_enabled(true);
        backtrack.setting<NumberSetting>("delay").set(300);
        backtrack.setting<BooleanSetting>("only_movement").value = true;
        backtrack.bind.set(66);
        ModuleManager restored;
        restored.add(std::make_unique<BacktrackModule>());
        assert(apply_config(restored, serialize_config(modules)).empty());
        auto* bt = static_cast<BacktrackModule*>(restored.find("backtrack"));
        assert(bt->enabled() && bt->snapshot().delay == 300 && bt->snapshot().onlyMovement
            && bt->bind.matches(66));
    }
    std::string cp = std::string("-Djava.class.path=") + argv[1];
    JavaVMOption options[]{{cp.data(), nullptr}, {const_cast<char*>("-Xcheck:jni"), nullptr}};
    JavaVMInitArgs args{}; args.version = JNI_VERSION_1_8; args.nOptions = 2; args.options = options;
    JavaVM* vm{}; JNIEnv* env{};
    assert(JNI_CreateJavaVM(&vm, reinterpret_cast<void**>(&env), &args) == JNI_OK);
    try {
        Env t(env);
        backtrack(t);

        auto access = env->FindClass("dev/onyx/bridge/GameAccess"); check(env); assert(access);
        for (const auto& [key, id] : t.bindings.methods) {
            const auto split = key.find('(');
            assert(env->GetStaticMethodID(access, key.substr(0, split).c_str(), key.substr(split).c_str()));
            check(env);
        }
    } catch (const JavaError& e) { env->Throw(e.error.get()); env->ExceptionDescribe(); return 1; }
    assert(!env->ExceptionCheck());
    assert(vm->DestroyJavaVM() == JNI_OK);
    std::cout << "PASS: Backtrack moving-away hold lifecycle\n";
}
