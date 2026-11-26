#include "hypixel_gui/ui.hpp"
#include <algorithm>
#include <cmath>
#include <string>

namespace onyx::hypixel_gui {
namespace {
using ui::Painter;
using ui::Rect;


constexpr float max_width = 900;
constexpr float pad = 22;
constexpr float radius = 18;
constexpr float sidebar_w = 190;
constexpr float column_gap = 22;
constexpr float top_h = 40;
constexpr float entry_h = 36;
constexpr float row_h = 40;
constexpr float row_gap = 2;
constexpr float header_h = 34;


constexpr float hotbar_reserve = 0.11f;

bool inside(Rect r, ImVec2 p) { return p.x >= r.min.x && p.x < r.max.x && p.y >= r.min.y && p.y < r.max.y; }
bool contains(Rect outer, Rect inner) {
    return inner.min.x >= outer.min.x - 0.5f && inner.min.y >= outer.min.y - 0.5f
        && inner.max.x <= outer.max.x + 0.5f && inner.max.y <= outer.max.y + 0.5f;
}



void draw_text(const Painter& p, ImVec2 at, const std::string& text, ImU32 colour, float size, bool bold = false) {
    p.tinted_text(at, text.c_str(), colour, size);
    if (bold) p.tinted_text(ImVec2(at.x + size / 18, at.y), text.c_str(), colour, size);
}


std::string fit(const Painter& p, const std::string& text, float width, float size) {
    if (p.measure(text.c_str(), size) <= width) return text;
    std::string out = text;
    while (!out.empty()) {
        do out.pop_back(); while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80);
        if (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0xC0) out.pop_back();
        const std::string candidate = out + "...";
        if (p.measure(candidate.c_str(), size) <= width) return candidate;
    }
    return {};
}

int resource_index(Currency currency) {
    switch (currency) {
    case Currency::Iron: return 0;
    case Currency::Gold: return 1;
    case Currency::Diamond: return 2;
    case Currency::Emerald: return 3;
    default: return -1;
    }
}



void star(ImDrawList* draw, ImVec2 c, float r, ImU32 fill, ImU32 edge) {
    ImVec2 outer[5], inner[5];
    for (int i = 0; i < 5; ++i) {
        const float a = -1.5707963f + i * 1.2566371f, b = a + 0.6283185f;
        outer[i] = ImVec2(c.x + std::cos(a) * r, c.y + std::sin(a) * r);
        inner[i] = ImVec2(c.x + std::cos(b) * r * 0.45f, c.y + std::sin(b) * r * 0.45f);
    }
    if (fill & IM_COL32_A_MASK) {
        draw->AddConvexPolyFilled(inner, 5, fill);
        for (int i = 0; i < 5; ++i) draw->AddTriangleFilled(outer[i], inner[i], inner[(i + 4) % 5], fill);
    }
    if (edge & IM_COL32_A_MASK) {
        ImVec2 path[10];
        for (int i = 0; i < 5; ++i) { path[2 * i] = outer[i]; path[2 * i + 1] = inner[i]; }
        draw->AddPolyline(path, 10, edge, ImDrawFlags_Closed, 1.2f);
    }
}


void grid_glyph(const Painter& p, ImVec2 c, float r, ImU32 colour) {
    const float s = r * 0.8f, g = r * 0.25f;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x) {
            const ImVec2 min(c.x - s - g * 0.5f + x * (s + g), c.y - s - g * 0.5f + y * (s + g));
            p.draw->AddRectFilled(min, ImVec2(min.x + s, min.y + s), colour, s * 0.3f);
        }
}

void magnifier(const Painter& p, ImVec2 c, float r, ImU32 colour) {
    p.draw->AddCircle(ImVec2(c.x - r * 0.2f, c.y - r * 0.2f), r * 0.65f, colour, 16, 1.4f);
    p.draw->AddLine(ImVec2(c.x + r * 0.28f, c.y + r * 0.28f), ImVec2(c.x + r * 0.85f, c.y + r * 0.85f), colour, 1.6f);
}

bool closed(const Item& item) { return item.stock != Stock::Buyable; }


bool favourite_of(const Favourite& entry, const Item& item) {
    if (!Catalog::quick_buy(entry.shop)) return false;
    const std::string tier = item.tier();
    return entry.key() == item.key() || (!tier.empty() && entry.tier() == tier);
}
}

void Ui::reset() {
    shown_ = false;
    absent_ = 0;
    buyer_.reset();
    open_ = page_y_ = setup_ = setup_bar_ = {};
    scroll_ = scroll_target_ = 0;
    search_.clear();
    drag_ = {};
    hover_.clear();
    flash_.clear();
    shake_.clear();
    learned_version_ = ~0ull;
    learned_container_ = -1;
    rows_valid_ = false;
}

void Ui::idle(float delta) {
    if (!shown_) return;
    absent_ += delta;
    if (absent_ > 0.5f) reset();
}

