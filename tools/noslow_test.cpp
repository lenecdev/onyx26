#include "gameplay/noslow.hpp"
#include "modules/config.hpp"
#include <cassert>
#include <iostream>

using onyx::gameplay::NoSlow;
using Source = onyx::NoSlowModule::Source;

void decisions() {
    NoSlow off;
    assert(!off.on(Source::Water) && !off.skipsStuck(1) && !off.skipsSpeed(1));
    NoSlow all;
    all.configure({true, 0x3ff});
    for (std::uint32_t bit = 1; bit <= Source::Bubbles; bit <<= 1) assert(all.on(bit));
    assert(all.skipsStuck(1) && all.skipsStuck(2) && all.skipsStuck(3) && !all.skipsStuck(0));
    assert(all.skipsSpeed(1) && all.skipsSpeed(2) && !all.skipsSpeed(0));

    NoSlow webs;
    webs.configure({true, Source::Cobweb | Source::Honey});
    assert(webs.skipsStuck(1) && !webs.skipsStuck(2) && !webs.skipsStuck(3));
    assert(!webs.skipsSpeed(1) && webs.skipsSpeed(2));
    assert(!webs.on(Source::Water) && webs.on(Source::Honey));
    webs.reset();
    assert(!webs.on(Source::Cobweb));

    assert(NoSlow::waterEfficiency(0, true) == 1 && NoSlow::waterEfficiency(0, false) == 2);
    assert(NoSlow::waterEfficiency(1, false) == 2 && NoSlow::waterEfficiency(3, true) == 3);

    assert(NoSlow::lavaSpeed(.02f, .13f) == .13f && NoSlow::lavaSpeed(.02f, .01f) == .02f);
}

void settings() {
    onyx::ModuleManager modules;
    auto& module = static_cast<onyx::NoSlowModule&>(modules.add(std::make_unique<onyx::NoSlowModule>()));
    assert(module.id == "noslow" && module.category == onyx::Category::Movement);
    auto s = module.snapshot();
    assert(!s.enabled && s.mask == 0x3ff);
    const auto& ignore = module.setting<onyx::MultiSelectSetting>("ignore");
    assert(ignore.options().size() == 10 && ignore.options()[0] == "Water" && ignore.options()[9] == "Bubble columns");
    module.setting<onyx::MultiSelectSetting>("ignore").set(0, false);
    module.setting<onyx::MultiSelectSetting>("ignore").set(8, false);
    s = module.snapshot();
    assert(!(s.mask & Source::Water) && !(s.mask & Source::Currents) && (s.mask & Source::Lava));

    const auto saved = onyx::serialize_config(modules);
    onyx::ModuleManager again;
    auto& copy = static_cast<onyx::NoSlowModule&>(again.add(std::make_unique<onyx::NoSlowModule>()));
    assert(onyx::apply_config(again, saved).empty());
    assert(copy.snapshot().mask == s.mask);
    module.set_enabled(true);
    assert(module.snapshot().enabled);
}

int main() {
    decisions();
    settings();
    std::cout << "NoSlow tests passed\n";
}
