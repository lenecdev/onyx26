










#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <signal.h>
#include <unistd.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {
using GetInfo = void (*)(dispatch_queue_t, void (^)(CFDictionaryRef));
using GetPlaying = void (*)(dispatch_queue_t, void (^)(Boolean));
GetInfo get_info;
GetPlaying get_playing;
CFStringRef key_title, key_artist, key_duration, key_elapsed, key_timestamp, key_rate, key_artwork;
uint64_t art_hash = 0;
bool had_art = false;

CFStringRef key(void* framework, const char* name) {

    if (auto* symbol = static_cast<CFStringRef*>(dlsym(framework, name)); symbol && *symbol) return *symbol;
    return CFStringCreateWithCString(nullptr, name, kCFStringEncodingUTF8);
}
void put(std::string& out, const void* data, size_t size) { out.append(static_cast<const char*>(data), size); }
template <class T> void put(std::string& out, T value) { put(out, &value, sizeof(value)); }
void put_bytes(std::string& out, const void* data, size_t size) {
    put(out, uint32_t(size));
    if (size) put(out, data, size);
}
std::string utf8(CFTypeRef value) {
    if (!value || CFGetTypeID(value) != CFStringGetTypeID()) return {};
    const auto string = static_cast<CFStringRef>(value);
    const CFIndex capacity = CFStringGetMaximumSizeForEncoding(CFStringGetLength(string), kCFStringEncodingUTF8) + 1;
    std::string out(size_t(capacity), '\0');
    if (!CFStringGetCString(string, out.data(), capacity, kCFStringEncodingUTF8)) return {};
    out.resize(std::strlen(out.c_str()));
    if (out.size() > 1024) out.resize(1024);
    return out;
}
double number(CFDictionaryRef info, CFStringRef name) {
    const auto value = info ? CFDictionaryGetValue(info, name) : nullptr;
    double out = 0;
    if (value && CFGetTypeID(value) == CFNumberGetTypeID())
        CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberDoubleType, &out);
    return out;
}
void write_all(const std::string& data) {
    size_t done = 0;
    while (done < data.size()) {
        const ssize_t wrote = write(STDOUT_FILENO, data.data() + done, data.size() - done);

        if (wrote <= 0) _exit(0);
        done += size_t(wrote);
    }
}
void emit(CFDictionaryRef info, bool playing) {
    std::string payload;
    const std::string title = utf8(info ? CFDictionaryGetValue(info, key_title) : nullptr);
    const std::string artist = utf8(info ? CFDictionaryGetValue(info, key_artist) : nullptr);
    const double duration = number(info, key_duration);
    double elapsed = number(info, key_elapsed);
    double rate = info && CFDictionaryContainsKey(info, key_rate) ? number(info, key_rate) : (playing ? 1 : 0);
    if (playing && rate <= 0) rate = 1;

    const auto stamp = info ? CFDictionaryGetValue(info, key_timestamp) : nullptr;
    if (playing && stamp && CFGetTypeID(stamp) == CFDateGetTypeID()) {
        const double behind = CFAbsoluteTimeGetCurrent() - CFDateGetAbsoluteTime(static_cast<CFDateRef>(stamp));
        if (behind > 0 && behind < 24 * 3600) elapsed += behind * rate;
    }
    const auto artwork = info ? CFDictionaryGetValue(info, key_artwork) : nullptr;
    const UInt8* art = nullptr;
    size_t art_size = 0;
    if (artwork && CFGetTypeID(artwork) == CFDataGetTypeID()) {
        art = CFDataGetBytePtr(static_cast<CFDataRef>(artwork));
        art_size = size_t(CFDataGetLength(static_cast<CFDataRef>(artwork)));
        if (art_size > 16u << 20) art = nullptr, art_size = 0;
    }
    uint64_t hash = 1469598103934665603ull;
    for (size_t i = 0; i < art_size; ++i) hash = (hash ^ art[i]) * 1099511628211ull;
    const bool present = info && (!title.empty() || !artist.empty());
    const bool changed = (art_size > 0) != had_art || (art_size > 0 && hash != art_hash);
    had_art = art_size > 0;
    art_hash = hash;
    put(payload, uint8_t((present ? 1 : 0) | (present && playing ? 2 : 0) | (changed ? 4 : 0)));
    put(payload, duration);
    put(payload, elapsed);
    put(payload, rate);
    put_bytes(payload, title.data(), title.size());
    put_bytes(payload, artist.data(), artist.size());
    put_bytes(payload, art, changed ? art_size : 0);
    std::string record("ONP1", 4);
    put(record, uint32_t(payload.size()));
    record += payload;
    write_all(record);
}
}

extern "C" __attribute__((visibility("default"))) void onyx_nowplaying_main(void*, void*) {
    signal(SIGPIPE, SIG_IGN);
    void* framework = dlopen("/System/Library/PrivateFrameworks/MediaRemote.framework/MediaRemote", RTLD_NOW);
    if (!framework) _exit(2);
    get_info = reinterpret_cast<GetInfo>(dlsym(framework, "MRMediaRemoteGetNowPlayingInfo"));
    get_playing = reinterpret_cast<GetPlaying>(dlsym(framework, "MRMediaRemoteGetNowPlayingApplicationIsPlaying"));
    if (!get_info || !get_playing) _exit(3);
    key_title = key(framework, "kMRMediaRemoteNowPlayingInfoTitle");
    key_artist = key(framework, "kMRMediaRemoteNowPlayingInfoArtist");
    key_duration = key(framework, "kMRMediaRemoteNowPlayingInfoDuration");
    key_elapsed = key(framework, "kMRMediaRemoteNowPlayingInfoElapsedTime");
    key_timestamp = key(framework, "kMRMediaRemoteNowPlayingInfoTimestamp");
    key_rate = key(framework, "kMRMediaRemoteNowPlayingInfoPlaybackRate");
    key_artwork = key(framework, "kMRMediaRemoteNowPlayingInfoArtworkData");
    const pid_t parent = getppid();
    dispatch_queue_t queue = dispatch_queue_create("dev.onyx.nowplaying", DISPATCH_QUEUE_SERIAL);
    dispatch_source_t timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, queue);
    dispatch_source_set_timer(timer, dispatch_time(DISPATCH_TIME_NOW, 0), 500 * NSEC_PER_MSEC, 50 * NSEC_PER_MSEC);
    dispatch_source_set_event_handler(timer, ^{

        if (getppid() != parent) _exit(0);
        get_info(queue, ^(CFDictionaryRef info) {
            if (info) CFRetain(info);
            get_playing(queue, ^(Boolean playing) {
                emit(info, playing);
                if (info) CFRelease(info);
            });
        });
    });
    dispatch_resume(timer);
    dispatch_main();
}
