#include "hypixel_gui/buyer.hpp"
#include <algorithm>
#include <cstdarg>
#include <cstdio>

namespace onyx::hypixel_gui {
namespace {
int resource_index(Currency currency) {
    switch (currency) {
    case Currency::Iron: return 0;
    case Currency::Gold: return 1;
    case Currency::Diamond: return 2;
    case Currency::Emerald: return 3;
    default: return -1;
    }
}


const Card* live_card(const View& view, const std::string& key, const std::string& tier) {
    for (const auto& card : view.cards)
        if (card.kind == Kind::Content && item_key(card) == key) return &card;
    if (!tier.empty())
        for (const auto& card : view.cards)
            if (card.kind == Kind::Content && tier_kind(card.path) == tier) return &card;
    return nullptr;
}
const Card* tab_card(const View& view, const std::string& title) {
    for (int index : view.tabs)
        if (view.cards[static_cast<size_t>(index)].title == title) return &view.cards[static_cast<size_t>(index)];
    return nullptr;
}
}

void Buyer::note(const char* format, ...) {
    if (journal_.size() >= 64) return;
    char line[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(line, sizeof line, format, args);
    va_end(args);
    journal_.emplace_back(line);
}

void Buyer::order(const Item& item, const std::string& category, bool all) {
    const std::string key = item.key();
    for (auto& queued : queue_) {
        if (queued.key != key || queued.all != all) continue;

        if (!all && !queued.started) ++queued.count;
        return;
    }
    Order next;
    next.key = key;
    next.tier = item.tier();
    next.category = category;
    next.all = all;
    queue_.push_back(std::move(next));
    progress_[key] = {Progress::State::Queued, 0, 0};
}

void Buyer::visit() {
    crawl_target_.clear();
    crawl_wait_ = 0;
    crawl_skipped_.clear();
    sync_ = {};
    sync_pending_.clear();
    sync_checked_ = false;
    sync_done_ = sync_total_ = 0;
    parked_from_ = -1;
}

void Buyer::reset() {
    queue_.clear();
    progress_.clear();
    visit();
    sync_passes_ = 0;
    sync_off_ = false;
}

bool Buyer::in_quick(const std::string& key, const std::string& tier) const {
    for (const auto& [k, t] : quick_) if (k == key || (!tier.empty() && t == tier)) return true;
    return false;
}

int Buyer::tab_slot(const View& view, const Catalog& catalog, const std::string& title) const {
    if (const Card* tab = tab_card(view, title)) return tab->slot;
    if (Catalog::quick_buy(title)) return 0;
    const Category* known = catalog.category(title);
    return known ? known->tab_slot : -1;
}

const Progress* Buyer::progress(const std::string& key) const {
    const auto found = progress_.find(key);
    return found == progress_.end() ? nullptr : &found->second;
}

void Buyer::finish(Order& order, bool ok, int bought) {
    progress_[order.key] = {ok ? Progress::State::Done : Progress::State::Failed, bought, 0};
}

void Buyer::tick(const View& view, const Catalog& catalog, const std::vector<Want>& wants, int purchases,
                 int refusals, float delta, std::vector<Click>& clicks) {
    for (auto it = progress_.begin(); it != progress_.end();) {
        it->second.age += delta;
        const bool over = it->second.state == Progress::State::Done || it->second.state == Progress::State::Failed;
        if (over && it->second.age > 2.0f) it = progress_.erase(it); else ++it;
    }

    if (quick_buy_picker(view)) { sync(view, catalog, wants, delta, clicks); return; }
    if (!view.shop) return;
    if (Catalog::quick_buy(view.category())) {
        quick_.clear();
        for (const auto& card : view.cards)
            if (card.kind == Kind::Content) quick_.push_back({item_key(card), tier_kind(card.path)});
    }


    for (int guard = 0; guard < 32 && !queue_.empty(); ++guard) {
        if (!run(queue_.front(), view, catalog, purchases, refusals, delta, clicks)) return;
        queue_.pop_front();
        delta = 0;
    }
    if (!queue_.empty() || !errands_) return;
    if (sync(view, catalog, wants, delta, clicks)) return;
    if (crawl(view, catalog, delta, clicks)) return;
    park(view, clicks);
}



void Buyer::park(const View& view, std::vector<Click>& clicks) {
    if (Catalog::quick_buy(view.category()) || view.container_id == parked_from_) return;
    const Card* tab = tab_card(view, "Quick Buy");
    if (!tab) return;
    clicks.push_back({view.container_id, tab->slot, 0, 0});
    parked_from_ = view.container_id;
}

bool Buyer::sync(const View& view, const Catalog& catalog, const std::vector<Want>& wants, float delta,
                 std::vector<Click>& clicks) {
    if (sync_off_) return false;
    const size_t count = std::min(wants.size(), quick_slots.size());
    if (sync_.stage == Sync::Idle) {
        if (!sync_checked_) {

            if (!view.shop || !Catalog::quick_buy(view.category())) return false;
            sync_checked_ = true;
            sync_pending_.clear();
            for (size_t i = 0; i < count; ++i) {
                const Want& want = wants[i];
                bool there = false;
                for (const auto& card : view.cards)
                    if (card.slot == quick_slots[i] && card.kind == Kind::Content
                        && (item_key(card) == want.key || (!want.tier.empty() && tier_kind(card.path) == want.tier)))
                        there = true;
                if (!there && !want.category.empty()) sync_pending_.push_back(static_cast<int>(i));
            }
            if (!sync_pending_.empty()) {
                note("quick buy: %zu favourites to put in place", sync_pending_.size());
                sync_total_ = static_cast<int>(sync_pending_.size());
                sync_done_ = 0;
            }
        }
        if (sync_pending_.empty()) return false;
        sync_ = {};
        sync_.stage = Sync::Opening;
        sync_.index = sync_pending_.front();
    }
    if (sync_.index < 0 || static_cast<size_t>(sync_.index) >= count) { sync_ = {}; sync_pending_.clear(); return false; }
    const Want& want = wants[static_cast<size_t>(sync_.index)];
    const int target = quick_slots[static_cast<size_t>(sync_.index)];
    const auto next = [&](const char* why) {
        if (why) note("quick buy: %s: %s", want.key.c_str(), why);
        if (!sync_pending_.empty()) sync_pending_.erase(sync_pending_.begin());
        sync_ = {};
        ++sync_done_;
        if (sync_pending_.empty()) {

            if (++sync_passes_ >= 2) sync_off_ = true;
            sync_checked_ = false;
        }
        return true;
    };
    sync_.wait += delta;
    switch (sync_.stage) {
    case Sync::Opening: {
        if (quick_buy_picker(view)) {
            sync_.stage = Sync::Picking;
            return sync(view, catalog, wants, 0, clicks);
        }
        if (view.shop && view.category() == want.category) {
            const Card* live = live_card(view, want.key, want.tier);
            if (!live) return next("not in its category");

            clicks.push_back({view.container_id, live->slot, 0, 1});
            sync_.stage = Sync::Picking;
            sync_.from = view.container_id;
            sync_.wait = 0;
            return true;
        }
        const bool arrived_elsewhere = sync_.from >= 0 && view.container_id != sync_.from;
        if (sync_.from >= 0 && !arrived_elsewhere && sync_.wait < window_wait) return true;
        if (++sync_.tries > 3) return next("its category never opened");
        const int slot = view.shop ? tab_slot(view, catalog, want.category) : -1;
        if (slot < 0) return true;
        clicks.push_back({view.container_id, slot, 0, 0});
        sync_.from = view.container_id;
        sync_.wait = 0;
        return true;
    }
    case Sync::Picking:
        if (quick_buy_picker(view)) {
            clicks.push_back({view.container_id, target, 0, 0});
            sync_.stage = Sync::Placing;
            sync_.from = view.container_id;
            sync_.wait = 0;
            return true;
        }


        if (view.shop && view.container_id != sync_.from) {
            if (++sync_.tries > 5) return next("the picker never opened");
            sync_.stage = Sync::Opening;
            sync_.from = -1;
            return true;
        }
        if (sync_.wait > window_wait) return next("the picker never opened");
        return true;
    case Sync::Placing:
        if (view.container_id != sync_.from && !quick_buy_picker(view)) {
            note("quick buy: %s in slot %d", want.key.c_str(), target);
            return next(nullptr);
        }
        if (sync_.wait > window_wait) return next("the picker did not close");
        return true;
    case Sync::Idle: break;
    }
    return false;
}

bool Buyer::run(Order& o, const View& view, const Catalog& catalog, int purchases, int refusals, float delta,
                std::vector<Click>& clicks) {
    if (!o.started) {
        o.started = true;
        progress_[o.key] = {Progress::State::Working, 0, 0};
    }

    crawl_target_.clear();
    const Card* live = live_card(view, o.key, o.tier);


    if (!live && o.counting && view.container_id == o.container) {
        o.cooldown -= delta;
        if (o.cooldown <= 0) {
            clicks.push_back({view.container_id, o.slot, 0, 0});
            ++o.sent;
            o.cooldown = click_interval;
        }
        o.stall += delta;
        if (o.stall > silence) {
            note("%s: its slot %d stayed empty", o.key.c_str(), o.slot);
            finish(o, std::max(0, purchases - o.purchases0) > 0, std::max(0, purchases - o.purchases0));
            return true;
        }
        return false;
    }
    if (!live) {
        const std::string open = view.category();
        if (o.navigated) {
            if (open == o.target) {
                if (Catalog::quick_buy(o.target)) {

                    o.skip_quick = true;
                    o.navigated = false;
                    return false;
                }

                note("%s is not in %s (window %d)", o.key.c_str(), o.target.c_str(), view.container_id);
                finish(o, false, 0);
                return true;
            }


            const bool other = view.container_id != o.from_container && !open.empty();
            o.wait += delta;
            if (!other && o.wait < window_wait) return false;
            if (++o.retries > 3) {
                note("%s: %s never opened (window %d shows %s)", o.key.c_str(), o.target.c_str(), view.container_id,
                     open.c_str());
                finish(o, false, 0);
                return true;
            }
            o.navigated = false;
        }
        if (o.category.empty()) {
            const Category* where = nullptr;
            if (catalog.find(o.key, o.tier, &where) && where) o.category = where->title;
        }


        o.target = !o.skip_quick && in_quick(o.key, o.tier) && !Catalog::quick_buy(open) ? "Quick Buy" : o.category;
        const int slot = o.target.empty() ? -1 : tab_slot(view, catalog, o.target);
        if (slot < 0) {
            note("%s: no tab for category '%s'", o.key.c_str(), o.target.c_str());
            finish(o, false, 0);
            return true;
        }
        note("%s: opening %s (tab slot %d, from window %d showing %s)", o.key.c_str(), o.target.c_str(), slot,
             view.container_id, open.c_str());

        clicks.push_back({view.container_id, slot, 0, 0});
        o.from_container = view.container_id;
        o.navigated = true;
        o.wait = 0;
        return false;
    }

    if (const std::string key = item_key(*live); key != o.key) {
        progress_.erase(o.key);
        o.key = key;
        progress_[o.key] = {Progress::State::Working, o.all ? purchases - o.purchases0 : 0, 0};
    }
    const bool closed = live->afford == Afford::Owned || live->afford == Afford::Maxed || live->afford == Afford::Locked;
    if (!o.all) {
        if (closed) {
            note("%s: not for sale (%d)", o.key.c_str(), static_cast<int>(live->afford));
            finish(o, false, 0);
            return true;
        }
        note("%s: buying %d in window %d slot %d", o.key.c_str(), o.count, view.container_id, live->slot);
        for (int i = 0; i < std::max(o.count, 1); ++i) clicks.push_back({view.container_id, live->slot, 0, 0});
        finish(o, true, o.count);
        return true;
    }




    const int c = resource_index(live->price.currency);
    const int have = c >= 0 ? view.resources[static_cast<size_t>(c)] : -1;
    const int price = std::max(live->price.amount, 1);
    if (!o.counting) {
        note("%s: buy all in window %d slot %d, have %d, price %d", o.key.c_str(), view.container_id, live->slot, have,
             price);
        o.counting = true;
        o.container = view.container_id;
        o.slot = live->slot;
        o.purchases0 = purchases;
        o.refusals0 = refusals;
        o.last_resources = view.resources;
        o.last_have = have;
        o.currency = c;
    }


    if (c != o.currency) {
        o.counted += o.currency >= 0 ? o.spent / std::max(o.price, 1) : 0;
        o.spent = 0;
        o.currency = c;
        o.last_have = have;
    }
    o.price = price;
    if (have >= 0 && o.last_have >= 0 && have < o.last_have) o.spent += o.last_have - have;
    o.last_have = have;
    const int bought = std::max(std::max(0, purchases - o.purchases0), o.counted + o.spent / price);
    const int refused = std::max(0, refusals - o.refusals0);
    progress_[o.key] = {Progress::State::Working, bought, 0};
    const auto done = [&](const char* why) {
        note("buy all %s: %s; bought %d (chat %d, spent %d), refused %d, %d clicks, have %d, window %d",
             live->title.c_str(), why, bought, purchases - o.purchases0, o.counted + o.spent / price, refused, o.sent,
             have, view.container_id);
        finish(o, bought > 0, bought);
        return true;
    };
    if (refused > 0) return done("the server said not enough");
    if (closed) return done("nothing more to buy");
    if (o.sent >= click_cap) return done("click cap");


    if (have >= 0 && have < price) o.broke += delta; else o.broke = 0;
    if (o.broke > broke_wait) return done("out of money");

    if (view.resources != o.last_resources || bought != o.last_bought) {
        o.last_resources = view.resources;
        o.last_bought = bought;
        o.stall = 0;
    } else {
        o.stall += delta;
    }
    if (o.stall > silence) return done("the server stopped selling");

    o.cooldown -= delta;
    if (o.cooldown <= 0 && (have < 0 || have >= price)) {
        clicks.push_back({view.container_id, live->slot, 0, 0});
        ++o.sent;
        o.cooldown = click_interval;
    }
    return false;
}

bool Buyer::crawl(const View& view, const Catalog& catalog, float delta, std::vector<Click>& clicks) {
    const std::string open = view.category();
    if (!crawl_target_.empty()) {
        if (open == crawl_target_) { crawl_target_.clear(); crawl_wait_ = 0; }
        else {
            crawl_wait_ += delta;
            if (crawl_wait_ < window_wait) return true;
            crawl_skipped_.insert(crawl_target_);
            crawl_target_.clear();
            crawl_wait_ = 0;
        }
    }
    for (const auto& category : catalog.categories()) {
        if (category.fresh || category.title == open || crawl_skipped_.count(category.title)) continue;
        const Card* tab = tab_card(view, category.title);
        if (!tab) { crawl_skipped_.insert(category.title); continue; }
        clicks.push_back({view.container_id, tab->slot, 0, 0});
        crawl_target_ = category.title;
        crawl_wait_ = 0;
        return true;
    }
    return false;
}
}
