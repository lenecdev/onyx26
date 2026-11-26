#include "hypixel_gui/model.hpp"
#include <algorithm>
#include <cctype>
#include <map>

namespace onyx::hypixel_gui {
namespace {
constexpr uint32_t legacy_table[16]{
    0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xFFAA00, 0xAAAAAA,
    0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF};

int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

uint32_t codepoint(std::string_view bytes) {
    const auto b = [&](size_t i) { return static_cast<uint32_t>(static_cast<unsigned char>(bytes[i])); };
    switch (bytes.size()) {
    case 1: return b(0);
    case 2: return (b(0) & 0x1F) << 6 | (b(1) & 0x3F);
    case 3: return (b(0) & 0x0F) << 12 | (b(1) & 0x3F) << 6 | (b(2) & 0x3F);
    case 4: return (b(0) & 0x07) << 18 | (b(1) & 0x3F) << 12 | (b(2) & 0x3F) << 6 | (b(3) & 0x3F);
    default: return 0;
    }
}
const char* plain_symbol(uint32_t point) {
    switch (point) {
    case 0x2018: case 0x2019: case 0x2032: return "'";
    case 0x201C: case 0x201D: return "\"";
    case 0x2013: case 0x2014: case 0x2212: return "-";
    case 0x2026: return "...";
    case 0x2022: case 0x25CF: case 0x2219: return "\xC2\xB7";
    case 0x25B8: case 0x25B6: case 0x25BA: case 0x27A4: case 0x279C: case 0x2192: case 0x21D2: return ">";
    case 0x2190: case 0x25C0: case 0x25C2: return "<";
    case 0x2191: case 0x21E7: case 0x25B2: return "^";
    case 0x2193: case 0x21E9: case 0x25BC: return "v";
    case 0x2714: case 0x2713: return "+";
    case 0x2716: case 0x2717: case 0x2718: return "x";
    case 0x2605: case 0x2606: case 0x272A: case 0x2729: return "*";
    case 0x2764: return "<3";
    case 0x2B50: return "*";
    default: return nullptr;
    }
}



void append(Line& line, std::string_view text, uint32_t base_rgb, uint8_t base_flags) {
    Run run{{}, base_rgb, base_flags};
    const auto flush = [&] {
        if (run.text.empty()) return;
        if (!line.empty() && line.back().rgb == run.rgb && line.back().flags == run.flags)
            line.back().text += run.text;
        else
            line.push_back(run);
        run.text.clear();
    };
    for (size_t i = 0; i < text.size();) {
        const auto byte = static_cast<unsigned char>(text[i]);

        if (byte == 0xC2 && i + 2 < text.size() && static_cast<unsigned char>(text[i + 1]) == 0xA7) {
            const char code = static_cast<char>(std::tolower(static_cast<unsigned char>(text[i + 2])));
            flush();
            if (const int value = hex(code); value >= 0) { run.rgb = legacy_table[value]; run.flags = 0; }
            else if (code == 'l') run.flags |= run_bold;
            else if (code == 'o') run.flags |= run_italic;
            else if (code == 'n') run.flags |= 4;
            else if (code == 'm') run.flags |= 8;
            else if (code == 'k') run.flags |= run_obfuscated;
            else if (code == 'r') { run.rgb = base_rgb; run.flags = base_flags; }
            i += 3;
            continue;
        }
        size_t width = byte < 0x80 ? 1 : byte >> 5 == 0x6 ? 2 : byte >> 4 == 0xE ? 3 : byte >> 3 == 0x1E ? 4 : 1;
        width = std::min(width, text.size() - i);
        const uint32_t point = codepoint(text.substr(i, width));
        i += width;
        if (point < 0x20) continue;



        if (point <= 0xFF) { run.text.append(text.substr(i - width, width)); continue; }
        if (const char* stand_in = plain_symbol(point)) run.text += stand_in;
    }
    flush();
}
bool contains(std::string_view haystack, std::string_view needle) {
    return haystack.find(needle) != std::string_view::npos;
}
bool starts(std::string_view text, std::string_view prefix) {
    return text.substr(0, prefix.size()) == prefix;
}

std::string strip_bullets(std::string_view text) {
    std::string out(text);
    for (;;) {
        const std::string trimmed = trim(out);
        bool stripped = false;
        for (std::string_view bullet : {">", "-", "\xC2\xBB", "\xC2\xB7"}) {
            if (starts(trimmed, bullet)) { out = trimmed.substr(bullet.size()); stripped = true; break; }
        }
        if (!stripped) return trim(out);
    }
}
bool is_pane(const RawSlot& slot) { return contains(slot.path, "glass_pane"); }
std::string pane_colour(const RawSlot& slot) {
    const auto at = slot.path.find("_stained_glass_pane");
    return at == std::string::npos ? std::string() : slot.path.substr(0, at);
}
bool blank(std::string_view text) { return trim(text).empty(); }
std::string lore_key(const RawSlot& slot) {
    std::string key;
    for (const auto& line : slot.lore) { key += plain(line); key += '\n'; }
    return key;
}
bool lore_blank(const RawSlot& slot) {
    for (const auto& line : slot.lore) if (!blank(plain(line))) return false;
    return true;
}
int parse_amount(std::string_view digits) {
    long value = 0;
    for (char c : digits) {
        if (c == ',' || c == '.' || c == ' ') continue;
        if (!std::isdigit(static_cast<unsigned char>(c))) break;
        value = std::min(value * 10 + (c - '0'), 1000000000L);
    }
    return static_cast<int>(value);
}

bool read_price(const Line& line, Price& price) {
    const std::string text = trim(plain(line));
    const std::string low = lower(text);
    size_t colon = std::string::npos;
    for (std::string_view key : {"cost:", "price:", "costs:", "cost "})
        if (starts(low, key)) { colon = key.size(); break; }
    if (colon == std::string::npos) return false;
    const std::string rest = trim(text.substr(colon));
    size_t digits = 0;
    while (digits < rest.size() && (std::isdigit(static_cast<unsigned char>(rest[digits])) || rest[digits] == ','))
        ++digits;
    if (!digits) return false;
    price.amount = parse_amount(rest.substr(0, digits));
    price.unit = trim(rest.substr(digits));
    price.currency = currency_of(price.unit);
    if (price.currency == Currency::None) price.currency = Currency::Other;
    price.rgb = currency_rgb(price.currency);

    for (auto it = line.rbegin(); it != line.rend(); ++it)
        if (!blank(it->text)) { if (price.currency == Currency::Other) price.rgb = it->rgb; break; }
    return true;
}
bool roman_suffix(std::string_view title, std::string& tier) {
    const auto space = title.rfind(' ');
    if (space == std::string_view::npos) return false;
    const std::string_view last = title.substr(space + 1);
    for (std::string_view numeral : {"I", "II", "III", "IV", "V", "VI"})
        if (last == numeral) { tier = "Tier " + std::string(numeral); return true; }
    return false;
}


void describe(Card& card, const RawSlot& slot) {
    card.title = trim(plain(slot.name));
    card.path = slot.path;
    card.item = slot.item;
    card.name = slot.name;
    card.lore = slot.lore;
    card.count = slot.count;
    card.foil = slot.foil;
    for (const auto& run : slot.name) if (!blank(run.text)) { card.accent = run.rgb; break; }
    bool description_started = false, description_done = false;
    for (const auto& line : slot.lore) {
        const std::string text = trim(plain(line));
        const std::string low = lower(text);
        if (text.empty()) { if (description_started) description_done = true; continue; }
        if (read_price(line, card.price)) continue;
        if (contains(low, "don't have enough") || contains(low, "don\xE2\x80\x99t have enough")
            || contains(low, "not enough") || contains(low, "cannot afford") || contains(low, "can't afford")) {
            card.afford = Afford::No;
            card.judged = true;
            continue;
        }
        if (contains(low, "quick buy")) { card.quick_buy = contains(low, "shift") || contains(low, "sneak"); continue; }
        if (contains(low, "click to purchase") || contains(low, "click to buy") || contains(low, "click to upgrade")) {
            if (card.afford == Afford::Unknown) card.afford = Afford::Yes;
        }
        if (low == "unlocked" || contains(low, "already purchased") || contains(low, "you already have")
            || starts(low, "purchased") || low == "owned" || contains(low, "currently selected")
            || contains(low, "selected!") || low == "selected") {
            if (contains(low, "select")) card.selected = true;
            card.afford = Afford::Owned;
            card.badge = contains(low, "select") ? "Selected" : "Owned";
            card.badge_rgb = 0x55FF55;
            continue;
        }
        if (contains(low, "maxed") || contains(low, "max level") || contains(low, "maximum")) {
            card.afford = Afford::Maxed;
            card.badge = "Maxed";
            card.badge_rgb = 0x55FFFF;
            continue;
        }
        if (low == "locked" || starts(low, "requires") || starts(low, "unlocked at") || starts(low, "unlock")) {
            if (card.afford == Afford::Unknown) card.afford = Afford::Locked;
        }
        if (contains(low, "playing") || contains(low, "players")) {


            const size_t digit = text.find_first_of("0123456789");
            if (digit != std::string::npos && (digit == 0 || contains(low, "currently playing"))) {
                card.badge = std::to_string(parse_amount(std::string_view(text).substr(digit)));

                for (int at = static_cast<int>(card.badge.size()) - 3; at > 0; at -= 3)
                    card.badge.insert(static_cast<size_t>(at), ",");
                card.badge += " playing";
                card.badge_rgb = 0xAAAAAA;
                continue;
            }
        }
        const std::string stripped = strip_bullets(text);
        const std::string action_low = lower(stripped);
        if (starts(action_low, "click to") || starts(action_low, "left-click") || starts(action_low, "left click")
            || starts(action_low, "right-click") || starts(action_low, "right click")
            || starts(action_low, "click here")) {
            card.action = stripped;
            for (const auto& run : line) if (!blank(run.text)) { card.action_rgb = run.rgb; }
            for (std::string_view verb : {"play", "connect", "join", "warp", "teleport", "queue", "spectate"})
                if (contains(action_low, verb)) card.launcher = true;
            for (std::string_view verb : {"view", "browse", "open", "see", "go to", "manage"})
                if (contains(action_low, verb)) card.navigates = true;
            continue;
        }
        if (!description_done && card.subtitle.empty()) {
            card.subtitle = text;
            card.subtitle_line = line;
        }
        description_started = true;
    }
    if (card.badge.empty()) {
        std::string tier;
        if (roman_suffix(card.title, tier)) { card.badge = tier; card.badge_rgb = 0xAAAAAA; }
    }
}

bool action_name(std::string_view title) {
    const std::string low = lower(trim(title));
    for (std::string_view name : {"go back", "back", "close", "exit", "return", "next page", "previous page",
                                  "prev page", "next", "previous", "search", "sort", "filter", "page"})
        if (low == name || starts(low, std::string(name) + " ")) return true;
    return starts(low, "go back") || starts(low, "back to") || starts(low, "return to") || contains(low, " page");
}
}

uint32_t legacy_rgb(char code) {
    const int value = hex(code);
    return value < 0 ? 0xFFFFFF : legacy_table[value];
}

Line parse_line(std::string_view encoded, uint32_t fallback) {
    Line line;
    if (encoded.empty()) return line;
    if (encoded.front() != '\x01') {
        append(line, encoded, fallback, 0);
        return line;
    }
    size_t at = 0;
    while (at < encoded.size()) {
        if (encoded[at] != '\x01' || at + 8 > encoded.size()) break;
        const std::string_view colour = encoded.substr(at + 1, 6);
        const uint8_t flags = static_cast<uint8_t>(std::max(0, encoded[at + 7] - '0'));
        uint32_t rgb = fallback;
        if (colour != "------") {
            rgb = 0;
            for (char c : colour) rgb = rgb << 4 | static_cast<uint32_t>(std::max(0, hex(c)));
        }
        size_t end = encoded.find('\x01', at + 8);
        if (end == std::string_view::npos) end = encoded.size();
        append(line, encoded.substr(at + 8, end - at - 8), rgb, flags);
        at = end;
    }
    return line;
}

std::vector<Line> parse_lines(std::string_view encoded, uint32_t fallback) {
    std::vector<Line> lines;
    if (encoded.empty()) return lines;
    size_t at = 0;
    for (;;) {
        const size_t end = encoded.find('\n', at);
        lines.push_back(parse_line(encoded.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at),
                                   fallback));
        if (end == std::string_view::npos) break;
        at = end + 1;
    }
    return lines;
}

