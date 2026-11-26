#pragma once






#include "hypixel_gui/buyer.hpp"
#include "hypixel_gui/catalog.hpp"
#include "hypixel_gui/favourites.hpp"
#include "hypixel_gui/frame.hpp"
#include "ui/widgets.hpp"
#include <array>
#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

namespace onyx::hypixel_gui {
struct Style {
    float scale = 1;
    bool resources = true;
    bool reduced = false;
};

class Ui {
public:



    void draw(const ui::Painter& p, const View& view, const Input& input, const Style& style, ImVec2 display,
              float gui_scale, float delta, Favourites& favourites, Catalog& catalog, std::vector<Click>& clicks,
              std::vector<Icon>& icons, bool& hold_escape, std::vector<std::string>& journal);


    void idle(float delta);

    bool fading() const { return shown_ && open_.value > 0; }


    void fade(const ui::Painter& p, const Style& style, ImVec2 display, float gui_scale, float delta,
              Favourites& favourites, Catalog& catalog);


    void hotkeys(const View& view, const Input& input, float delta, Catalog& catalog, std::vector<Click>& clicks,
                 std::vector<std::string>& journal);
    void reset();

private:
    struct Row {
        bool header = false;
        std::string text;
        Item item;
        std::string category;
        int number = -1;
    };
    void rebuild(const Favourites& favourites, const Catalog& catalog);
    void toggle_favourite(Favourites& favourites, const Row& row);


    static constexpr const char* favourites_page = "\x01" "favourites";
    static constexpr const char* all_page = "\x01" "all";
    std::string page_;
    std::string search_;
    std::vector<Row> rows_;
    uint64_t rows_catalog_ = 0, rows_favourites_ = 0;
    std::string rows_page_, rows_search_;
    bool rows_valid_ = false;

    Buyer buyer_;

    std::vector<Want> wants_;
    uint64_t wants_favourites_ = 0, wants_catalog_ = 0;
    bool shown_ = false;


    bool first_read_ = false;
    ui::Motion setup_, setup_bar_;
    float absent_ = 0;


    std::chrono::steady_clock::time_point last_drawn_{};
    uint64_t learned_version_ = ~0ull;
    int learned_container_ = -1;
    ui::Motion open_, page_y_;

    View last_view_;
    std::array<int, 4> last_resources_{-1, -1, -1, -1};
    std::array<int, 8> last_categories_{-1, -1, -1, -1, -1, -1, -1, -1};
    bool closing_ = false;
    float scroll_ = 0, scroll_target_ = 0;
    float clock_ = 0;


    struct Drag {
        bool pending = false, dragging = false, all = false;
        std::string key;
        ImVec2 from{};
    };
    Drag drag_;
    std::unordered_map<std::string, ui::Motion> hover_;
    std::unordered_map<std::string, float> flash_, shake_;
};
}
