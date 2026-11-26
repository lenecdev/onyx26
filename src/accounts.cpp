#include "accounts.hpp"
#include "accounts_jni.hpp"
#include "config_directory.hpp"
#include "onyx/jni.hpp"
#include <algorithm>
#include <cctype>
#include <atomic>
#include <charconv>
#include <chrono>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>

namespace onyx::accounts {
namespace {
constexpr const char* azure_id = "c36a9fb6-4f2a-41ff-90bd-ae7cc92031eb";
constexpr const char* redirect = "http://127.0.0.1:1337/";
constexpr const char* scope = "XboxLive.SignIn XboxLive.offline_access";
struct Result { View view; jobject session{}; bool restore{}, switching{}, online{}, background_save{}; };
struct Metadata {
    jobject session{}, properties{}, profile{};
    std::uint64_t generation{};
    std::string error;
};
struct Head {
    std::vector<std::uint32_t> pixels;
    std::int64_t fetched{}, retry{};
};
struct State {
    std::mutex lifecycle;
    std::mutex mutex;
    View view;
    std::optional<Request> request;
    std::optional<Result> result;
    std::thread worker, avatar_worker, metadata_worker;
    std::optional<Metadata> metadata_pending, metadata_result;
    std::uint64_t metadata_generation{}, metadata_running{};
    std::string metadata_error;
    bool avatar_done{}, avatars_dirty{};
    std::deque<std::string> avatar_queue;
    std::unordered_set<std::string> avatar_pending;
    std::unordered_map<std::string, Head> avatars;
    std::atomic<bool> cancelled{};
    JavaVM* vm{};
    jclass io{}, session{};
    jmethodID invoke{}, cancel{}, failure{}, prepare{}, snapshot{}, install{}, properties{}, profile{}, metadata{};
    jobject launcher{};
    std::string launcher_name;
    bool started{}, stopped = true;
};
State& state() { static auto* s = new State; return *s; }
std::int64_t now() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}
std::string http_reason(const std::string& status) {
    if (status == "401") return "access token is invalid or expired; replace it or sign in again";
    if (status == "403") return "access was denied by the service; check account permissions or app approval";
    if (status == "404") return "no Minecraft profile was found; check Java Edition ownership and profile setup";
    if (status == "429") return "rate limited; wait before retrying";
    if (status.size() == 3 && status[0] == '5') return "service unavailable; try again later";
    return "request rejected";
}
void check(JNIEnv* env, const char* message) {
    if (!env->ExceptionCheck()) return;
    auto exception = env->ExceptionOccurred(); env->ExceptionClear();
    std::string detail;
    auto& s = state();
    if (s.io && s.failure) {
        auto code = static_cast<jstring>(env->CallStaticObjectMethod(s.io,s.failure,exception));
        if (!env->ExceptionCheck() && code) {
            const char* bytes = env->GetStringUTFChars(code,nullptr);
            if (bytes) { detail = bytes; env->ReleaseStringUTFChars(code,bytes); }
        }
        if (env->ExceptionCheck()) env->ExceptionClear();
        if (code) env->DeleteLocalRef(code);
    }
    env->DeleteLocalRef(exception);


    std::string reason;
    if (detail.starts_with("http:")) {
        const auto status = detail.substr(5);
        reason = http_reason(status) + " (HTTP " + status + ")";
    } else if (detail == "timeout") reason = "network request timed out";
    else if (detail == "dns") reason = "could not resolve the service or proxy hostname";
    else if (detail == "connect") reason = "could not connect to the service or configured proxy";
    else if (detail == "tls") reason = "TLS connection failed";
    else if (detail == "permission") reason = "file access denied";
    else if (detail == "bind") reason = "local sign-in port 1337 is already in use";
    else if (detail == "mapping") reason = "Minecraft 26.2 adapter field or method is unavailable";
    else if (detail == "credentials") reason = "access token was rejected; replace it or sign in again";
    else if (detail == "banned") reason = "this Minecraft account is banned from multiplayer";
    else if (detail == "rename") reason = "Minecraft requires a username change before this account can play";
    else if (detail == "privileges") reason = "account privileges do not allow this operation; review Xbox privacy/family settings";
    else if (detail == "json") reason = "invalid JSON data";
    else if (detail == "unavailable") reason = "authentication service unavailable; retry after checking connectivity";
    else if (detail == "io") reason = "I/O operation failed";
    else if (detail == "argument") reason = "invalid account data or proxy configuration";
    else if (detail == "missing") reason = "required Minecraft session object is missing";
    else if (detail == "state") reason = "Minecraft session state changed during the operation";
    else reason = "unexpected adapter failure";
    throw std::runtime_error(std::string(message) + ": " + reason);
}


jstring java_string(JNIEnv* env, const std::string& value) {
    auto type = env->FindClass("java/lang/String"); check(env,"String class unavailable");
    auto ctor = env->GetMethodID(type,"<init>","([BLjava/lang/String;)V"); check(env,"UTF-8 constructor unavailable");
    auto bytes = env->NewByteArray(static_cast<jsize>(value.size())); check(env,"Could not allocate UTF-8 buffer");
    if (!value.empty()) env->SetByteArrayRegion(bytes,0,static_cast<jsize>(value.size()),reinterpret_cast<const jbyte*>(value.data()));
    check(env,"Could not copy UTF-8 data");
    auto charset = env->NewStringUTF("UTF-8"); check(env,"Could not encode charset");
    auto result = static_cast<jstring>(env->NewObject(type,ctor,bytes,charset)); check(env,"Could not decode UTF-8 data");
    env->DeleteLocalRef(bytes); env->DeleteLocalRef(charset); env->DeleteLocalRef(type);
    return result;
}
std::string string(JNIEnv* env, jstring text) {
    if (!text) return {};
    auto type = env->GetObjectClass(text); check(env,"String class unavailable");
    auto method = env->GetMethodID(type,"getBytes","(Ljava/lang/String;)[B"); check(env,"UTF-8 encoder unavailable");
    auto charset = env->NewStringUTF("UTF-8"); check(env,"Could not encode charset");
    auto bytes = static_cast<jbyteArray>(env->CallObjectMethod(text,method,charset)); check(env,"Could not encode account data");
    std::string out(static_cast<std::size_t>(env->GetArrayLength(bytes)), '\0');
    if (!out.empty()) env->GetByteArrayRegion(bytes,0,static_cast<jsize>(out.size()),reinterpret_cast<jbyte*>(out.data()));
    check(env,"Could not read account data");
    env->DeleteLocalRef(bytes); env->DeleteLocalRef(charset); env->DeleteLocalRef(type);
    return out;
}
struct Api {
    JNIEnv* env;
    std::string call(const char* op, std::initializer_list<std::string> args = {}) {
        LocalFrame frame(env, 32);
        if (!frame) throw std::runtime_error("Could not allocate account I/O frame");
        auto type = env->FindClass("java/lang/String"); check(env, "String class unavailable");
        auto array = env->NewObjectArray(static_cast<jsize>(args.size()), type, nullptr);
        check(env, "Could not allocate account arguments");
        jsize i = 0;
        for (const auto& value : args) {
            auto text = java_string(env,value);
            env->SetObjectArrayElement(array, i++, text); check(env, "Could not fill account arguments");
        }
        auto operation = env->NewStringUTF(op); check(env, "Could not encode account operation");
        auto result = static_cast<jstring>(env->CallStaticObjectMethod(state().io, state().invoke, operation, array));
        check(env, (std::string("Account ") + op).c_str());
        return string(env, result);
    }
    std::string get(const std::string& json, const std::string& path) { return call("field", {json, path}); }
    std::string quote(const std::string& value) { return call("quote", {value}); }
    std::string encode(const std::string& value) { return call("encode", {value}); }
    std::string required(const std::string& json, const std::string& path) {
        auto value = get(json,path);
        if (value.empty()) throw std::runtime_error("Incomplete service response: missing " + path);
        return value;
    }
    std::string http(const std::string& url, const std::string& body = {}, const std::string& bearer = {}, bool form = false) {
        if (state().cancelled) throw std::runtime_error("Cancelled");
        const char* service = url.starts_with("https://login.") ? "Microsoft OAuth"
            : url.starts_with("https://user.auth.") ? "Xbox Live login"
            : url.starts_with("https://xsts.") ? "Xbox security"
            : url.starts_with("https://api.mojang.") ? "Premium UUID lookup"
            : url.ends_with("/minecraft/profile") ? "Minecraft profile" : "Minecraft services";
        try {
            return call("request", {url, body.empty() ? "GET" : "POST", body, bearer,
                form ? "application/x-www-form-urlencoded" : "application/json"});
        } catch (const std::exception& e) { throw std::runtime_error(std::string(service)+": "+e.what()); }
    }


