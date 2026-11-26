#pragma once
#include "modules/glow.hpp"
#include <array>
#include <atomic>

namespace onyx {












struct GlowState {
    std::atomic<unsigned> targets{0};
    std::array<std::atomic<unsigned>, glow_groups> colors{};
    std::atomic<unsigned> friend_color{0};




    std::atomic<bool> owns{false};

    void publish(const GlowSnapshot& glow) {
        const bool on = glow.active();
        targets.store(on ? glow.targets : 0u, std::memory_order_relaxed);
        for (size_t i = 0; i < glow_groups; ++i)
            colors[i].store(on ? glow.packed(static_cast<GlowGroup>(i)) : 0u,
                            std::memory_order_relaxed);
        friend_color.store(on ? glow.packed_friend() : 0u, std::memory_order_relaxed);
        owns.store(on, std::memory_order_relaxed);
    }
    void forget() {
        targets.store(0, std::memory_order_relaxed);
        for (auto& color : colors) color.store(0, std::memory_order_relaxed);
        friend_color.store(0, std::memory_order_relaxed);
        owns.store(false, std::memory_order_relaxed);
    }



    unsigned color_for(unsigned flags, unsigned stock) const {
        const unsigned mask = targets.load(std::memory_order_relaxed);
        if (!mask) return stock;
        GlowGroup group{};
        if (!glow_group(flags, group)) return stock;

        if (flags & ONYX_BOX_FRIEND) {
            constexpr unsigned players = 1u << static_cast<unsigned>(GlowGroup::Enemy)
                                       | 1u << static_cast<unsigned>(GlowGroup::Team);
            if (!(mask & players)) return stock;
            const unsigned packed = friend_color.load(std::memory_order_relaxed);
            return packed ? packed : stock;
        }
        const auto bit = static_cast<unsigned>(group);
        if (!(mask & (1u << bit))) return stock;
        const unsigned packed = colors[bit].load(std::memory_order_relaxed);
        return packed ? packed : stock;
    }
};
}