std::string plain(const Line& line) {
    std::string out;
    for (const auto& run : line) out += run.text;
    return out;
}

std::string trim(std::string_view text) {
    size_t begin = 0, end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin]))) ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
    return std::string(text.substr(begin, end - begin));
}

std::string lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

Currency currency_of(std::string_view unit) {
    const std::string low = lower(trim(unit));
    if (starts(low, "iron")) return Currency::Iron;
    if (starts(low, "gold")) return Currency::Gold;
    if (starts(low, "diamond")) return Currency::Diamond;
    if (starts(low, "emerald")) return Currency::Emerald;
    if (starts(low, "coin")) return Currency::Coins;
    if (starts(low, "token")) return Currency::Tokens;
    if (starts(low, "xp") || starts(low, "exp") || starts(low, "level")) return Currency::Experience;
    return low.empty() ? Currency::None : Currency::Other;
}

uint32_t currency_rgb(Currency currency) {
    switch (currency) {
    case Currency::Iron: return 0xE6E6E6;
    case Currency::Gold: return 0xFFC53D;
    case Currency::Diamond: return 0x55FFFF;
    case Currency::Emerald: return 0x3FE07A;
    case Currency::Coins: return 0xFFD34D;
    case Currency::Tokens: return 0x55FF55;
    case Currency::Experience: return 0x9CFF5C;
    default: return 0xFFFFFF;
    }
}