    std::string http_key(const std::string& url, const std::string& method, const std::string& key,
                         const std::string& body = {}) {
        if (state().cancelled) throw std::runtime_error("Cancelled");
        try {
            return call("request", {url, method, body, "", "application/json", key});
        } catch (const std::exception& e) { throw std::runtime_error(std::string("Localts store: ")+e.what()); }
    }
    std::string ok(const std::string& response, const char* service) {
        auto status = get(response,"status");
        if (status.size() != 3 || status[0] != '2') {
            const auto code = get(response,"body/XErr");
            std::string reason = http_reason(status);
            if (code == "2148916233") reason = "this Microsoft account has no Xbox profile";
            else if (code == "2148916235") reason = "Xbox Live is unavailable in this region";
            else if (code == "2148916238") reason = "this account must be added to a Microsoft family";
            const auto oauth = get(response,"body/error");
            if (oauth == "invalid_grant") reason = "sign-in expired, was revoked, or is from another app; sign in again";
            else if (oauth == "invalid_client" || oauth == "unauthorized_client") reason = "OAuth app is not authorized for this sign-in";
            else if (oauth == "invalid_scope") reason = "OAuth app does not accept the requested scope";
            else if (oauth == "interaction_required" || oauth == "consent_required") reason = "browser sign-in and consent are required";
            else if (oauth == "access_denied") reason = "sign-in permission was denied";


            auto aad = get(response,"body/error_codes/0");
            if (!aad.empty() && aad.size() <= 10 && std::all_of(aad.begin(),aad.end(),[](char c) { return c >= '0' && c <= '9'; }))
                reason += " (AADSTS" + aad + ")";
            throw std::runtime_error(std::string(service) + ": " + reason + " (HTTP " + status + ")");
        }
        if (get(response,"body").empty()) throw std::runtime_error(std::string(service)+": empty or non-JSON response");
        return get(response,"body");
    }
};
std::int64_t number(const std::string& text, std::int64_t fallback = 0) {
    if (text.empty()) return fallback;
    std::int64_t value{}; auto [end,error] = std::from_chars(text.data(), text.data()+text.size(), value);
    if (error != std::errc{} || end != text.data()+text.size()) throw std::runtime_error("Invalid numeric account data");
    return value;
}
bool valid_name(const std::string& name) {
    return !name.empty() && name.size() <= 16 && std::all_of(name.begin(),name.end(),[](unsigned char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    });
}
std::string trim(std::string text, bool all = false) {
    const auto space = [](unsigned char c) { return c == ' ' || c == '\r' || c == '\n' || c == '\t'; };
    if (all) text.erase(std::remove_if(text.begin(),text.end(),space),text.end());
    else {
        text.erase(text.begin(),std::find_if_not(text.begin(),text.end(),space));
        text.erase(std::find_if_not(text.rbegin(),text.rend(),space).base(),text.end());
    }
    return text;
}



std::string refresh_token_of(const std::string& text) {
    const auto strip = [](std::string line) {
        line = trim(line,true);
        if (const auto colon = line.find(':'); colon != std::string::npos && valid_name(line.substr(0,colon)))
            line.erase(0,colon+1);
        return line;
    };
    std::size_t start = 0;
    while (start <= text.size()) {
        auto end = text.find('\n',start);
        if (end == std::string::npos) end = text.size();
        if (auto line = strip(text.substr(start,end-start)); line.rfind("M.",0) == 0) return line;
        start = end + 1;
    }
    return strip(text);
}
std::string proxy_json(Api& api, const Proxy& p) {
    return "{\"enabled\":" + std::string(p.enabled ? "true" : "false") + ",\"auth\":" + (p.auth ? "true" : "false")
        + ",\"protocol\":" + api.quote(p.protocol) + ",\"address\":" + api.quote(p.address)
        + ",\"username\":" + api.quote(p.username) + ",\"password\":" + api.quote(p.password) + "}";
}
std::string head_json(const Account& a) {
    if (!a.has_head) return {};
    constexpr char digits[] = "0123456789abcdef";
    std::string hex;
    for (auto pixel : a.head)
        for (int shift = 20; shift >= 0; shift -= 4) hex += digits[(pixel >> shift) & 15u];
    return ",\"headRgb\":\""+hex+"\",\"headAt\":"+std::to_string(a.head_at);
}
std::string account_json(Api& api, const Account& a) {
    return "{\"type\":" + api.quote(a.type) + ",\"name\":" + api.quote(a.name) + ",\"uuid\":" + api.quote(a.uuid)
        + ",\"addedAt\":" + std::to_string(a.added) + ",\"accessToken\":" + api.quote(a.access)
        + ",\"refreshToken\":" + api.quote(a.refresh) + ",\"flavour\":" + api.quote(a.flavour)
        + ",\"xuid\":" + api.quote(a.xuid) + ",\"expiresAt\":" + std::to_string(a.expires)
        + ",\"premiumUuid\":" + (a.premium ? "true" : "false") + head_json(a) + "}";
}
std::string filename() {
    const auto path = shared_configs_directory().parent_path() / "accounts.json";
    const auto utf8 = path.u8string(); return {utf8.begin(),utf8.end()};
}
void save(Api& api, View& v) {
    {
        auto& s = state(); std::lock_guard lock(s.mutex);
        for (auto& a : v.accounts) {
            auto it = s.avatars.find(a.uuid);
            if (it != s.avatars.end() && it->second.pixels.size() == a.head.size()) {
                std::copy(it->second.pixels.begin(),it->second.pixels.end(),a.head.begin());
                a.has_head = true; a.head_at = it->second.fetched;
            }
        }
        s.avatars_dirty = false;
    }
    std::string json = "{\"version\":1,\"accounts\":[";
    for (std::size_t i=0; i<v.accounts.size(); ++i) {
        if (i) json += ',';
        json += account_json(api,v.accounts[i]);
    }
    json += "],\"proxy\":" + proxy_json(api,v.proxy)
        + ",\"store\":{\"apiKey\":" + api.quote(v.store_key) + "}}";
    try { api.call("write", {filename(),json}); }
    catch (const std::exception&) {

        v.message += " Account file could not be saved; changes are in memory only."; v.error = true;
    }
}
void load(Api& api, View& v) {
    auto json = api.call("read", {filename()});
    if (json.empty()) { v.ready = true; v.message = "No saved accounts"; return; }
    if (api.get(json,"version") != "1") throw std::runtime_error("Unsupported accounts.json version; file left untouched");
    auto array = api.get(json,"accounts");
    auto count = number(api.call("size", {array}));
    if (count < 0 || count > 4096) throw std::runtime_error("Account list is too large");
    std::vector<Account> entries;
    for (std::int64_t i=0; i<count; ++i) {
        auto row = api.get(array,std::to_string(i)); Account a;
        a.type = api.get(row,"type"); a.name = api.get(row,"name");
        if ((a.type != "offline" && a.type != "access_token" && a.type != "microsoft") || !valid_name(a.name))
            throw std::runtime_error("Unsupported or malformed account entry; file left untouched");
        a.uuid = api.get(row,"uuid"); a.access = api.get(row,"accessToken");
        a.refresh = api.get(row,"refreshToken"); a.flavour = api.get(row,"flavour");
        if (a.flavour.empty()) a.flavour = "legacy";
        a.xuid = api.get(row,"xuid"); a.expires = number(api.get(row,"expiresAt"));
        a.added = number(api.get(row,"addedAt")); a.premium = api.get(row,"premiumUuid") == "true";
        if (!a.uuid.empty()) a.uuid = api.call("normalizeUuid", {a.uuid});
        const auto head = api.get(row,"headRgb"), timestamp = api.get(row,"headAt");
        if (!a.uuid.empty() && head.size() == a.head.size()*6 && !timestamp.empty()) {
            const auto [end,ec] = std::from_chars(timestamp.data(),timestamp.data()+timestamp.size(),a.head_at);
            a.has_head = ec == std::errc{} && end == timestamp.data()+timestamp.size() && a.head_at > 0;
            a.head_at = std::min(a.head_at,now());
            for (std::size_t p=0; a.has_head && p<a.head.size(); ++p) {
                const char* begin = head.data()+p*6;
                const auto [finish,error] = std::from_chars(begin,begin+6,a.head[p],16);
                a.has_head = error == std::errc{} && finish == begin+6;
            }


        }
        entries.push_back(std::move(a));
    }
    Proxy p;
    p.enabled = api.get(json,"proxy/enabled") == "true"; p.auth = api.get(json,"proxy/auth") == "true";
    auto protocol = api.get(json,"proxy/protocol"); if (!protocol.empty()) p.protocol = protocol;
    p.address = api.get(json,"proxy/address"); p.username = api.get(json,"proxy/username"); p.password = api.get(json,"proxy/password");
    api.call("proxy", {proxy_json(api,p)});
    v.store_key = api.get(json,"store/apiKey");
    {
        auto& s = state(); std::lock_guard lock(s.mutex);
        for (const auto& a : entries) if (a.has_head)
            s.avatars[a.uuid] = {{a.head.begin(),a.head.end()},a.head_at,0};
    }
    v.accounts = std::move(entries); v.proxy = std::move(p); v.ready = true; v.message = "Accounts loaded";
}
void profile(Api& api, Account& a) {
    if (trim(a.access).empty()) throw std::runtime_error("No Minecraft access token stored; add a token or sign in again");
    auto response = api.ok(api.http("https://api.minecraftservices.com/minecraft/profile", {}, a.access), "Minecraft profile");
    const auto id = api.call("normalizeUuid", {api.required(response,"id")});
    if (a.uuid != id) { a.has_head = false; a.head_at = 0; }
    a.name = api.required(response,"name"); a.uuid = id;
    if (!valid_name(a.name)) throw std::runtime_error("Minecraft returned an invalid username");
}
void complete(Api& api, Account& a, const std::string& oauth, const std::string& flavour) {
    const auto microsoft = api.required(oauth,"access_token");

    const auto refresh = api.get(oauth,"refresh_token");
    if (!refresh.empty()) a.refresh = refresh;
    if (a.refresh.empty()) throw std::runtime_error("Microsoft returned no refresh token");
    a.flavour = flavour;
    const auto xbl = api.ok(api.http("https://user.auth.xboxlive.com/user/authenticate",
        "{\"Properties\":{\"AuthMethod\":\"RPS\",\"SiteName\":\"user.auth.xboxlive.com\",\"RpsTicket\":"
        + api.quote((flavour == "legacy" ? "t=" : "d=") + microsoft)
        + "},\"RelyingParty\":\"http://auth.xboxlive.com\",\"TokenType\":\"JWT\"}"), "Xbox Live");
    const auto xsts = api.ok(api.http("https://xsts.auth.xboxlive.com/xsts/authorize",
        "{\"Properties\":{\"SandboxId\":\"RETAIL\",\"UserTokens\":[" + api.quote(api.required(xbl,"Token"))
        + "]},\"RelyingParty\":\"rp://api.minecraftservices.com/\",\"TokenType\":\"JWT\"}"), "Xbox security");
    const auto login = api.ok(api.http("https://api.minecraftservices.com/authentication/login_with_xbox",
        "{\"identityToken\":" + api.quote("XBL3.0 x=" + api.required(xbl,"DisplayClaims/xui/0/uhs") + ";"
        + api.required(xsts,"Token")) + "}"), "Minecraft token exchange");
    a.access = api.required(login,"access_token"); a.xuid = api.get(xsts,"DisplayClaims/xui/0/xid");
    a.expires = now() + std::clamp<std::int64_t>(number(api.get(login,"expires_in"),86400),0,604800) * 1000;
    profile(api,a);
}
void refresh(Api& api, Account& a, bool try_both = false) {
    if (a.type == "offline") {
        const auto old_uuid = a.uuid;
        a.uuid = api.call("uuid", {"OfflinePlayer:"+a.name});
        if (a.premium) {
            auto response = api.http("https://api.mojang.com/users/profiles/minecraft/" + api.encode(a.name));
            if (api.get(response,"status") == "200") {
                a.uuid = api.call("normalizeUuid", {api.required(response,"body/id")});
                a.name = api.required(response,"body/name");
            }
        }
        if (a.uuid != old_uuid) { a.has_head = false; a.head_at = 0; }
        return;
    }
    if (a.type == "access_token") { profile(api,a); return; }
    a.refresh = trim(a.refresh,true);
    if (a.refresh.empty()) throw std::runtime_error("No refresh token stored for this account");
    auto exchange = [&](const std::string& flavour) {
        const bool legacy = flavour == "legacy";
        auto response = api.http(legacy ? "https://login.live.com/oauth20_token.srf"
            : "https://login.microsoftonline.com/consumers/oauth2/v2.0/token",
            "client_id=" + api.encode(legacy ? "00000000402b5328" : azure_id) + "&grant_type=refresh_token&refresh_token="
            + api.encode(a.refresh) + "&scope=" + api.encode(legacy ? "service::user.auth.xboxlive.com::MBI_SSL" : scope)
            + (legacy ? "&redirect_uri=" + api.encode("https://login.live.com/oauth20_desktop.srf") : ""), {}, true);
        return response;
    };
    auto flavour = a.flavour;
    auto response = exchange(flavour);
    if (try_both && api.get(response,"status") == "400") {
        std::string live_error;
        try { api.ok(response,"Live OAuth"); } catch (const std::exception& e) { live_error = e.what(); }
        flavour = "azure"; response = exchange(flavour);
        try { api.ok(response,"Azure OAuth"); }
        catch (const std::exception& e) {


            auto reason = [](std::string text, const std::string& prefix) {
                if (text.rfind(prefix,0) == 0) text.erase(0,prefix.size());
                if (auto at = text.find(" (AADSTS"); at != std::string::npos)
                    if (auto end = text.find(')',at); end != std::string::npos) text.erase(at,end-at+1);
                return text;
            };
            const std::string azure_error = e.what();
            if (reason(live_error,"Live OAuth: ") == reason(azure_error,"Azure OAuth: "))
                throw std::runtime_error("Microsoft " + azure_error.substr(std::string("Azure ").size()));
            throw std::runtime_error(live_error+" | "+azure_error);
        }
    }
    complete(api,a,api.ok(response,"Microsoft refresh"),flavour);
}
bool prepare_login(Api& api, Account& a) {


    if (a.type == "microsoft" && (a.access.empty() || (a.expires > 0 && a.expires <= now()+60000))) {
        refresh(api,a); return true;
    }
    if (a.type != "offline" && trim(a.access).empty())
        throw std::runtime_error("No Minecraft access token stored; add a token or sign in again");
    if (a.uuid.empty()) {
        if (a.type == "offline") refresh(api,a); else profile(api,a);
        return true;
    }
    return false;
}
void browser(Api& api, Account& a) {
    const auto nonce = api.call("random"), verifier = api.call("random");
    api.call("listen");
    try {
        const auto url = "https://login.microsoftonline.com/consumers/oauth2/v2.0/authorize?client_id="
            + api.encode(azure_id) + "&redirect_uri=" + api.encode(redirect) + "&response_type=code&scope="
            + api.encode(scope) + "&prompt=select_account&state=" + api.encode(nonce)
            + "&code_challenge_method=S256&code_challenge=" + api.encode(api.call("sha256", {verifier}));
        { std::lock_guard lock(state().mutex); state().view.url = url; state().view.message = "Waiting for Microsoft sign-in in your browser..."; }
        api.call("open", {url});
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes(5);
        while (!state().cancelled && std::chrono::steady_clock::now() < deadline) {
            auto callback = api.call("poll", {nonce});
            if (callback.empty()) continue;
            auto code = api.get(callback,"code");
            if (code.empty()) throw std::runtime_error("Microsoft sign-in was declined");
            api.call("closeCallback");
            auto token = api.ok(api.http("https://login.microsoftonline.com/consumers/oauth2/v2.0/token",
                "client_id=" + api.encode(azure_id) + "&redirect_uri=" + api.encode(redirect)
                + "&grant_type=authorization_code&code=" + api.encode(code) + "&code_verifier=" + api.encode(verifier)
                + "&scope=" + api.encode(scope), {}, true), "Microsoft sign-in");
            complete(api,a,token,"azure"); return;
        }
        throw std::runtime_error(state().cancelled ? "Cancelled" : "Microsoft sign-in timed out");
    } catch (...) { api.call("closeCallback"); throw; }
}
jobject prepare(Api& api, const Account& a) {
    LocalFrame frame(api.env,16);
    if (!frame) throw std::runtime_error("Could not allocate session frame");
    const auto text = [&](const std::string& s) { auto value = api.env->NewStringUTF(s.c_str()); check(api.env,"Could not encode session"); return value; };
    auto name=text(a.name), id=text(a.uuid), token=text(a.type == "offline" ? "-" : a.access), xuid=text(a.xuid);
    auto client=text(a.flavour == "azure" ? azure_id : "");
    auto object = api.env->CallStaticObjectMethod(state().session,state().prepare,name,id,token,xuid,client,
        a.type == "offline" ? JNI_TRUE : JNI_FALSE);
    check(api.env,"Minecraft session construction");
    auto global = api.env->NewGlobalRef(object); check(api.env,"Could not retain session");
    if (!global) throw std::runtime_error("Missing Minecraft session");
    return global;
}



int store_priority(const Product& product) {
    std::string text=product.name+" "+product.category;
    std::transform(text.begin(),text.end(),text.begin(),[](unsigned char c){return std::tolower(c);});
    const auto has=[&](const char* n){ return text.find(n)!=std::string::npos; };
    if (has("hypixel") && has("unbanned")) return 3;
    if (has("hypixel") || has("unbanned")) return 2;
    for (const char* needle : {"non-full","full access","account","minecraft"})
        if (has(needle)) return 1;
    return 0;
}


std::string store_request(Api& api, const std::string& key, const std::string& path,
                          const std::string& method = "GET", const std::string& body = {}) {
    if (trim(key,true).empty()) throw std::runtime_error("Enter your Localts API key first");
    auto response = api.http_key("https://localts.store/v1" + path, method, key, body);
    const auto status = api.get(response,"status");
    if (status == "401") throw std::runtime_error("Localts: API key is missing or invalid");
    if (status == "403") throw std::runtime_error("Localts: this order does not belong to you");
    if (status == "404") throw std::runtime_error("Localts: not found");
    if (status == "400") throw std::runtime_error("Localts: bad request");
    if (status.size() != 3 || status[0] != '2') throw std::runtime_error("Localts: request failed (HTTP " + status + ")");
    const auto out = api.get(response,"body");
    if (out.empty()) throw std::runtime_error("Localts: empty or non-JSON response");
    if (api.get(out,"success") == "false") {
        const auto reason = api.get(out,"error");
        throw std::runtime_error("Localts: " + (reason.empty() ? "request was rejected" : reason));
    }
    return out;
}
void store_load(Api& api, View& v, const std::string& key) {
    const auto me = store_request(api,key,"/me");
    v.store_user = api.get(me,"username");
    v.store_balance = number(api.get(me,"balance"),0);
    const auto catalogue = store_request(api,key,"/products");
    const auto array = api.get(catalogue,"products");
    std::vector<Product> products;
    if (!array.empty()) {
        const auto count = number(api.call("size", {array}));
        for (std::int64_t i=0; i<count && i<4096; ++i) {
            const auto row = api.get(array,std::to_string(i)); Product product;
            product.id = api.get(row,"id"); product.name = api.get(row,"name");
            product.category = api.get(row,"category"); product.type = api.get(row,"type");
            product.description = api.get(row,"description");
            product.price = number(api.get(row,"priceInCredits"),0);
            product.stock = number(api.get(row,"stock"),0);
            product.pinned = store_priority(product) > 0;
            if (!product.id.empty()) products.push_back(std::move(product));
        }
    }


    std::stable_sort(products.begin(),products.end(),
        [](const Product& a,const Product& b) { return store_priority(a) > store_priority(b); });
    v.products = std::move(products); v.store_ready = true;
    v.message = "Localts: " + std::to_string(v.products.size()) + " products, "
        + std::to_string(v.store_balance) + " credits";
}





int store_buy(Api& api, View& v, const std::string& id, int amount) {
    const auto key = v.store_key;
    v.store_last.clear();
    std::string content, name, order;
    int attempts = 0;
    constexpr int max_attempts = 12;
    while (content.empty() && attempts < max_attempts && !state().cancelled) {
        ++attempts;
        v.message = "Localts: buying... (try " + std::to_string(attempts) + "/" + std::to_string(max_attempts) + ")";
        const auto purchase = store_request(api,key,
            "/products/" + api.encode(id) + "/purchase?amount=" + std::to_string(std::max(1,amount)), "POST");
        order = api.get(purchase,"orderId");
        if (order.empty()) throw std::runtime_error("Localts: no order id was returned");
        const auto suffix = " (try " + std::to_string(attempts) + "/" + std::to_string(max_attempts) + ")";
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(180);
        bool packaged = false;
        while (!state().cancelled) {
            const auto detail = store_request(api,key,"/orders/get-order?id=" + api.encode(order));
            if (api.get(detail,"status") == "PACKAGED") {
                name = api.get(detail,"product-name");
                content = api.get(detail,"items/0/content");
                packaged = true; break;
            }
            v.message = "Localts: order placed, waiting for delivery..." + suffix;
            if (std::chrono::steady_clock::now() >= deadline)
                throw std::runtime_error("Localts: order " + order + " is still being packaged; check the Orders tab later");
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }
        if (packaged && content.empty()) v.message = "Localts: refunded (no valid account), retrying..." + suffix;
    }
    if (state().cancelled) throw std::runtime_error("Cancelled");
    v.store_last = content;
    if (content.empty()) {
        v.message = "Localts: no valid account after " + std::to_string(attempts) + " tries; all were refunded";
        return -1;
    }


    if (v.accounts.size() >= 4096) throw std::runtime_error("Account limit reached");
    v.message = "Localts: validating " + (name.empty() ? std::string("account") : name) + "...";
    Account a; a.added = now(); a.type = "microsoft"; a.refresh = refresh_token_of(content);
    refresh(api,a,true);
    v.accounts.push_back(std::move(a));
    save(api,v);
    return static_cast<int>(v.accounts.size()) - 1;
}
void store_orders(Api& api, View& v) {
    const auto key = v.store_key;
    const auto listing = store_request(api,key,"/orders?page=0&size=25");
    const auto array = api.get(listing,"orders");
    std::vector<Order> orders;
    if (!array.empty()) {
        const auto count = number(api.call("size", {array}));
        for (std::int64_t i=0; i<count && i<25; ++i) {
            if (state().cancelled) break;
            const auto row = api.get(array,std::to_string(i)); Order order;
            order.id = api.get(row,"id");
            order.product = api.get(row,"productId");
            order.timestamp = number(api.get(row,"timestamp"),0);
            if (order.id.empty()) continue;

            try {
                const auto detail = store_request(api,key,"/orders/get-order?id=" + api.encode(order.id));
                order.status = api.get(detail,"status");
                const auto product = api.get(detail,"product-name");
                if (!product.empty()) order.product = product;
                order.content = api.get(detail,"items/0/content");
            } catch (...) { order.status = "?"; }
            orders.push_back(std::move(order));
        }
    }
    v.orders = std::move(orders);
    v.message = "Localts: " + std::to_string(v.orders.size()) + " orders";
}
void work(View v, std::optional<Request> request) {
    auto& s = state(); Result result{std::move(v)}; JNIEnv* env{};
    if (s.vm->AttachCurrentThreadAsDaemon(reinterpret_cast<void**>(&env),nullptr) != JNI_OK) {
        result.view.message = "Could not attach the account I/O worker"; result.view.error = true;
    } else {
        Api api{env};
        try {
            if (!request) load(api,result.view);
            else {
                auto& r = *request; auto& v = result.view;
                result.background_save = r.action == Action::save_heads;
                if (!result.background_save) v.error = false;
                result.switching = r.action == Action::login || r.action == Action::restore || r.action == Action::proxy;
                if (r.action == Action::save_heads) { save(api,v); }
                else if (r.action == Action::proxy) {
                    api.call("proxy", {proxy_json(api,r.proxy)}); v.proxy = r.proxy; v.message = "Proxy settings saved"; save(api,v);
                    if (v.active >= 0 && v.active < static_cast<int>(v.accounts.size())) {
                        auto& a = v.accounts[static_cast<std::size_t>(v.active)];
                        try { if (prepare_login(api,a)) save(api,v); }
                        catch (...) { if (a.type == "microsoft") save(api,v); throw; }
                        result.session = prepare(api,a); result.online = a.type != "offline";
                    }
                } else if (r.action == Action::probe) {
                    Proxy probe = v.proxy; probe.auth = true;
                    if (!probe.enabled) throw std::runtime_error("Enable and save a proxy before testing it");
                    api.call("proxy", {proxy_json(api,probe)});
                    try { api.ok(api.http("https://api.minecraftservices.com/publickeys"),"Proxy probe"); }
                    catch (...) { api.call("proxy", {proxy_json(api,v.proxy)}); throw; }
                    api.call("proxy", {proxy_json(api,v.proxy)}); v.message = "Proxy HTTPS connection succeeded";
                } else if (r.action == Action::store_connect) {
                    v.store_key = trim(r.value,true);
                    store_load(api,v,v.store_key); save(api,v);
                } else if (r.action == Action::store_buy) {
                    const int idx = store_buy(api,v,r.value,r.count);
                    if (idx >= 0) {
                        result.switching = true;
                        auto& a = v.accounts[static_cast<std::size_t>(idx)];
                        result.session = prepare(api,a); result.online = a.type != "offline";
                        v.active = idx; v.session = a.name;
                        v.message = "Logged in as " + a.name;
                    }
                } else if (r.action == Action::store_login) {
                    if (refresh_token_of(r.value).empty()) throw std::runtime_error("This order has no account to log into");
                    if (v.accounts.size() >= 4096) throw std::runtime_error("Account limit reached");
                    v.message = "Validating purchased account...";
                    Account a; a.added = now(); a.type = "microsoft"; a.refresh = refresh_token_of(r.value);
                    refresh(api,a,true);
                    v.accounts.push_back(std::move(a));
                    const int idx = static_cast<int>(v.accounts.size()) - 1; save(api,v);
                    result.switching = true;
                    auto& acc = v.accounts[static_cast<std::size_t>(idx)];
                    result.session = prepare(api,acc); result.online = true;
                    v.active = idx; v.session = acc.name; v.message = "Logged in as " + acc.name;
                } else if (r.action == Action::store_orders) {
                    store_orders(api,v);
                } else if (r.action == Action::restore) { result.restore = true; v.message = "Restoring launcher session..."; }
                else if (r.action == Action::remove) {
                    if (r.index < 0 || r.index >= static_cast<int>(v.accounts.size())) throw std::runtime_error("Account no longer exists");
                    v.accounts.erase(v.accounts.begin()+r.index);
                    if (v.active == r.index) v.active = -1; else if (v.active > r.index) --v.active;
                    v.message = "Account removed"; save(api,v);
                } else if (r.action == Action::login || r.action == Action::refresh) {
                    if (r.index < 0 || r.index >= static_cast<int>(v.accounts.size())) throw std::runtime_error("Account no longer exists");
                    auto& a = v.accounts[static_cast<std::size_t>(r.index)];
                    bool changed = false;
                    try {
                        if (r.action == Action::refresh) { refresh(api,a); changed = true; }
                        else changed = prepare_login(api,a);
                    } catch (...) { if (a.type == "microsoft") save(api,v); throw; }
                    v.message = r.action == Action::refresh ? "Updated " + a.name : "Selecting " + a.name;
                    if (changed) save(api,v);
                    if (r.action == Action::login) {
                        result.session = prepare(api,a); result.online = a.type != "offline";
                        v.active = r.index; v.session = a.name;
                    }
                } else {
                    if (v.accounts.size() >= 4096) throw std::runtime_error("Account limit reached");
                    Account a; a.added = now();
                    if (r.action == Action::add_offline) {
                        a.name = trim(r.value); a.premium = r.premium;
                        if (!valid_name(a.name)) throw std::runtime_error("Use 1-16 letters, digits or underscores for an offline name");
                        refresh(api,a);
                    } else if (r.action == Action::add_access) {
                        a.type = "access_token"; a.access = trim(r.value); profile(api,a);
                    } else if (r.action == Action::add_refresh) {
                        a.type = "microsoft"; a.refresh = refresh_token_of(r.value); refresh(api,a,true);
                    } else if (r.action == Action::browser) { a.type = "microsoft"; browser(api,a); }
                    if (s.cancelled) throw std::runtime_error("Cancelled");
                    v.message = "Added " + a.name; v.accounts.push_back(std::move(a)); save(api,v);
                }
            }
        } catch (const std::exception& e) { result.view.message = e.what(); result.view.error = true; }
        catch (...) { result.view.message = "Unexpected account operation failure"; result.view.error = true; }
        if (s.cancelled && result.session) { env->DeleteGlobalRef(result.session); result.session = nullptr; }
        s.vm->DetachCurrentThread();
    }
    result.view.busy = false; result.view.url.clear();
    std::lock_guard lock(s.mutex); s.result = std::move(result);
}
void release_metadata(JNIEnv* env, Metadata& value) {
    for (auto object : {value.session,value.properties,value.profile}) if (object) env->DeleteGlobalRef(object);
    value.session = value.properties = value.profile = nullptr;
}
bool metadata_current(std::uint64_t generation) {
    auto& s = state(); std::lock_guard lock(s.mutex);
    return generation == s.metadata_generation;
}
void metadata_work(Metadata result) {
    auto& s = state(); JNIEnv* env{};
    if (s.vm->AttachCurrentThreadAsDaemon(reinterpret_cast<void**>(&env),nullptr) != JNI_OK)
        result.error = "Could not attach the session metadata worker";
    else {
        const auto fetch = [&](jmethodID method, const char* stage, jobject& retained) {
            if (!metadata_current(result.generation)) return;
            try {
                LocalFrame frame(env,16);
                if (!frame) throw std::runtime_error("Could not allocate session metadata frame");
                auto object = env->CallStaticObjectMethod(s.session,method,result.session); check(env,stage);
                if (!object) throw std::runtime_error(std::string(stage)+": service returned no data");
                retained = env->NewGlobalRef(object); check(env,"Could not retain session metadata");


                env->CallStaticVoidMethod(s.session,s.metadata,result.session,
                    method == s.properties ? object : nullptr,method == s.profile ? object : nullptr);
                check(env,"Minecraft session metadata installation");
            } catch (const std::exception& e) {
                if (!result.error.empty()) result.error += "; ";
                result.error += e.what();
            }
        };
        fetch(s.properties,"Minecraft account permissions",result.properties);
        fetch(s.profile,"Minecraft session profile",result.profile);
        s.vm->DetachCurrentThread();
    }
    std::lock_guard lock(s.mutex); s.metadata_result = std::move(result);
}
void head_work(std::string uuid) {
    auto& s = state(); JNIEnv* env{}; std::vector<std::uint32_t> pixels;
    if (s.vm->AttachCurrentThreadAsDaemon(reinterpret_cast<void**>(&env),nullptr) == JNI_OK) {
        try {
            const auto hex = Api{env}.call("head",{uuid});
            if (hex.size() == 1024) {
                std::array<std::uint32_t,128> layers{};
                bool valid = true;
                for (std::size_t i=0; i<layers.size(); ++i) {
                    const char* begin = hex.data()+i*8;
                    const auto [end,ec] = std::from_chars(begin,begin+8,layers[i],16);
                    if (ec != std::errc{} || end != begin+8) valid = false;
                }
                if (valid) for (std::size_t i=0; i<64; ++i) {
                    const auto alpha = layers[i+64] >> 24;
                    std::uint32_t rgb = 0;
                    for (unsigned shift : {0u,8u,16u}) {
                        const auto base = (layers[i] >> shift) & 255u;
                        const auto hat = (layers[i+64] >> shift) & 255u;
                        rgb |= ((base*(255-alpha)+hat*alpha+127)/255) << shift;
                    }
                    pixels.push_back(rgb);
                }
            }
        } catch (...) {                                                             }
        s.vm->DetachCurrentThread();
    }
    std::lock_guard lock(s.mutex);
    auto& head = s.avatars[uuid];
    if (!pixels.empty()) {
        head.pixels = std::move(pixels); head.fetched = now(); head.retry = 0;
        s.avatars_dirty = true;
    } else head.retry = now()+60000;
    s.avatar_pending.erase(uuid); s.avatar_done = true;
}
}
View view() {
    auto& s = state(); std::lock_guard lock(s.mutex); auto v = s.view;
    for (auto& a : v.accounts) {
        const auto found = s.avatars.find(a.uuid);
        if (found != s.avatars.end() && found->second.pixels.size() == a.head.size()) {
            std::copy(found->second.pixels.begin(),found->second.pixels.end(),a.head.begin());
            a.has_head = true; a.head_at = found->second.fetched;
        }
    }
    if (!v.busy && !v.error) {
        if (!s.metadata_error.empty()) { v.message = s.metadata_error; v.error = true; }
        else if ((s.metadata_pending || (s.metadata_running != 0 && s.metadata_running == s.metadata_generation))
                 && v.message.starts_with("Logged in as ")) v.message += "; loading account services...";
    }
    return v;
}
void request_head(const std::string& uuid) {
    auto& s = state(); std::lock_guard lock(s.mutex);
    if (uuid.empty() || s.stopped || s.avatar_pending.contains(uuid)) return;
    const auto found = s.avatars.find(uuid);
    if (found != s.avatars.end()) {
        if (found->second.retry > now() || (!found->second.pixels.empty() && now()-found->second.fetched < 86400000)) return;
    } else if (s.avatars.size()+s.avatar_pending.size() >= 4096) return;
    s.avatar_pending.insert(uuid); s.avatar_queue.push_back(uuid);
}
void submit(Request request) {
    auto& s = state(); std::lock_guard lock(s.mutex);
    if (request.action == Action::cancel) {
        if (s.request) { s.request.reset(); s.view.busy = false; s.view.message = "Cancelled"; }
        else if (s.view.busy && s.started) s.cancelled = true;
        return;
    }
    if (s.stopped || s.view.busy || !s.view.ready || s.request) return;
    s.view.message = request.action == Action::login ? "Selecting account..."
        : request.action == Action::refresh ? "Updating account..."
        : request.action == Action::store_connect ? "Connecting to Localts..."
        : request.action == Action::store_buy ? "Purchasing from Localts..."
        : request.action == Action::store_orders ? "Loading Localts orders..."
        : request.action == Action::store_login ? "Logging into purchased account..." : "Working...";
    s.request = std::move(request); s.view.busy = true; s.view.error = false;
}
void init(JNIEnv* env, jclass io, jclass session) {
    stop(env);
    auto& s = state(); std::lock_guard lifecycle(s.lifecycle);
    if (s.io) env->DeleteGlobalRef(s.io);
    if (s.session) env->DeleteGlobalRef(s.session);
    s.io = static_cast<jclass>(env->NewGlobalRef(io)); s.session = static_cast<jclass>(env->NewGlobalRef(session));
    check(env,"Could not retain account adapters"); env->GetJavaVM(&s.vm);
    s.failure = env->GetStaticMethodID(io,"failure","(Ljava/lang/Throwable;)Ljava/lang/String;");
    s.invoke = env->GetStaticMethodID(io,"invoke","(Ljava/lang/String;[Ljava/lang/String;)Ljava/lang/String;");
    s.cancel = env->GetStaticMethodID(io,"cancel","()V");
    s.prepare = env->GetStaticMethodID(session,"prepare","(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Z)[Ljava/lang/Object;");
    s.snapshot = env->GetStaticMethodID(session,"snapshot","()[Ljava/lang/Object;");
    s.install = env->GetStaticMethodID(session,"install","([Ljava/lang/Object;)V");
    s.properties = env->GetStaticMethodID(session,"properties","([Ljava/lang/Object;)Ljava/lang/Object;");
    s.profile = env->GetStaticMethodID(session,"profile","([Ljava/lang/Object;)Ljava/lang/Object;");
    s.metadata = env->GetStaticMethodID(session,"metadata","([Ljava/lang/Object;Ljava/lang/Object;Ljava/lang/Object;)V");
    check(env,"Missing account adapter methods");
    std::lock_guard lock(s.mutex); s.stopped = false; s.cancelled = false; s.started = s.view.ready;
    s.view.busy = !s.view.ready; s.request.reset(); s.result.reset();
}
void resume() {
    auto& s = state(); std::lock_guard lifecycle(s.lifecycle); std::lock_guard lock(s.mutex);
    s.stopped = false; s.cancelled = false;
    if (!s.view.ready) { s.started = false; s.view.busy = true; }
}
void pump(JNIEnv* env, bool home) {
    auto& s = state(); std::lock_guard lifecycle(s.lifecycle); std::unique_lock lock(s.mutex);
    if (s.stopped || !s.io) return;
    if (s.avatar_done) {
        lock.unlock(); if (s.avatar_worker.joinable()) s.avatar_worker.join(); lock.lock(); s.avatar_done = false;
    }
    if (home && !s.cancelled && !s.avatar_worker.joinable() && !s.avatar_queue.empty()) {
        auto uuid = std::move(s.avatar_queue.front()); s.avatar_queue.pop_front();
        s.avatar_worker = std::thread(head_work,std::move(uuid));
    }
    if (s.cancelled) { lock.unlock(); env->CallStaticVoidMethod(s.io,s.cancel); if (env->ExceptionCheck()) env->ExceptionClear(); lock.lock(); }
    if (s.result) {
        Result result = std::move(*s.result); s.result.reset(); lock.unlock();
        if (s.worker.joinable()) s.worker.join();
        const int old_active = s.view.active; const auto old_session = s.view.session;
        try {
            if ((result.session || result.restore) && !s.cancelled) {
                if (!home) throw std::runtime_error("Session ready, but not switched: return home and click the account again");
                if (!s.launcher) {
                    auto original = env->CallStaticObjectMethod(s.session,s.snapshot); check(env,"Could not snapshot launcher session");
                    s.launcher = env->NewGlobalRef(original); env->DeleteLocalRef(original); check(env,"Could not retain launcher session");
                }
                env->CallStaticVoidMethod(s.session,s.install,result.restore ? s.launcher : result.session);
                check(env,"Could not switch sessions; the previous session was retained");
                if (result.restore) { result.view.active = -1; result.view.session = s.launcher_name; result.view.can_restore = false; }
                else result.view.can_restore = true;
                if (!result.view.error) result.view.message = result.restore ? "Restored launcher account" : "Logged in as " + result.view.session;
                {
                    std::lock_guard guard(s.mutex);
                    ++s.metadata_generation; s.metadata_error.clear();
                    if (s.metadata_pending) { release_metadata(env,*s.metadata_pending); s.metadata_pending.reset(); }
                    if (result.online) {
                        s.metadata_pending = Metadata{result.session,nullptr,nullptr,s.metadata_generation,{}};
                        result.session = nullptr;
                    }
                }
            } else if (s.cancelled) {
                if (result.switching) { result.view.active = old_active; result.view.session = old_session; }
                result.view.message = "Cancelled pending work. Completed account-file changes are kept.";
            }
        } catch (const std::exception& e) {
            result.view.active = old_active; result.view.session = old_session;
            result.view.message = e.what(); result.view.error = true;
        }
        if (result.session) env->DeleteGlobalRef(result.session);
        lock.lock();
        if (result.background_save && !result.view.error) {
            result.view.message = s.view.message; result.view.error = s.view.error;
        }
        s.view = std::move(result.view); s.cancelled = false;
        if (s.request) { s.view.busy = true; s.view.message = "Working..."; }
    }
    if (s.metadata_result) {
        auto result = std::move(*s.metadata_result); s.metadata_result.reset();
        lock.unlock(); if (s.metadata_worker.joinable()) s.metadata_worker.join(); lock.lock();
        if (result.generation == s.metadata_generation) s.metadata_error = std::move(result.error);
        s.metadata_running = 0; release_metadata(env,result);
    }
    if (s.metadata_pending && !s.metadata_worker.joinable()) {
        auto pending = std::move(*s.metadata_pending); s.metadata_pending.reset();
        s.metadata_running = pending.generation;
        s.metadata_worker = std::thread(metadata_work,std::move(pending));
    }
    if (!s.started && home) {
        s.started = true; s.cancelled = false;
        if (s.launcher_name.empty()) {
            try { s.launcher_name = Api{env}.call("sessionName"); } catch (...) { s.launcher_name = "Launcher account"; }
            s.view.session = s.launcher_name;
        }
        auto v = s.view; v.accounts.clear(); v.error = false; v.ready = false;
        s.worker = std::thread(work,std::move(v),std::nullopt);
    } else if (s.request && !s.worker.joinable()) {
        auto r = std::move(s.request); s.request.reset(); s.cancelled = false;
        s.worker = std::thread(work,s.view,std::move(r));
    } else if (s.view.ready && s.avatars_dirty && !s.worker.joinable() && !s.view.busy) {


        Request save_request; save_request.action = Action::save_heads;
        s.worker = std::thread(work,s.view,std::move(save_request));
    }
}
void stop(JNIEnv* env) {
    auto& s = state(); std::lock_guard lifecycle(s.lifecycle);
    { std::lock_guard lock(s.mutex); s.stopped = true; s.cancelled = true; s.request.reset(); }
    if (s.io && s.cancel) { env->CallStaticVoidMethod(s.io,s.cancel); if (env->ExceptionCheck()) env->ExceptionClear(); }
    if (s.worker.joinable()) s.worker.join();
    if (s.avatar_worker.joinable()) s.avatar_worker.join();
    if (s.metadata_worker.joinable()) s.metadata_worker.join();
    std::unique_lock lock(s.mutex);
    const auto consume_metadata = [&] {
        if (!s.metadata_result) return;
        if (s.metadata_result->generation == s.metadata_generation) s.metadata_error = s.metadata_result->error;
        release_metadata(env,*s.metadata_result); s.metadata_result.reset(); s.metadata_running = 0;
    };
    consume_metadata();
    if (s.metadata_pending) {
        auto pending = std::move(*s.metadata_pending); s.metadata_pending.reset();
        s.metadata_running = pending.generation;
        lock.unlock();


        s.metadata_worker = std::thread(metadata_work,std::move(pending)); s.metadata_worker.join();
        lock.lock(); consume_metadata();
    }
    s.avatar_queue.clear(); s.avatar_pending.clear(); s.avatar_done = false;
    if (s.result && s.result->session) env->DeleteGlobalRef(s.result->session);
    s.result.reset(); s.view.busy = false; s.view.url.clear();


}
const char* clipboard_get() {
    static thread_local std::string text; auto& s = state(); JNIEnv* env{};
    text.clear();
    if (s.vm && s.io && s.vm->GetEnv(reinterpret_cast<void**>(&env),JNI_VERSION_1_8) == JNI_OK) {
        try { text = Api{env}.call("clipboardGet"); } catch (...) {}
    }
    return text.c_str();
}
std::string session_name() {
    auto& s = state(); JNIEnv* env{};
    if (s.vm && s.io && s.vm->GetEnv(reinterpret_cast<void**>(&env),JNI_VERSION_1_8) == JNI_OK) {
        try { return Api{env}.call("sessionName"); } catch (...) {}
    }
    return {};
}
void clipboard_set(const char* text) {
    auto& s = state(); JNIEnv* env{};
    if (s.vm && s.io && s.vm->GetEnv(reinterpret_cast<void**>(&env),JNI_VERSION_1_8) == JNI_OK) {
        try { Api{env}.call("clipboardSet", {text ? text : ""}); } catch (...) {}
    }
}
}
