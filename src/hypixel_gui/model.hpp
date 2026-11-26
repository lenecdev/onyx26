#pragma once



#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace onyx::hypixel_gui {


struct Run {
    std::string text;
    uint32_t rgb = 0xFFFFFF;
    uint8_t flags = 0;
};
using Line = std::vector<Run>;
inline constexpr uint8_t run_bold = 1, run_italic = 2, run_obfuscated = 16;





Line parse_line(std::string_view encoded, uint32_t fallback);
std::vector<Line> parse_lines(std::string_view encoded, uint32_t fallback);
std::string plain(const Line& line);
std::string trim(std::string_view text);
std::string lower(std::string_view text);

struct RawSlot {
    int count = 0;
    bool foil = false;
    int item = -1;
    std::string path;
    Line name;
    std::vector<Line> lore;
    bool empty() const { return count <= 0; }
};


struct RawMenu {
    int container_id = -1;
    int rows = 0;
    uint64_t version = 0;
    Line title;
    std::vector<RawSlot> slots;
};

enum class Kind {
    Content,
    Tab,
    Action,
    Placeholder,
};
enum class Currency { None, Iron, Gold, Diamond, Emerald, Coins, Tokens, Experience, Other };
enum class Afford { Unknown, Yes, No, Owned, Maxed, Locked };

struct Price {
    int amount = 0;
    Currency currency = Currency::None;
    std::string unit;
    uint32_t rgb = 0xFFFFFF;
    bool valid() const { return currency != Currency::None; }
};

struct Card {
    int slot = -1;
    int row = 0, col = 0;
    Kind kind = Kind::Content;
    std::string path;
    int item = -1;
    Line name;
    std::string title;
    std::string subtitle;
    Line subtitle_line;
    std::string badge;
    uint32_t badge_rgb = 0xAAAAAA;
    std::string action;
    uint32_t action_rgb = 0xFFFF55;
    std::vector<Line> lore;
    Price price;
    Afford afford = Afford::Unknown;
    bool judged = false;
    bool quick_buy = false;
    bool launcher = false;
    bool navigates = false;
    bool selected = false;
    int count = 0;
    bool foil = false;
    uint32_t accent = 0;
};

struct View {
    int container_id = -1;
    uint64_t version = 0;
    int rows = 0;
    Line title_line;
    std::string title;
    std::vector<Card> cards;
    std::vector<int> tabs;
    int active_tab = -1;
    int body_first_row = 0;
    std::vector<int> actions;


    std::array<int, 4> resources{};
    bool priced_in_resources = false;

    bool shop = false;

    std::string category() const;
};

View classify(const RawMenu& menu);
Currency currency_of(std::string_view unit);
uint32_t currency_rgb(Currency currency);

uint32_t legacy_rgb(char code);
}
