#pragma once
#include "click_synth.hpp"
#include "game_api.hpp"
#include "random.hpp"
#include "modules/hitsound.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace onyx::gameplay {









struct HitSound {
    static constexpr std::int64_t decayNanos = 150'000'000;
    static constexpr int pool = 6;

    static constexpr std::int64_t confirmNanos = 1'500'000'000;


    static constexpr double attackSoundReach = 3 * 3;
    HitSoundSnapshot config;
    Random random;
    std::int64_t last{};
    float density{};
    bool played{};


    jlong context{};
    bool broken{};
    std::array<int, pool> sources{};
    std::array<std::array<int, click::variants>, click::sounds> buffers{};
    int next{}, lastVariant = -1;



    struct Pending { int entity = -1; std::int64_t at{}; };



    struct Struck { int entity = -1; std::int64_t any{}, aura{}; bool byAura{}; };
    static constexpr std::int64_t muteNanos = 1'000'000'000;

    static constexpr double hurtSoundReach = 2.5 * 2.5;
    std::array<Struck, 8> struck{};
    int striking{};
    bool legacy{};
    std::array<Pending, 8> pending{};
    int waiting{};

    static bool synthesized(int sound) { return sound < click::sounds; }
    void configure(Api& g, HitSoundSnapshot next) {
        if (!next.enabled || !next.confirmed) { pending = {}; waiting = 0; }
        if (!next.enabled || !next.tracksHits()) { struck = {}; striking = 0; }
        if (!next.enabled) { played = false; density = 0; }
        config = next;
        if (waiting || striking) {
            const auto now = g.call<jlong>("nanoTime");
            expire(now); forgetStruck(now);
        }

        if (config.enabled && synthesized(config.sound)) prepare(g);
    }
    void forget() { context = 0; broken = false; sources = {}; buffers = {}; next = 0; lastVariant = -1; }
    bool prepare(Api& g) {
        try {
            const jlong current = g.call<jlong>("alContext");


            if (current != context || (sources[0] && !g.call<bool>("alOwned", sources[0]))) {
                forget();
                context = current;
            }
            if (!context || broken) return false;
            auto& set = buffers[config.sound];
            for (int v = 0; v < click::variants; ++v) {
                if (set[v]) continue;
                const auto pcm = click::render(config.sound, v);
                jshortArray array = g.env->NewShortArray(static_cast<jsize>(pcm.size())); check(g.env);
                g.env->SetShortArrayRegion(array, 0, static_cast<jsize>(pcm.size()), pcm.data());
                set[v] = g.call<int>("alBuffer", static_cast<jobject>(array), click::rate);
                g.env->DeleteLocalRef(array);
                if (!set[v]) { broken = true; return false; }
            }
            for (auto& source : sources)
                if (!source && !(source = g.call<int>("alSource"))) { broken = true; return false; }
            return true;
        } catch (const JavaError&) {

            std::fprintf(stderr, "[onyx] HitSound: OpenAL unavailable, synthesized sounds disabled.\n");
            broken = true;
            return false;
        }
    }




    void swung(Api& g, int entity, std::int64_t now, bool aura) {
        if (!config.enabled) return;
        attacked(entity, now, aura);
        if (aura == config.all) return;
        if (!config.confirmed) { play(g, now); return; }
        expire(now);
        Pending* slot = nullptr;
        for (auto& entry : pending) if (entry.entity == entity) slot = &entry;
        for (auto& entry : pending) if (!slot && entry.entity < 0) slot = &entry;
        if (!slot) slot = &*std::min_element(pending.begin(), pending.end(), [](auto& a, auto& b) { return a.at < b.at; });
        if (slot->entity < 0) ++waiting;
        *slot = {entity, now};
    }

    bool listening() const { return config.enabled && config.confirmed && waiting > 0; }

    bool inspecting() const { return listening() || (config.enabled && config.tracksHits() && striking > 0); }

    void attacked(int entity, std::int64_t now, bool aura) {
        if (!config.tracksHits()) return;
        forgetStruck(now);
        Struck* slot = nullptr;
        for (auto& entry : struck) if (entry.entity == entity) slot = &entry;
        for (auto& entry : struck) if (!slot && entry.entity < 0) slot = &entry;
        if (!slot) slot = &*std::min_element(struck.begin(), struck.end(), [](auto& a, auto& b) { return a.any < b.any; });
        if (slot->entity != entity) { if (slot->entity < 0) ++striking; *slot = {entity}; }
        slot->any = now;
        if (aura) { slot->aura = now; slot->byAura = true; }
    }


