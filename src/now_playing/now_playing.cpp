#include "now_playing.hpp"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <exception>
#include <mutex>
#include <thread>

namespace onyx::now_playing {
namespace {


struct State final : detail::Sink {
    std::mutex mutex;
    std::condition_variable wake;
    std::thread worker;
    std::atomic<bool> cancel{false}, want{false};
    Track track;
    bool cancelled() const override { return cancel.load(); }
    bool wanted() const override { return want.load(); }
    void wait(int ms) override {
        std::unique_lock lock(mutex);
        const bool was = want.load();
        wake.wait_for(lock, std::chrono::milliseconds(ms), [&] { return cancel.load() || want.load() != was; });
    }
    void publish(const Track& facts, bool art_changed, std::vector<uint8_t> art) override {
        std::lock_guard lock(mutex);
        const uint64_t version = track.art_version;
        std::vector<uint8_t> kept = std::move(track.art);
        track = facts;
        track.art_version = version;
        track.art = std::move(kept);
        if (art_changed) {
            const bool usable = art.size() == size_t(art_size) * art_size * 4;
            track.art = usable ? std::move(art) : std::vector<uint8_t>{};

            static uint64_t serial = 0;
            track.art_version = usable ? ++serial : 0;
            if (!usable) ++serial;
        }
    }
};
State& state() {
    static State* instance = new State;
    return *instance;
}
void work() {
    auto& s = state();
    while (!s.cancelled()) {
        if (!s.wanted()) {


            s.publish({}, true, {});
            s.wait(1000);
            continue;
        }
        try {
            detail::run(s);
        } catch (const std::exception& failure) {
            std::fprintf(stderr, "[onyx] Now playing: %s\n", failure.what());
        } catch (...) {
            std::fprintf(stderr, "[onyx] Now playing: unknown failure\n");
        }


        if (!s.cancelled()) {
            s.publish({}, true, {});
            s.wait(3000);
        }
    }
}
}

double clock() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
void want(bool wanted) {
    auto& s = state();
    if (s.want.exchange(wanted) != wanted) s.wake.notify_all();
    if (!wanted) return;
    std::lock_guard lock(s.mutex);
    if (!s.worker.joinable() && !s.cancel.load()) s.worker = std::thread(work);
}
void snapshot(Track& out, uint64_t known_art) {
    auto& s = state();
    std::lock_guard lock(s.mutex);
    std::vector<uint8_t> art;
    if (s.track.art_version != known_art) art = s.track.art;
    out.present = s.track.present;
    out.playing = s.track.playing;
    out.title = s.track.title;
    out.artist = s.track.artist;
    out.duration = s.track.duration;
    out.position = s.track.position;
    out.stamp = s.track.stamp;
    out.rate = s.track.rate;
    out.art_version = s.track.art_version;
    out.art = std::move(art);
}
void shutdown() {
    auto& s = state();
    s.cancel = true;
    s.wake.notify_all();
    std::thread worker;
    {
        std::lock_guard lock(s.mutex);
        worker = std::move(s.worker);
    }
    if (worker.joinable()) worker.join();

    s.want = false;
    s.cancel = false;
}
}