void Ui::fade(const Painter& p, const Style& style, ImVec2 display, float gui_scale, float delta,
              Favourites& favourites, Catalog& catalog) {
    if (!fading()) return;

    Input quiet;
    quiet.mouse_x = quiet.mouse_y = -1.0e6f;
    quiet.resource_items = last_resources_;
    quiet.category_items = last_categories_;
    drag_ = {};
    std::vector<Click> clicks;
    std::vector<Icon> icons;
    std::vector<std::string> journal;
    bool hold_escape = false;
    closing_ = true;
    try {
        draw(p, last_view_, quiet, style, display, gui_scale, delta, favourites, catalog, clicks, icons,
             hold_escape, journal);
    } catch (...) { closing_ = false; throw; }
    closing_ = false;
    idle(delta);
}

void Ui::hotkeys(const View& view, const Input& input, float delta, Catalog& catalog, std::vector<Click>& clicks,
                 std::vector<std::string>& journal) {
    const auto now = std::chrono::steady_clock::now();
    if (shown_ && now - last_drawn_ > std::chrono::milliseconds(500)) reset();
    last_drawn_ = now;
    absent_ = 0;
    if (!shown_) {
        shown_ = true;
        buyer_.visit();
    }
    buyer_.errands(false);
    if (!closing_ && (view.version != learned_version_ || view.container_id != learned_container_)) {
        learned_version_ = view.version;
        learned_container_ = view.container_id;
        last_view_ = view;
        catalog.merge(view);
    }
    for (const Event& event : input.events) {
        if (event.type != 1 || !event.down || event.code < 49 || event.code > 57) continue;
        const bool all = (event.mods & 1) || input.shift;

        int index = event.code - 49;
        for (const auto& card : view.cards) {
            if (card.kind != Kind::Content || card.title.empty()) continue;
            if (index-- > 0) continue;
            const Item item = item_of(card);
            if (item.stock == Stock::Buyable) buyer_.order(item, view.category(), all);
            break;
        }
    }
    buyer_.tick(view, catalog, {}, input.purchases, input.refusals, delta, clicks);
    buyer_.take_journal(journal);
}


void Ui::rebuild(const Favourites& favourites, const Catalog& catalog) {
    rows_.clear();
    const auto add_item = [&](const Item& item, const std::string& category) {
        Row row;
        row.item = item;
        row.category = category;
        rows_.push_back(std::move(row));
    };
    const auto add_header = [&](const std::string& text) {
        Row row;
        row.header = true;
        row.text = text;
        rows_.push_back(std::move(row));
    };
    if (!search_.empty()) {

        std::vector<std::string> words;
        std::string word;
        for (char c : search_) {
            if (c == ' ') { if (!word.empty()) words.push_back(word); word.clear(); }
            else word += c;
        }
        if (!word.empty()) words.push_back(word);
        for (const auto& category : catalog.categories()) {
            bool headed = false;
            for (const auto& item : category.items) {
                const std::string name = lower(item.title);
                bool match = true;
                for (const auto& w : words) if (name.find(w) == std::string::npos) { match = false; break; }
                if (!match) continue;
                if (!headed) { add_header(category.title); headed = true; }
                add_item(item, category.title);
            }
        }
    } else if (page_ == favourites_page) {
        for (const auto& entry : favourites.entries()) {
            if (!Catalog::quick_buy(entry.shop)) continue;
            const Category* where = nullptr;
            if (const Item* item = catalog.find(entry.key(), entry.tier(), &where)) {
                add_item(*item, where ? where->title : entry.category);
                continue;
            }

            Item item;
            item.path = entry.path;
            item.title = entry.title;
            item.item = entry.item;
            item.slot = entry.slot;
            item.price.amount = entry.amount;
            item.price.unit = entry.unit;
            item.price.currency = currency_of(entry.unit);
            item.price.rgb = currency_rgb(item.price.currency);
            add_item(item, entry.category);
        }
    } else if (page_ == all_page) {
        for (const auto& category : catalog.categories()) {
            if (category.items.empty()) continue;
            add_header(category.title);
            for (const auto& item : category.items) add_item(item, category.title);
        }
    } else if (const Category* category = catalog.category(page_)) {
        for (const auto& item : category->items) add_item(item, category->title);
    }
    int number = 0;
    for (auto& row : rows_) if (!row.header && number < 9) row.number = number++;
    rows_catalog_ = catalog.version();
    rows_favourites_ = favourites.version();
    rows_page_ = page_;
    rows_search_ = search_;
    rows_valid_ = true;
}

void Ui::toggle_favourite(Favourites& favourites, const Row& row) {
    const Item& item = row.item;
    flash_[item.key()] = 1;

    for (const auto& entry : favourites.entries())
        if (favourite_of(entry, item)) { favourites.toggle(Favourite(entry)); return; }
    Favourite entry;
    entry.path = item.path;
    entry.title = item.title;
    entry.shop = "Quick Buy";
    entry.category = row.category;
    entry.item = item.item;
    entry.amount = item.price.amount;
    entry.unit = item.price.unit;
    entry.slot = item.slot;
    favourites.toggle(entry);
}