    bool muted(const Struck& entry, std::int64_t now) const {
        if (entry.entity < 0) return false;
        if (config.all) return now - entry.any <= muteNanos;
        return entry.byAura && now - entry.aura <= muteNanos;
    }


    bool received(Api& g, jobject player, jobject packet, jobject listener) {
        const bool waiting = listening(), silencing = config.removeHurt && striking > 0;
        if (waiting || silencing) {
            if (const int victim = g.call<int>("damagedEntity", packet); victim >= 0) {
                const auto now = g.call<jlong>("nanoTime");



                if (waiting) {
                    const int cause = g.call<int>("damageCause", packet);
                    if ((cause == g.call<int>("id", player) || (cause < 0 && g.call<int>("damageKind", packet) != 0))
                        && settle(victim, now)) play(g, now);
                }


                if (silencing && struckBy(victim, now))
                    return g.call<bool>("replaySilenced", packet, listener, victim);
                return false;
            }
        }
        const int kind = g.call<int>("soundKind", packet);
        if (kind == 0 || kind == 4) return false;
        const auto now = g.call<jlong>("nanoTime");
        if (kind <= 2) {

            const double distance = g.call<double>("soundDistance", packet, g.call<int>("id", player));
            if (distance < 0 || distance > attackSoundReach) return false;
            if (waiting && kind == 2 && settle(-1, now)) play(g, now);
            if (!config.mute) return false;
            for (const auto& entry : struck) if (muted(entry, now)) return true;
            return false;
        }





        if (!config.removeHurt && !(config.mute && legacy)) return false;
        for (const auto& entry : struck) {
            if (!muted(entry, now)) continue;
            const double distance = g.call<double>("soundDistance", packet, entry.entity);
            if (distance >= 0 && distance <= hurtSoundReach) return true;
        }
        return false;
    }
    bool struckBy(int entity, std::int64_t now) const {
        for (const auto& entry : struck) if (entry.entity == entity && muted(entry, now)) return true;
        return false;
    }
    void forgetStruck(std::int64_t now) {
        for (auto& entry : struck)
            if (entry.entity >= 0 && now - entry.any > muteNanos) { entry = {}; --striking; }
    }


    void expire(std::int64_t now) {
        for (auto& entry : pending)
            if (entry.entity >= 0 && now - entry.at > confirmNanos) { entry = {}; --waiting; }
    }

    bool settle(int entity, std::int64_t now) {
        bool live = false;
        for (auto& entry : pending) {
            if (entry.entity < 0 || (entity >= 0 && entry.entity != entity)) continue;
            live = live || now - entry.at <= confirmNanos;
            entry = {};
            --waiting;
        }
        return live;
    }
    void play(Api& g, std::int64_t now) {
        if (config.volume <= 0) return;
        const std::int64_t gap = played ? now - last : decayNanos * 16;
        if (played && gap < static_cast<std::int64_t>(config.delayMs) * 1'000'000) return;
        density = played ? density * std::exp(-static_cast<float>(gap) / decayNanos) + 1 : 1;
        last = now; played = true;
        const float volume = config.volume / (config.soften ? std::sqrt(density) : 1.f);
        const float pitch = std::clamp(config.pitch * (1 + random.triangle(config.variation)), .5f, 2.f);
        if (!synthesized(config.sound)) { g.call<void>("hitSound", config.sound - click::sounds, pitch, volume); return; }
        if (!prepare(g)) return;

        int variant = static_cast<int>(random.unitFloat() * (click::variants - 1));
        if (variant >= lastVariant) ++variant;
        lastVariant = variant;
        try { g.call<void>("alPlay", sources[next], buffers[config.sound][variant], volume * g.call<float>("uiVolume"), pitch); }
        catch (const JavaError&) { broken = true; return; }
        next = (next + 1) % pool;
    }

    void release(Api& g) {
        try {
            if (context && g.call<jlong>("alContext") == context) {
                for (int source : sources) if (source) g.call<void>("alDeleteSource", source);
                for (const auto& set : buffers) for (int buffer : set) if (buffer) g.call<void>("alDeleteBuffer", buffer);
            }
        } catch (const JavaError&) {}
        forget();
    }
};
}
