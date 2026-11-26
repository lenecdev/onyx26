#pragma once





#include "hypixel_gui/catalog.hpp"
#include "hypixel_gui/frame.hpp"
#include <array>
#include <deque>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace onyx::hypixel_gui {


struct Want {
    std::string key, tier, category;
};

inline constexpr std::array<int, 21> quick_slots{19, 20, 21, 22, 23, 24, 25, 28, 29, 30, 31, 32, 33, 34,
                                                 37, 38, 39, 40, 41, 42, 43};

inline bool quick_buy_picker(const View& view) { return lower(view.title).find("adding to quick buy") != std::string::npos; }

struct Progress {
    enum class State { Queued, Working, Done, Failed };
    State state = State::Queued;
    int bought = 0;
    float age = 0;
};

class Buyer {
public:

    static constexpr float window_wait = 1.5f;

    static constexpr float silence = 2.5f;

    static constexpr float broke_wait = 0.3f;

    static constexpr float click_interval = 0.02f;
    static constexpr int click_cap = 1024;


    void order(const Item& item, const std::string& category, bool all);


    void tick(const View& view, const Catalog& catalog, const std::vector<Want>& wants, int purchases, int refusals,
              float delta, std::vector<Click>& clicks);

    void visit();
    void reset();


    void errands(bool on) { errands_ = on; }

    const Progress* progress(const std::string& key) const;

    void take_journal(std::vector<std::string>& out) { for (auto& line : journal_) out.push_back(std::move(line)); journal_.clear(); }
    bool busy() const { return !queue_.empty(); }
    bool crawling() const { return !crawl_target_.empty(); }
    bool syncing() const { return sync_.stage != Sync::Idle || !sync_pending_.empty(); }

    int sync_done() const { return sync_done_; }
    int sync_total() const { return sync_total_; }

private:
    struct Order {
        std::string key, tier, category;
        std::string target;
        bool skip_quick = false;
        int count = 1;
        bool all = false;
        bool started = false, navigated = false;
        int retries = 0, from_container = -1, container = -1, slot = -1;
        float wait = 0;


        int sent = 0, purchases0 = 0, refusals0 = 0;
        bool counting = false;
        int last_bought = 0, last_have = -1, spent = 0, counted = 0, currency = -1, price = 1;
        std::array<int, 4> last_resources{};
        float stall = 0, broke = 0, cooldown = 0;
    };

    bool run(Order& order, const View& view, const Catalog& catalog, int purchases, int refusals, float delta,
             std::vector<Click>& clicks);

    bool crawl(const View& view, const Catalog& catalog, float delta, std::vector<Click>& clicks);
    bool sync(const View& view, const Catalog& catalog, const std::vector<Want>& wants, float delta,
              std::vector<Click>& clicks);
    void park(const View& view, std::vector<Click>& clicks);
    bool in_quick(const std::string& key, const std::string& tier) const;
    int tab_slot(const View& view, const Catalog& catalog, const std::string& title) const;
    void finish(Order& order, bool ok, int bought);

    void note(const char* format, ...);
    std::vector<std::string> journal_;
    std::deque<Order> queue_;
    std::unordered_map<std::string, Progress> progress_;
    std::string crawl_target_;
    float crawl_wait_ = 0;
    std::unordered_set<std::string> crawl_skipped_;


    struct Sync {
        enum Stage { Idle, Opening, Picking, Placing } stage = Idle;
        int index = -1, from = -1, tries = 0;
        float wait = 0;
    };
    Sync sync_;
    std::vector<int> sync_pending_;
    bool sync_checked_ = false, sync_off_ = false;
    int sync_passes_ = 0, sync_done_ = 0, sync_total_ = 0;

    std::vector<std::pair<std::string, std::string>> quick_;
    int parked_from_ = -1;
    bool errands_ = true;
};
}