std::string View::category() const {
    if (active_tab < 0 || active_tab >= static_cast<int>(tabs.size())) return {};
    return cards[static_cast<size_t>(tabs[static_cast<size_t>(active_tab)])].title;
}

View classify(const RawMenu& menu) {
    View view;
    view.container_id = menu.container_id;
    view.version = menu.version;
    view.rows = std::clamp(menu.rows, 0, 6);
    view.title_line = menu.title;
    view.title = trim(plain(menu.title));
    const int cells = std::min(view.rows * 9, static_cast<int>(menu.slots.size()));
    view.rows = cells / 9;


    for (size_t i = static_cast<size_t>(cells); i < menu.slots.size(); ++i) {
        const auto& slot = menu.slots[i];
        if (slot.empty()) continue;
        if (slot.path == "iron_ingot") view.resources[0] += slot.count;
        else if (slot.path == "gold_ingot") view.resources[1] += slot.count;
        else if (slot.path == "diamond") view.resources[2] += slot.count;
        else if (slot.path == "emerald") view.resources[3] += slot.count;
    }


    enum class Role { Empty, Filler, Placeholder, Item };
    std::vector<Role> role(static_cast<size_t>(cells), Role::Empty);
    std::map<std::string, int> repeats;
    for (int i = 0; i < cells; ++i) {
        const auto& slot = menu.slots[static_cast<size_t>(i)];
        if (slot.empty()) continue;
        ++repeats[slot.path + "\x1F" + plain(slot.name) + "\x1F" + lore_key(slot)];
    }
    for (int i = 0; i < cells; ++i) {
        const auto& slot = menu.slots[static_cast<size_t>(i)];
        if (slot.empty()) continue;
        const std::string name = lower(trim(plain(slot.name)));
        const bool pane = is_pane(slot);
        const bool nameless = name.empty() && lore_blank(slot);
        if (pane && !name.empty() && (contains(name, "empty") || contains(lower(lore_key(slot)), "quick buy slot"))) {
            role[static_cast<size_t>(i)] = Role::Placeholder;
            continue;
        }
        const int copies = repeats[slot.path + "\x1F" + plain(slot.name) + "\x1F" + lore_key(slot)];
        if (nameless || (pane && name.empty()) || (copies >= 4 && (pane || lore_blank(slot))))
            role[static_cast<size_t>(i)] = Role::Filler;
        else
            role[static_cast<size_t>(i)] = Role::Item;
    }





    const auto at = [&](int row, int col) -> const RawSlot& { return menu.slots[static_cast<size_t>(row * 9 + col)]; };
    int indicator_row = -1, tab_row = -1, active_col = -1;
    for (int row = 1; row < view.rows && indicator_row < 0; ++row) {
        int panes = 0, others = 0, items_above = 0, navigating = 0;
        for (int col = 0; col < 9; ++col) {
            const auto& slot = at(row, col);
            if (!slot.empty()) {
                if (is_pane(slot) && role[static_cast<size_t>(row * 9 + col)] != Role::Placeholder) ++panes; else ++others;
            }
            const auto& above = at(row - 1, col);
            if (!above.empty() && role[static_cast<size_t>((row - 1) * 9 + col)] == Role::Item && !is_pane(above)) {
                ++items_above;
                Card probe;
                describe(probe, above);
                if (probe.navigates && !probe.price.valid()) ++navigating;
            }
        }
        if (panes >= 7 && others == 0 && items_above >= 3 && navigating >= 3 && navigating * 2 >= items_above) {
            indicator_row = row;
            tab_row = row - 1;
        }
    }
    if (indicator_row >= 0) {
        std::map<std::string, int> colours;
        for (int col = 0; col < 9; ++col)
            if (!at(indicator_row, col).empty()) ++colours[pane_colour(at(indicator_row, col))];
        for (int col = 0; col < 9 && active_col < 0; ++col) {
            const std::string colour = pane_colour(at(indicator_row, col));
            if (colour == "lime" || colour == "green") active_col = col;
        }
        for (int col = 0; col < 9 && active_col < 0; ++col)
            if (!at(indicator_row, col).empty() && colours[pane_colour(at(indicator_row, col))] == 1
                && colours.size() > 1) active_col = col;
        for (int col = 0; col < 9; ++col) role[static_cast<size_t>(indicator_row * 9 + col)] = Role::Empty;
    } else {


        for (int row = 0; row < view.rows && tab_row < 0; ++row) {
            int navigating = 0, items = 0, priced = 0;
            for (int col = 0; col < 9; ++col) {
                if (role[static_cast<size_t>(row * 9 + col)] != Role::Item) continue;
                Card probe;
                describe(probe, at(row, col));
                ++items;
                if (probe.navigates) ++navigating;
                if (probe.price.valid()) ++priced;
            }
            if (items >= 4 && navigating * 4 >= items * 3 && priced == 0 && row == 0) tab_row = row;
        }
    }


    std::vector<int> card_of(static_cast<size_t>(cells), -1);
    for (int i = 0; i < cells; ++i) {
        if (role[static_cast<size_t>(i)] != Role::Item && role[static_cast<size_t>(i)] != Role::Placeholder) continue;
        Card card;
        card.slot = i;
        card.row = i / 9;
        card.col = i % 9;
        describe(card, menu.slots[static_cast<size_t>(i)]);
        if (role[static_cast<size_t>(i)] == Role::Placeholder) card.kind = Kind::Placeholder;
        else if (card.row == tab_row) card.kind = Kind::Tab;
        else if (action_name(card.title)) card.kind = Kind::Action;
        card_of[static_cast<size_t>(i)] = static_cast<int>(view.cards.size());
        view.cards.push_back(std::move(card));
    }

    {


        const int last = view.rows - 1;
        if (view.rows >= 3 && last != tab_row) {
            int in_last = 0, elsewhere = 0;
            for (const auto& card : view.cards) {
                if (card.kind == Kind::Tab) continue;
                if (card.row == last) ++in_last; else if (card.kind != Kind::Action) ++elsewhere;
            }
            if (in_last > 0 && in_last <= 3 && elsewhere >= 4)
                for (auto& card : view.cards)
                    if (card.row == last && card.kind == Kind::Content && !card.price.valid())
                        card.kind = Kind::Action;
        }

        for (size_t i = 0; i < view.cards.size(); ++i)
            if (view.cards[i].kind == Kind::Tab) view.tabs.push_back(static_cast<int>(i));
        if (view.tabs.size() < 2) {
            for (int index : view.tabs) view.cards[static_cast<size_t>(index)].kind = Kind::Content;
            view.tabs.clear();
        }
        const std::string title = lower(view.title);
        for (size_t t = 0; t < view.tabs.size() && view.active_tab < 0; ++t)
            if (view.cards[static_cast<size_t>(view.tabs[t])].col == active_col) view.active_tab = static_cast<int>(t);
        for (size_t t = 0; t < view.tabs.size() && view.active_tab < 0; ++t) {
            const std::string name = lower(view.cards[static_cast<size_t>(view.tabs[t])].title);
            if (!name.empty() && (name == title || contains(title, name))) view.active_tab = static_cast<int>(t);
        }
        for (size_t t = 0; t < view.tabs.size() && view.active_tab < 0; ++t)
            if (view.cards[static_cast<size_t>(view.tabs[t])].foil) view.active_tab = static_cast<int>(t);
        if (view.active_tab >= 0) view.cards[static_cast<size_t>(view.tabs[static_cast<size_t>(view.active_tab)])].selected = true;
        if (!view.tabs.empty()) view.body_first_row = (indicator_row >= 0 ? indicator_row : tab_row) + 1;
        for (size_t i = 0; i < view.cards.size(); ++i)
            if (view.cards[i].kind == Kind::Action) view.actions.push_back(static_cast<int>(i));
    }





    int priced = 0, content = 0;
    for (auto& card : view.cards) {
        if (card.kind != Kind::Content && card.kind != Kind::Placeholder) continue;
        ++content;
        if (!card.price.valid()) continue;
        ++priced;
        const int index = card.price.currency == Currency::Iron ? 0 : card.price.currency == Currency::Gold ? 1
            : card.price.currency == Currency::Diamond ? 2 : card.price.currency == Currency::Emerald ? 3 : -1;
        if (index < 0) continue;
        view.priced_in_resources = true;
        if (card.afford == Afford::Unknown || card.afford == Afford::Yes || card.afford == Afford::No) {
            const bool enough = view.resources[static_cast<size_t>(index)] >= card.price.amount;
            card.afford = enough ? Afford::Yes : Afford::No;
            card.judged = !enough;
        }
    }



    const bool shop_tabs = !view.tabs.empty() && lower(view.cards[static_cast<size_t>(view.tabs.front())].title) == "quick buy";
    view.shop = !view.tabs.empty() && (shop_tabs || (priced >= 2 && priced * 10 >= content * 3));
    return view;
}
}
