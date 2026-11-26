#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace onyx::now_playing {


inline constexpr int art_size = 128;



struct Track {
    bool present{};
    bool playing{};
    std::string title, artist;
    double duration{};
    double position{};
    double stamp{};
    double rate{1};
    uint64_t art_version{};
    std::vector<uint8_t> art;
};


double clock();



void want(bool wanted);


void snapshot(Track& out, uint64_t known_art);

void shutdown();

namespace detail {


struct Sink {
    virtual ~Sink() = default;
    virtual bool cancelled() const = 0;
    virtual bool wanted() const = 0;

    virtual void wait(int ms) = 0;

    virtual void publish(const Track& facts, bool art_changed, std::vector<uint8_t> art) = 0;
};
void run(Sink& sink);
}
}
