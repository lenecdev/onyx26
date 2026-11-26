#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace onyx::accounts {
struct Account {
    std::string type = "offline", name, uuid, access, refresh, flavour = "legacy", xuid;
    std::int64_t expires{}, added{};
    bool premium{};
    std::array<std::uint32_t, 64> head{};
    std::int64_t head_at{};
    bool has_head{};
};
struct Proxy {
    bool enabled{}, auth{};
    std::string protocol = "socks5", address, username, password;
};

struct Product {
    std::string id, name, category, type, description;
    std::int64_t price{}, stock{};
    bool pinned{};
};


struct Order {
    std::string id, product, status, content;
    std::int64_t timestamp{};
};
struct View {
    std::vector<Account> accounts;
    Proxy proxy;
    std::string session, message = "Loading accounts...", url;
    int active = -1;
    bool busy = true, ready{}, error{}, can_restore{};



    std::string store_key, store_user, store_last;
    std::int64_t store_balance = -1;
    bool store_ready{};
    std::vector<Product> products;
    std::vector<Order> orders;
};
enum class Action { add_offline, add_access, add_refresh, browser, login, refresh, remove, restore, proxy, probe, cancel,
                    store_connect, store_buy, store_orders, store_login,
                    save_heads };
struct Request {
    Action action{};
    int index = -1;
    int count = 1;
    std::string value;
    bool premium{};
    Proxy proxy;
};
View view();
void submit(Request request);
void request_head(const std::string& uuid);
const char* clipboard_get();
void clipboard_set(const char* text);

std::string session_name();
}