void Ui::draw(const Painter& base, const View& view, const Input& input, const Style& style, ImVec2 display,
              float gui_scale, float delta, Favourites& favourites, Catalog& catalog, std::vector<Click>& clicks,
              std::vector<Icon>& icons, bool& hold_escape, std::vector<std::string>& journal) {
    const float speed = style.reduced ? 48.0f : 24.0f;
    const float k = std::clamp(style.scale, 0.5f, 2.0f);
    clock_ = std::fmod(clock_ + delta, 3600.0f);
    const auto now = std::chrono::steady_clock::now();
    if (!closing_) {
        if (shown_ && now - last_drawn_ > std::chrono::milliseconds(500)) reset();
        last_drawn_ = now;
        absent_ = 0;
        buyer_.errands(true);
        last_resources_ = input.resource_items;
        last_categories_ = input.category_items;
    }

    if (!shown_) {


        shown_ = true;
        open_ = {};
        bool any = false;
        for (const auto& entry : favourites.entries()) any |= Catalog::quick_buy(entry.shop);
        page_ = any ? favourites_page : all_page;
        first_read_ = true;
        for (const auto& category : catalog.categories()) if (!category.items.empty()) first_read_ = false;
        catalog.begin_visit();
        buyer_.visit();
    }

    if (view.version != learned_version_ || view.container_id != learned_container_) {
        learned_version_ = view.version;
        learned_container_ = view.container_id;
        catalog.merge(view);
        if (view.shop) {
            const std::string category = Catalog::quick_buy(view.category()) ? std::string() : view.category();
            favourites.relink(view.cards, "Quick Buy", category);
            favourites.follow(view.cards, "Quick Buy", category);
            for (const auto& card : view.cards)
                if (card.kind == Kind::Content && !card.title.empty()) favourites.learn(card, "Quick Buy", category);
        }
    }
    if (page_ != favourites_page && page_ != all_page && !catalog.category(page_)) page_ = all_page;


    const ImVec2 mouse(input.mouse_x / gui_scale, input.mouse_y / gui_scale);
    const bool focused = input.focused;
    if (!rows_valid_ || rows_catalog_ != catalog.version() || rows_favourites_ != favourites.version()
        || rows_page_ != page_ || rows_search_ != search_)
        rebuild(favourites, catalog);



    const float open = open_.update(closing_ ? 0.0f : 1.0f, delta, speed);

    const float panel_w = std::min(max_width * k, display.x - 2 * 20 * k);
    const float panel_left = std::round((display.x - panel_w) * 0.5f);

    const float entry_count = static_cast<float>(2 + catalog.categories().size());
    const float panel_h = std::min(pad * k * 1.4f + (top_h + 14) * k + entry_count * (entry_h + 2) * k + 9 * k + 14 * k,
                                   display.y * (1 - hotbar_reserve) - 24 * k);
    const float panel_top = std::round(std::max(12 * k, (display.y * (1 - hotbar_reserve) - panel_h) * 0.5f)
                                       + (1 - open) * 10 * k);
    const float panel_bottom = panel_top + std::round(panel_h);
    const Rect panel{{panel_left, panel_top}, {panel_left + panel_w, panel_bottom}};
    const float left = panel_left + pad * k;
    const float right = panel.max.x - pad * k;
    const float top = panel_top + pad * k * 0.8f;
    const float bottom = panel_bottom - pad * k * 0.6f;
    const float list_left = left + (sidebar_w + column_gap) * k;
    const float body_top = top + top_h * k + 14 * k;
    const Rect list_clip{{list_left - 4 * k, body_top}, {right + 4 * k, bottom}};
    const float visible_h = list_clip.height();


    struct Entry { std::string page, label; int icon = -1; };
    std::vector<Entry> entries{{favourites_page, "Favourites", -1}, {all_page, "All items", -1}};
    for (size_t i = 0; i < catalog.categories().size(); ++i) {
        const Category& category = catalog.categories()[i];
        const int icon = category.icon >= 0 ? category.icon
            : i < input.category_items.size() ? input.category_items[i] : -1;
        entries.push_back({category.title, category.title, icon});
    }
    const auto entry_rect = [&](size_t i) {
        const float y = body_top + static_cast<float>(i) * (entry_h + 2) * k + (i >= 2 ? 9 * k : 0);
        return Rect{{left, y}, {left + sidebar_w * k, y + entry_h * k}};
    };


    std::vector<float> row_top;
    float content_h = 0;
    const auto measure_rows = [&] {
        row_top.assign(rows_.size(), 0);
        content_h = 0;
        for (size_t i = 0; i < rows_.size(); ++i) {
            row_top[i] = content_h;
            content_h += rows_[i].header ? header_h * k : (row_h + row_gap) * k;
        }
    };
    measure_rows();
    float max_scroll = std::max(0.0f, content_h - visible_h + 8 * k);
    scroll_target_ = std::clamp(scroll_target_ - input.wheel * 52 * k, 0.0f, max_scroll);
    const auto row_rect = [&](size_t i, float scroll) {
        const float y = body_top + row_top[i] - scroll;
        return Rect{{list_left, y}, {right, y + (rows_[i].header ? header_h : row_h) * k}};
    };
    const auto star_rect = [&](Rect r) { return Rect{{r.max.x - 30 * k, r.min.y}, {r.max.x - 4 * k, r.max.y}}; };
    const bool favourites_list = search_.empty() && page_ == favourites_page;


    int hovered_entry = -1, hovered_row = -1;
    bool on_star = false;
    if (focused) {
        for (size_t i = 0; i < entries.size(); ++i) if (inside(entry_rect(i), mouse)) hovered_entry = static_cast<int>(i);
        if (inside(list_clip, mouse))
            for (size_t i = 0; i < rows_.size(); ++i)
                if (!rows_[i].header && inside(row_rect(i, scroll_), mouse)) { hovered_row = static_cast<int>(i); break; }
        on_star = hovered_row >= 0 && inside(star_rect(row_rect(static_cast<size_t>(hovered_row), scroll_)), mouse);
    }


    if (!favourites_list || !focused) drag_ = {};
    if (drag_.pending && !drag_.dragging) {
        const float dx = mouse.x - drag_.from.x, dy = mouse.y - drag_.from.y;
        if (dx * dx + dy * dy > 36 * k * k) drag_.dragging = true;
    }
    int drop = -1;
    if (drag_.dragging && !rows_.empty()) {
        drop = std::clamp(static_cast<int>(std::floor((mouse.y - body_top + scroll_) / ((row_h + row_gap) * k))), 0,
                          static_cast<int>(rows_.size()) - 1);
    }

    const auto affordable = [&](const Item& item) {
        const int c = resource_index(item.price.currency);
        return c < 0 || view.resources[static_cast<size_t>(c)] >= item.price.amount;
    };


    const auto buy = [&](const Row& row, bool all) {
        const std::string key = row.item.key();
        if (closed(row.item) || !affordable(row.item) || row.category.empty()) {
            shake_[key] = 1;
            return;
        }
        buyer_.order(row.item, row.category, all);
        flash_[key] = 1;
    };
    const auto select_page = [&](const std::string& page) {
        if (page_ != page || !search_.empty()) scroll_ = scroll_target_ = 0;
        page_ = page;
        search_.clear();
    };
    const auto numbered = [&](int number) -> const Row* {
        for (const auto& row : rows_) if (!row.header && row.number == number) return &row;
        return nullptr;
    };
    const auto edit_search = [&] { scroll_ = scroll_target_ = 0; };
    for (const Event& event : input.events) {
        const bool shift = (event.mods & 1) || input.shift;
        const bool command = (event.mods & (2 | 8)) != 0;
        if (event.type == 0 && event.code == 0 && !event.down) {
            if (!drag_.pending) continue;
            if (drag_.dragging) {
                if (drop >= 0) favourites.move("Quick Buy", drag_.key, drop);
            } else {
                for (const auto& row : rows_)
                    if (!row.header && row.item.key() == drag_.key) { buy(row, drag_.all); break; }
            }
            drag_ = {};
            continue;
        }
        if (!event.down) continue;
        if (event.type == 0) {
            if (hovered_entry >= 0) {
                if (event.code == 0) select_page(entries[static_cast<size_t>(hovered_entry)].page);
                continue;
            }
            if (hovered_row < 0) continue;
            const Row& row = rows_[static_cast<size_t>(hovered_row)];
            if (event.code == 1 || (event.code == 0 && on_star)) toggle_favourite(favourites, row);
            else if (event.code == 0 && favourites_list) drag_ = {true, false, shift, row.item.key(), mouse};
            else if (event.code == 0) buy(row, shift);
            continue;
        }
        if (event.type != 1) continue;
        const int code = event.code;
        if (code == 256) { search_.clear(); edit_search(); continue; }
        if (code == 259) {
            if (command) search_.clear();
            else if (!search_.empty()) search_.pop_back();
            edit_search();
            continue;
        }
        if (code == 257 || code == 335) {
            if (const Row* row = numbered(0)) buy(*row, shift);
            continue;
        }
        if (code == 264 || code == 265) {
            int at = 0;
            for (size_t i = 0; i < entries.size(); ++i) if (entries[i].page == page_) at = static_cast<int>(i);
            const int n = static_cast<int>(entries.size());
            select_page(entries[static_cast<size_t>((at + (code == 264 ? 1 : n - 1)) % n)].page);
            continue;
        }
        if (code >= 49 && code <= 57) {
            const int index = code - 49;
            if (command) {
                if (index < static_cast<int>(entries.size())) select_page(entries[static_cast<size_t>(index)].page);
            } else if (const Row* row = numbered(index)) {
                buy(*row, shift);
            }
            continue;
        }
        if (!command && code >= 65 && code <= 90 && search_.size() < 32) {
            search_ += static_cast<char>(code - 65 + 'a');
            edit_search();
            continue;
        }
        if (!command && code == 32 && !search_.empty() && search_.back() != ' ' && search_.size() < 32) search_ += ' ';
    }
    hold_escape = !search_.empty();
    if (wants_favourites_ != favourites.version() || wants_catalog_ != catalog.version()) {
        wants_favourites_ = favourites.version();
        wants_catalog_ = catalog.version();
        wants_.clear();
        for (const auto& entry : favourites.entries()) {
            if (!Catalog::quick_buy(entry.shop)) continue;
            const Category* where = nullptr;
            const Item* item = catalog.find(entry.key(), entry.tier(), &where);
            wants_.push_back({item ? item->key() : entry.key(), entry.tier(),
                              where ? where->title : entry.category});
        }
    }
    if (!closing_) {
        buyer_.tick(view, catalog, wants_, input.purchases, input.refusals, delta, clicks);
        buyer_.take_journal(journal);
    }


    if (rows_catalog_ != catalog.version() || rows_favourites_ != favourites.version() || rows_page_ != page_
        || rows_search_ != search_) {
        rebuild(favourites, catalog);
        measure_rows();
        max_scroll = std::max(0.0f, content_h - visible_h + 8 * k);
        hovered_row = -1;
        on_star = false;
    }
    if (drag_.dragging) {

        int from = -1;
        for (size_t i = 0; i < rows_.size(); ++i) if (rows_[i].item.key() == drag_.key) from = static_cast<int>(i);
        if (from < 0) drag_ = {};
        else if (drop >= 0 && drop != from) {
            Row moving = std::move(rows_[static_cast<size_t>(from)]);
            rows_.erase(rows_.begin() + from);
            rows_.insert(rows_.begin() + drop, std::move(moving));
            rows_valid_ = false;
        }
    }
    scroll_target_ = std::clamp(scroll_target_, 0.0f, max_scroll);
    scroll_ += (scroll_target_ - scroll_) * std::min(1.0f, delta * (style.reduced ? 40.0f : 18.0f));
    const float scroll = std::round(scroll_ * gui_scale) / gui_scale;

    Painter p = base;
    p.alpha = base.alpha * open;

    const bool icons_ready = !closing_ && open > 0.6f;
    const auto book_icon = [&](int item, ImVec2 at, float size, Rect clip) {
        const Rect box{at, {at.x + size, at.y + size}};
        if (!icons_ready || item < 0 || !contains(clip, box)) return;
        icons.push_back({-(item + 1), at.x * gui_scale, at.y * gui_scale, size * gui_scale});
    };
    const auto hover_of = [&](const std::string& id, bool on) {
        return hover_[id].update(on ? 1.0f : 0.0f, delta, speed * 1.2f);
    };
    const auto flash_of = [&](const std::string& id) {
        auto found = flash_.find(id);
        if (found == flash_.end()) return 0.0f;
        found->second = std::max(0.0f, found->second - delta * 3);
        return found->second;
    };
    const auto shake_of = [&](const std::string& id) {
        auto found = shake_.find(id);
        if (found == shake_.end() || style.reduced) return 0.0f;
        found->second = std::max(0.0f, found->second - delta * 3);
        return std::sin(clock_ * 60) * 4 * k * found->second;
    };
    const Rect screen{{0, 0}, display};



    if (p.glass.valid()) p.frosted(panel, p.glass.backdrop, p.glass.display, p.glass.flip_y, radius * k);
    p.draw->AddRectFilled(panel.min, panel.max,
                          p.color(0.06f, 0.06f, 0.065f, std::clamp(p.surface_opacity, 0.55f, 1.0f)), radius * k);
    p.draw->AddRect(panel.min, panel.max, p.white(0.1f), radius * k, 0, 1.2f);


    const float bar_mid = top + top_h * k * 0.5f;
    draw_text(p, ImVec2(left + 2 * k, bar_mid - 12 * k), "Item Shop", p.white(0.96f), 22 * k, true);
    if (buyer_.syncing() || buyer_.crawling())
        draw_text(p, ImVec2(left + 2 * k, bar_mid + 13 * k),
                  buyer_.syncing() ? "Setting up Quick Buy..." : "Reading the shop...", p.white(0.32f), 11 * k);
    float money_left = right;
    if (style.resources) {
        constexpr Currency order[]{Currency::Iron, Currency::Gold, Currency::Diamond, Currency::Emerald};
        for (int i = 3; i >= 0; --i) {
            const int have = view.resources[static_cast<size_t>(i)];
            const std::string amount = std::to_string(have);
            const float icon = 20 * k, text = 16 * k;
            const float w = icon + 6 * k + p.measure(amount.c_str(), text);
            const float x = money_left - w;
            const float lit = have > 0 ? 1.0f : 0.35f;
            book_icon(input.resource_items[static_cast<size_t>(i)], ImVec2(x, std::round(bar_mid - icon * 0.5f)), icon,
                      screen);
            draw_text(p, ImVec2(x + icon + 6 * k, bar_mid - text * 0.5f), amount, p.rgb(currency_rgb(order[i]), lit),
                      text, have > 0);
            money_left = x - 18 * k;
        }
    }
    {
        const Rect box{{list_left, bar_mid - 16 * k},
                       {std::max(list_left + 160 * k, money_left - 8 * k), bar_mid + 16 * k}};
        const bool typing = !search_.empty();
        p.draw->AddRectFilled(box.min, box.max, p.white(typing ? 0.09f : 0.06f), 16 * k);
        if (typing) p.draw->AddRect(box.min, box.max, p.accent_color(0.55f), 16 * k, 0, 1.2f);
        magnifier(p, ImVec2(box.min.x + 17 * k, bar_mid), 8 * k, p.white(typing ? 0.8f : 0.4f));
        const float text = 15 * k;
        const ImVec2 at(box.min.x + 34 * k, bar_mid - text * 0.5f);
        if (typing) {
            draw_text(p, at, search_, p.white(0.95f), text);
            const float caret = at.x + p.measure(search_.c_str(), text) + 2 * k;
            if (std::fmod(clock_, 1.0f) < 0.6f)
                p.draw->AddRectFilled(ImVec2(caret, bar_mid - 7 * k), ImVec2(caret + 1.5f * k, bar_mid + 7 * k),
                                      p.accent_color(0.9f));
            const char* hint = "Esc to clear";
            draw_text(p, ImVec2(box.max.x - 14 * k - p.measure(hint, 10 * k), bar_mid - 5 * k), hint, p.white(0.3f),
                      10 * k);
        } else {
            draw_text(p, at, "Type to search", p.white(0.32f), text);
        }
    }


    {
        int shown = -1;
        for (size_t i = 0; i < entries.size(); ++i)
            if (search_.empty() && entries[i].page == page_) shown = static_cast<int>(i);
        if (shown >= 0) {
            const Rect first = entry_rect(0);
            const float target = entry_rect(static_cast<size_t>(shown)).min.y - first.min.y;
            if (page_y_.value == 0 && page_y_.velocity == 0) page_y_.value = target;
            const float y = page_y_.update(target, delta, speed);
            const Rect lit{{first.min.x, first.min.y + y}, {first.max.x, first.max.y + y}};
            p.draw->AddRectFilled(lit.min, lit.max, p.accent_color(0.15f), 9 * k);
            p.draw->AddRectFilled(ImVec2(lit.min.x, lit.min.y + 9 * k), ImVec2(lit.min.x + 3 * k, lit.max.y - 9 * k),
                                  p.accent_color(0.95f), 2 * k);
        }
        for (size_t i = 0; i < entries.size(); ++i) {
            const Entry& entry = entries[i];
            const Rect r = entry_rect(i);
            if (r.max.y > bottom) break;
            const bool active = static_cast<int>(i) == shown;
            const float h = hover_of("page:" + entry.page, hovered_entry == static_cast<int>(i));
            if (!active && h > 0) p.draw->AddRectFilled(r.min, r.max, p.white(0.05f * h), 9 * k);
            const float icon = 20 * k;
            const ImVec2 icon_at(r.min.x + 13 * k, std::round((r.min.y + r.max.y - icon) * 0.5f));
            const ImVec2 centre(icon_at.x + icon * 0.5f, icon_at.y + icon * 0.5f);
            if (entry.page == favourites_page) star(p.draw, centre, 8 * k, p.rgb(0xFFC83D, active ? 1.0f : 0.8f), 0);
            else if (entry.page == all_page) grid_glyph(p, centre, 7 * k, p.white(active ? 0.9f : 0.55f));
            else book_icon(entry.icon, icon_at, icon, screen);
            const float text = 15 * k;
            draw_text(p, ImVec2(r.min.x + 44 * k, (r.min.y + r.max.y - text) * 0.5f),
                      fit(p, entry.label, r.width() - 54 * k, text), p.white(active ? 0.96f : 0.6f + 0.3f * h), text,
                      active);
        }
        if (entries.size() > 2) {
            const float y = (entry_rect(1).max.y + entry_rect(2).min.y) * 0.5f;
            p.draw->AddLine(ImVec2(left + 12 * k, y), ImVec2(left + (sidebar_w - 12) * k, y), p.white(0.07f));
        }
    }


    p.draw->PushClipRect(list_clip.min, list_clip.max, true);
    if (rows_.empty()) {
        const char* title = !search_.empty() ? "Nothing matches"
            : page_ == favourites_page ? "No favourites yet" : "Nothing here yet";
        const char* note = !search_.empty() ? "Try fewer letters"
            : page_ == favourites_page ? "Right-click any item, or click its star, to keep it here"
                                       : "The shop is being read, it fills in a moment";
        const float cx = (list_clip.min.x + list_clip.max.x) * 0.5f, cy = body_top + visible_h * 0.3f;
        draw_text(p, ImVec2(cx - p.measure(title, 17 * k) * 0.5f, cy), title, p.white(0.7f), 17 * k);
        draw_text(p, ImVec2(cx - p.measure(note, 13 * k) * 0.5f, cy + 25 * k), note, p.white(0.38f), 13 * k);
    }
    for (size_t i = 0; i < rows_.size(); ++i) {
        const Row& row = rows_[i];
        Rect r = row_rect(i, scroll);
        if (r.max.y < list_clip.min.y || r.min.y > list_clip.max.y) continue;
        if (row.header) {
            draw_text(p, ImVec2(r.min.x + 8 * k, r.max.y - 21 * k), row.text, p.white(0.45f), 13 * k, true);
            continue;
        }
        const Item& item = row.item;
        const std::string key = item.key();
        const float dx = shake_of(key);
        r.min.x += dx;
        r.max.x += dx;
        const float h = hover_of("row:" + row.category + "|" + key, hovered_row == static_cast<int>(i));
        const float lit = flash_of(key);
        const bool can = affordable(item);
        const bool shut = closed(item);
        const bool dragged = drag_.dragging && key == drag_.key;
        if (dragged) p.draw->AddRectFilled(r.min, r.max, p.accent_color(0.14f), 9 * k);
        else if (h > 0) p.draw->AddRectFilled(r.min, r.max, p.white(0.055f * h), 9 * k);
        if (lit > 0) p.draw->AddRectFilled(r.min, r.max, p.accent_color(0.16f * lit), 9 * k);
        const float mid = std::round((r.min.y + r.max.y) * 0.5f);

        if (row.number >= 0) {
            const char label[2]{static_cast<char>('1' + row.number), 0};
            const Rect cap{{r.min.x + 8 * k, mid - 9 * k}, {r.min.x + 26 * k, mid + 9 * k}};
            p.draw->AddRectFilled(cap.min, cap.max, p.white(0.06f), 4 * k);
            draw_text(p, ImVec2(cap.min.x + (cap.width() - p.measure(label, 12 * k)) * 0.5f, mid - 6.5f * k), label,
                      p.white(0.5f), 12 * k);
        }
        const float icon = 24 * k;
        book_icon(item.item, ImVec2(r.min.x + 36 * k, std::round(mid - icon * 0.5f)), icon, list_clip);
        const float name_x = r.min.x + 72 * k;
        float right_x = r.max.x - 36 * k;

        const char* state = item.stock == Stock::Owned ? "Owned" : item.stock == Stock::Maxed ? "Maxed"
            : item.stock == Stock::Locked ? "Locked" : nullptr;
        if (state) {
            const uint32_t rgb = item.stock == Stock::Owned ? 0x55FF55 : item.stock == Stock::Maxed ? 0x55FFFF : 0x9A9AA2;
            const float w = p.measure(state, 14 * k);
            draw_text(p, ImVec2(right_x - w, mid - 7 * k), state, p.rgb(rgb, 0.9f), 14 * k);
            right_x -= w + 14 * k;
        } else if (item.price.valid()) {
            const int c = resource_index(item.price.currency);
            const std::string amount = std::to_string(item.price.amount);
            const float price_size = 16 * k, coin = 18 * k;
            const int coin_item = c >= 0 ? input.resource_items[static_cast<size_t>(c)] : -1;
            float x = right_x;
            if (coin_item >= 0) {
                book_icon(coin_item, ImVec2(x - coin, std::round(mid - coin * 0.5f)), coin, list_clip);
                x -= coin + 6 * k;
            } else {
                const float w = p.measure(item.price.unit.c_str(), 11 * k);
                draw_text(p, ImVec2(x - w, mid - 5.5f * k), item.price.unit, p.rgb(item.price.rgb, 0.8f), 11 * k);
                x -= w + 5 * k;
            }
            const float w = p.measure(amount.c_str(), price_size);
            draw_text(p, ImVec2(x - w, mid - price_size * 0.5f), amount,
                      can ? p.rgb(item.price.rgb, 0.95f) : p.rgb(0xFF5A5A, 0.95f), price_size, true);
            right_x = x - w - 16 * k;
        }

        if (const Progress* progress = buyer_.progress(key)) {
            std::string label;
            ImU32 colour = p.accent_color(0.95f);
            if (progress->bought > 0) label = "x" + std::to_string(progress->bought);
            else if (progress->state == Progress::State::Done) label = "bought";
            if (progress->state == Progress::State::Failed) {
                colour = p.rgb(0xFF5A5A, 0.9f);
                if (label.empty()) label = "failed";
            }
            if (label.empty()) {

                const float a = clock_ * 7;
                p.draw->PathArcTo(ImVec2(right_x - 7 * k, mid), 6 * k, a, a + 4.2f, 16);
                p.draw->PathStroke(p.accent_color(0.9f), 0, 1.8f * k);
                right_x -= 24 * k;
            } else {
                const float w = p.measure(label.c_str(), 13 * k);
                draw_text(p, ImVec2(right_x - w, mid - 6.5f * k), label, colour, 13 * k, true);
                right_x -= w + 14 * k;
            }
        }

        const float name_size = 15 * k;
        const std::string count = item.count > 1 ? "x" + std::to_string(item.count) : std::string();
        const float count_w = count.empty() ? 0 : p.measure(count.c_str(), 13 * k) + 8 * k;
        const std::string name = fit(p, item.title, right_x - name_x - count_w, name_size);
        draw_text(p, ImVec2(name_x, mid - name_size * 0.5f - 0.5f * k), name,
                  p.white(shut ? 0.45f : can ? 0.94f : 0.55f), name_size);
        if (!count.empty())
            draw_text(p, ImVec2(name_x + p.measure(name.c_str(), name_size) + 8 * k, mid - 6.5f * k), count,
                      p.white(0.38f), 13 * k);

        bool favourite = false;
        for (const auto& entry : favourites.entries()) if (favourite_of(entry, item)) { favourite = true; break; }
        const Rect sr = star_rect(r);
        const ImVec2 sc((sr.min.x + sr.max.x) * 0.5f, mid);
        const bool star_hot = on_star && hovered_row == static_cast<int>(i);
        if (favourite) star(p.draw, sc, 6.5f * k, p.rgb(0xFFC83D, star_hot ? 0.7f : 1.0f), 0);
        else if (h > 0.01f)
            star(p.draw, sc, 6.5f * k, star_hot ? p.rgb(0xFFC83D, 0.5f) : 0, p.white((star_hot ? 0.8f : 0.3f) * h));
    }
    p.draw->PopClipRect();



    {
        float fraction = 0;
        const char* detail = nullptr;
        std::string count;
        bool active = false;
        if (buyer_.syncing() && buyer_.sync_total() > 0) {
            active = true;
            fraction = static_cast<float>(buyer_.sync_done()) / static_cast<float>(buyer_.sync_total());
            detail = "Putting your favourites in Quick Buy";
            count = std::to_string(buyer_.sync_done()) + " / " + std::to_string(buyer_.sync_total());
        } else if (first_read_ && buyer_.crawling()) {
            active = true;
            int fresh = 0;
            for (const auto& category : catalog.categories()) fresh += category.fresh;
            const int total = std::max(1, static_cast<int>(catalog.categories().size()));
            fraction = static_cast<float>(fresh) / static_cast<float>(total);
            detail = "Reading every category";
            count = std::to_string(fresh) + " / " + std::to_string(total);
        }
        if (!buyer_.crawling() && !buyer_.syncing()) first_read_ = false;
        const float shown = setup_.update(active ? 1.0f : 0.0f, delta, speed * 0.6f);
        if (active) setup_bar_.update(fraction, delta, speed * 0.5f);
        if (shown > 0.01f) {
            Painter q = p;
            q.alpha = p.alpha * shown;

            q.draw->AddRectFilled(ImVec2(list_clip.min.x, list_clip.min.y - 4 * k), ImVec2(list_clip.max.x, list_clip.max.y),
                                  q.color(0.05f, 0.05f, 0.055f, 0.82f), 12 * k);
            const float cx = (list_clip.min.x + list_clip.max.x) * 0.5f;
            const float cy = list_clip.min.y + std::min(list_clip.height() * 0.4f, 150 * k);
            const float bar_w = std::min(360 * k, list_clip.width() - 60 * k);
            const char* title = "Setting up shop";
            draw_text(q, ImVec2(cx - q.measure(title, 20 * k) * 0.5f, cy - 44 * k), title, q.white(0.95f), 20 * k, true);
            if (detail)
                draw_text(q, ImVec2(cx - q.measure(detail, 13 * k) * 0.5f, cy - 16 * k), detail, q.white(0.5f), 13 * k);
            const Rect track{{cx - bar_w * 0.5f, cy + 8 * k}, {cx + bar_w * 0.5f, cy + 16 * k}};
            q.draw->AddRectFilled(track.min, track.max, q.white(0.08f), 4 * k);
            const float filled = std::clamp(setup_bar_.value, 0.0f, 1.0f) * track.width();
            if (filled > 1)
                q.draw->AddRectFilled(track.min, ImVec2(track.min.x + std::max(filled, 8 * k), track.max.y),
                                      q.accent_color(0.95f), 4 * k);

            if (!style.reduced && filled > 16 * k) {
                const float x = track.min.x + std::fmod(clock_ * 180 * k, filled + 40 * k) - 20 * k;
                q.draw->PushClipRect(track.min, ImVec2(track.min.x + filled, track.max.y), true);
                q.draw->AddRectFilledMultiColor(ImVec2(x - 20 * k, track.min.y), ImVec2(x + 20 * k, track.max.y),
                                                q.white(0), q.white(0.35f), q.white(0.35f), q.white(0));
                q.draw->PopClipRect();
            }
            if (!count.empty())
                draw_text(q, ImVec2(cx - q.measure(count.c_str(), 12 * k) * 0.5f, cy + 26 * k), count, q.white(0.4f),
                          12 * k);
        }
    }
    if (max_scroll > 0) {
        const float track = visible_h - 8 * k;
        const float thumb = std::max(24 * k, track * visible_h / (content_h + 8 * k));
        const float y = list_clip.min.y + 4 * k + (track - thumb) * std::clamp(scroll_ / max_scroll, 0.0f, 1.0f);
        p.draw->AddRectFilled(ImVec2(right + 7 * k, y), ImVec2(right + 9.5f * k, y + thumb), p.white(0.2f), 2 * k);
    }
}
}
