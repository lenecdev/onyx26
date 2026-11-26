#pragma once
#include "game_api.hpp"
#include "random.hpp"
#include "modules/deposit.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace onyx::gameplay {



struct Deposit {
    enum class Phase { Idle, Aiming, Opening, Clicking, Closing, Done };
    using Pos = std::array<int, 3>;
    DepositSnapshot config;
    Phase phase = Phase::Idle;
    int wait{}, containerId = -1;
    int clicks{}, lastClicked = -1, repeats{};






    int sentSync = -1, stalled{};
    static constexpr int stallTicks = 6;
    std::optional<Pos> target;


    std::optional<Pos> scrolled, lastAim;
    int lastSlot = -1;
    Random random;

    void configure(DepositSnapshot next) {
        if (next.epoch != config.epoch) reset();
        config = next;
    }
    void reset() { phase = Phase::Idle; wait = 0; containerId = -1; clicks = 0; lastClicked = -1; repeats = 0; sentSync = -1; stalled = 0; target.reset(); scrolled.reset(); }

    bool owns() const { return phase != Phase::Idle && phase != Phase::Done; }

    int sample(int lo, int hi) {
        if (lo > hi) std::swap(lo, hi);
        return std::min(hi, lo + static_cast<int>(std::floor(random.unitDouble() * (hi - lo + 1))));
    }
    std::optional<Pos> aimed(Api& g, jobject& hit) {
        hit = g.call("dpTarget", config.containers);
        if (!hit) return std::nullopt;
        auto pos = g.call("scHitPos", hit);
        return Pos{g.call<int>("scX", pos), g.call<int>("scY", pos), g.call<int>("scZ", pos)};
    }




    void watch(Api& g, jobject player, const std::optional<Pos>& aim) {
        const int slot = g.call<int>("dpSlot", player);
        const bool wheeled = g.call<int>("dpWheel") > 0;
        if (aim != lastAim) scrolled.reset();
        else if (aim && (wheeled || (lastSlot >= 0 && slot != lastSlot))) scrolled = aim;
        lastAim = aim; lastSlot = slot;
    }
    bool allowed(const std::optional<Pos>& aim) const { return !config.scroll || (aim && scrolled == aim); }


    bool follow(Api& g, jobject player) {
        const int now = g.call<int>("dpMenu", player);
        if (now < 0) { phase = Phase::Done; return false; }
        containerId = now;
        return true;
    }
    void finish(Api& g, jobject player) {
        if ((config.close || config.silent) && g.call<int>("dpMenu", player) == containerId) {
            phase = Phase::Closing; wait = sample(config.closeMin, config.closeMax);
        } else phase = Phase::Done;
    }

    void tick(Api& g, jobject player, bool busy) {

        const bool waiting = config.enabled && config.scroll && player && !busy && !owns();
        g.call<void>("dpArm", waiting ? config.containers : 0, config.items);

        g.call<void>("dpLock", config.enabled && player && owns());

        g.call<void>("dpSilent", config.enabled && config.silent && player && owns());


        if (player && !owns() && g.call<bool>("dpSilentOpen", player)) g.call<void>("dpClose", player);
        if (!config.enabled || !player) { if (phase != Phase::Idle) reset(); lastAim.reset(); lastSlot = -1; return; }
        jobject hit{};
        switch (phase) {
        case Phase::Done:
        case Phase::Idle: {
            if (g.call<bool>("screenOpen")) { lastAim.reset(); return; }
            auto now = aimed(g, hit);
            if (config.scroll) watch(g, player, now);


            if (phase == Phase::Done) {
                if (now == target && !(config.scroll && allowed(now))) return;
                const auto keep = scrolled;
                reset();
                scrolled = keep;
            }
            if (busy || !now || !allowed(now) || !g.call<bool>("dpHasResources", player, config.items)) return;
            target = now;
            scrolled.reset();
            phase = Phase::Aiming; wait = sample(config.openMin, config.openMax);
            [[fallthrough]];
        }
        case Phase::Aiming: {
            if (busy || g.call<bool>("screenOpen")) { reset(); return; }
            auto now = aimed(g, hit);
            if (now != target) { reset(); return; }
            if (wait-- > 0) return;
            auto hand = g.call("mainHand");

            sentSync = g.call<int>("dpSyncCount");
            auto result = g.call("useOn", player, hit, hand);
            if (g.call<bool>("success", result) && g.call<bool>("clientSwing", result)) g.call<void>("swing", player, hand);


            phase = Phase::Opening; wait = 60;
            return;
        }
        case Phase::Opening: {
            containerId = g.call<int>("dpMenu", player);
            if (containerId >= 0) { phase = Phase::Clicking; wait = sample(config.clickMin, config.clickMax); return; }
            if (wait-- <= 0) phase = Phase::Done;
            return;
        }
        case Phase::Clicking: {
            if (!follow(g, player)) return;
            if (wait-- > 0) return;
            const int synced = g.call<int>("dpSyncCount");
            if (clicks == 0 && synced == sentSync && ++stalled < stallTicks) return;
            stalled = 0;
            const int slot = g.call<int>("dpNextSlot", player, config.items);


            repeats = slot == lastClicked ? repeats + 1 : 0;
            lastClicked = slot;
            if (slot < 0 || repeats >= 3 || ++clicks > 40 || !g.call<bool>("dpQuickMove", player, containerId, slot)) {
                finish(g, player); return;
            }
            wait = sample(config.clickMin, config.clickMax);
            return;
        }
        case Phase::Closing: {
            if (!follow(g, player)) return;
            if (wait-- > 0) return;
            g.call<void>("dpClose", player);
            phase = Phase::Done;
            return;
        }
        }
    }
};
}
