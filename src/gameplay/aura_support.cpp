#include "aura.hpp"
#include "onyx/jni.hpp"

namespace onyx::gameplay {
bool Protocol::poll(Api& g) {
    if (!probed) {
        probed = true;
        jobject vfp;
        try { vfp = g.call("loadClass", g.text("com.viaversion.viafabricplus.ViaFabricPlus")); }
        catch (const JavaError& error) {
            if (g.call<bool>("classNotFound", error.error.get())) return false;
            throw;
        }
        auto impl = g.method(vfp, "getImpl");
        implementation.reset(g.env, g.invoke(impl, nullptr));
        target.reset(g.env, g.method(g.call("returnType", impl), "getTargetVersion"));
        auto type = g.call("loadClass", g.text("com.viaversion.viaversion.api.protocol.version.ProtocolVersion"));
        v18.reset(g.env, g.call("constant", type, g.text("v1_8")));
        older.reset(g.env, g.method(type, "olderThanOrEqualTo", {type}));
        present = true;
    }
    if (!present) return false;
    auto next = g.invoke(target, implementation);
    if (!next) throw std::runtime_error("VFP returned no target protocol");
    bool changed = version.value && !g.call<bool>("equal", next, version.value);
    version.reset(g.env, next);
    return changed;
}
bool Protocol::legacy(Api& g) {
    return present && g.call<bool>("booleanValue", g.invoke(older, version, {v18}));
}
void Protocol::reset(Api& g) {
    probed = present = false;
    for (Ref* ref : {&implementation, &version, &v18, &target, &older}) ref->reset(g.env);
}
bool Friends::valid(Api& g, const std::u16string& name) {
    if (name.empty() || name.size() > 32) return false;
    for (char16_t c : name) if (g.call<bool>("whitespace", static_cast<int>(c)) || g.call<bool>("control", static_cast<int>(c))) return false;
    return true;
}
void Friends::load(Api& g, const Host& host) {
    if (file.value) return;
    auto path = g.call("resolve", g.call("path", g.text(host.storage())), g.text("friends.json"));
    names.clear();
    if (g.call<bool>("regularFile", path)) {
        auto root = g.call("jsonParse", g.call("read", path));
        auto entries = g.call("jsonGet", root, g.text("friends"));
        if (entries && g.call<bool>("jsonArray", entries)) {
            auto iterator = g.call("iterator", g.call("jsonEntries", entries));
            while (g.call<bool>("hasNext", iterator)) {
                LocalFrame frame(g.env, 32); if (!frame) { check(g.env); throw std::runtime_error("JNI local frame failed"); }
                auto entry = g.call("next", iterator);
                try {
                    auto name = g.string(g.call("jsonString", entry));
                    if (valid(g, name)) {
                        auto key = g.string(g.call("lower", g.text(name)));
                        if (std::none_of(names.begin(), names.end(), [&](const auto& item) { return item.first == key; }))
                            names.emplace_back(std::move(key), std::move(name));
                    }
                } catch (const JavaError& error) {
                    if (!g.call<bool>("runtimeException", error.error.get())) throw;
                }
            }
        }
    }
    file.reset(g.env, path);
}
bool Friends::contains(Api& g, jobject name) {
    if (!name) return false;
    auto key = g.string(g.call("lower", name));
    return std::any_of(names.begin(), names.end(), [&](const auto& item) { return item.first == key; });
}
std::u16string Friends::command(Api& g, const Host& host, const std::u16string& line) {
    load(g, host);
    std::vector<std::u16string> words;


    std::size_t first = 0, last = line.size();
    while (first < last && g.call<bool>("whitespace", static_cast<int>(line[first]))) ++first;
    while (last > first && g.call<bool>("whitespace", static_cast<int>(line[last - 1]))) --last;
    const auto space = [](char16_t c) { return c == u' ' || (c >= u'\t' && c <= u'\r'); };
    for (auto i = first; i < last;) {
        if (space(line[i])) { ++i; continue; }
        auto start = i; while (i < last && !space(line[i])) ++i;
        words.emplace_back(line.substr(start, i - start));
    }
    auto action = words.size() > 1 ? g.string(g.call("lower", g.text(words[1]))) : u"list";
    if (action == u"list") {
        auto sorted = names;
        std::sort(sorted.begin(), sorted.end(), [&](const auto& a, const auto& b) {
            LocalFrame frame(g.env, 8); if (!frame) { check(g.env); throw std::runtime_error("JNI frame failed"); }
            return g.call<int>("compareNames", g.text(a.second), g.text(b.second)) < 0;
        });
        if (sorted.empty()) return u"No friends added.";
        std::u16string result = u"Friends: ";
        for (const auto& item : sorted) { if (result != u"Friends: ") result += u", "; result += item.second; }
        return result;
    }
    auto before = names;
    std::u16string result;
    if (action == u"clear" && words.size() == 2) {
        auto count = std::to_string(names.size());
        result = u"Removed " + std::u16string(count.begin(), count.end()) + u" friends.";
        names.clear();
    } else if (words.size() == 3 && valid(g, words[2]) && (action == u"add" || action == u"remove")) {
        auto key = g.string(g.call("lower", g.text(words[2])));
        auto found = std::find_if(names.begin(), names.end(), [&](const auto& item) { return item.first == key; });
        if (action == u"add") {
            result = (found == names.end() ? u"Added friend " : u"Already a friend: ") + words[2];
            if (found == names.end()) names.emplace_back(key, words[2]);
        } else {
            result = (found != names.end() ? u"Removed friend " : u"Not a friend: ") + words[2];
            if (found != names.end()) names.erase(found);
        }
    } else return u"Usage: .friend add|remove <name>, .friend list, .friend clear";
    try { save(g); }
    catch (...) { names = std::move(before); throw; }
    return result;
}
void Friends::save(Api& g) {
    auto parent = g.call("parent", file.value);
    g.call<void>("directories", parent);
    auto temp = g.call("tempFile", parent);
    try {
        auto root = g.call("newJson"), entries = g.call("newJsonArray");
        g.call<void>("jsonVersion", root, 1);
        for (const auto& name : names) {
            LocalFrame frame(g.env, 8); if (!frame) { check(g.env); throw std::runtime_error("JNI frame failed"); }
            g.call<void>("jsonAdd", entries, g.text(name.second));
        }
        g.call<void>("jsonPut", root, g.text("friends"), entries);
        g.call<void>("write", temp, g.call("jsonText", root));
        try { g.call<void>("atomicMove", temp, file.value); }
        catch (const JavaError& error) {
            if (!g.call<bool>("atomicUnsupported", error.error.get())) throw;
            g.call<void>("replaceMove", temp, file.value);
        }
    } catch (...) {
        try { g.call<void>("deleteFile", temp); } catch (...) {                                }
        throw;
    }
    g.call<void>("deleteFile", temp);
}
std::pair<bool, std::u16string> NextGame::command(Api& g) {
    if (!g.call("connection")) return {false, u"Not connected to a server."};
    if (g.string(g.call("serverAddress")).find(u"hypixel") == std::u16string::npos)
        return {false, u".next only works on Hypixel."};
    g.call<void>("sendCommand", g.text("locraw"));
    pending = true;
    deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    return {true, u"Finding your game..."};
}
bool NextGame::receive(Api& g, const Host& host, jobject packet) {


    if (!pending || !g.call<bool>("sameThread")) return false;
    const auto say = [&](const std::u16string& text, bool good) {
        if (host.chat) host.chat(g.env, std::string(text.begin(), text.end()), good);
    };
    if (std::chrono::steady_clock::now() > deadline) {
        pending = false;
        say(u"Hypixel never said which game you are in. Try .next again.", false);
        return false;
    }
    auto text = g.call("systemChatText", packet);
    if (!text) return false;
    auto line = g.string(text);
    if (!line.starts_with(u"{\"server\"")) return false;
    pending = false;
    std::u16string found;
    try {
        auto root = g.call("jsonParse", text);
        if (auto value = g.call("jsonGet", root, g.text("mode")))
            found = g.string(g.call("lower", g.call("jsonString", value)));
    } catch (const JavaError& error) {
        if (!g.call<bool>("runtimeException", error.error.get())) throw;
    }

    const bool usable = !found.empty() && found != u"lobby"
        && std::all_of(found.begin(), found.end(), [](char16_t c) { return c < 128 && c > ' '; });
    if (usable) mode = found;
    if (mode.empty()) {
        say(u"You are not in a game. Join one, then .next queues the next.", false);
        return true;
    }
    g.call<void>("sendCommand", g.text(u"play " + mode));
    say(u"Queueing " + mode, true);
    return true;
}
}
