



#ifdef __APPLE__
#include "now_playing.hpp"
#include "mediaremote_helper_bytes.hpp"
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <fcntl.h>
#include <mach/machine.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>

extern char** environ;

namespace onyx::now_playing::detail {
namespace {

constexpr const char* script =
    "use DynaLoader;"
    "my $l=DynaLoader::dl_load_file($ARGV[0],0) or die DynaLoader::dl_error();"
    "my $s=DynaLoader::dl_find_symbol($l,'onyx_nowplaying_main') or die DynaLoader::dl_error();"
    "&{DynaLoader::dl_install_xsub('main::onyx',$s)}();";




std::string helper_path() {
    uint64_t hash = 1469598103934665603ull;
    for (unsigned char byte : onyx::mediaremote_helper_bytes) hash = (hash ^ byte) * 1099511628211ull;
    char directory[1024]{};
    if (!confstr(_CS_DARWIN_USER_TEMP_DIR, directory, sizeof(directory))) std::strcpy(directory, "/tmp/");
    char name[64];
    std::snprintf(name, sizeof(name), "onyx-mediaremote-%016llx.dylib", static_cast<unsigned long long>(hash));
    std::string path = std::string(directory) + name;
    struct stat existing{};
    if (stat(path.c_str(), &existing) == 0 && existing.st_size == off_t(sizeof(onyx::mediaremote_helper_bytes)))
        return path;
    const std::string temporary = path + "." + std::to_string(getpid());
    const int fd = open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0700);
    if (fd < 0) throw std::runtime_error("unable to write the MediaRemote helper");
    size_t done = 0;
    while (done < sizeof(onyx::mediaremote_helper_bytes)) {
        const ssize_t wrote = write(fd, onyx::mediaremote_helper_bytes + done, sizeof(onyx::mediaremote_helper_bytes) - done);
        if (wrote <= 0) { close(fd); unlink(temporary.c_str()); throw std::runtime_error("unable to write the MediaRemote helper"); }
        done += size_t(wrote);
    }
    close(fd);
    if (rename(temporary.c_str(), path.c_str()) != 0) {
        unlink(temporary.c_str());
        throw std::runtime_error("unable to place the MediaRemote helper");
    }
    return path;
}



std::vector<uint8_t> decode_cover(const uint8_t* data, size_t size) {
    std::vector<uint8_t> out;
    if (!data || !size) return out;
    CFDataRef bytes = CFDataCreate(nullptr, data, CFIndex(size));
    if (!bytes) return out;
    CGImageSourceRef source = CGImageSourceCreateWithData(bytes, nullptr);
    CFRelease(bytes);
    if (!source) return out;
    CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, nullptr);
    CFRelease(source);
    if (!image) return out;
    const double width = double(CGImageGetWidth(image)), height = double(CGImageGetHeight(image));
    if (width > 0 && height > 0) {
        out.assign(size_t(art_size) * art_size * 4, 0);
        CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
        CGContextRef context = CGBitmapContextCreate(out.data(), art_size, art_size, 8, art_size * 4, space,
                                                     CGBitmapInfo(kCGImageAlphaPremultipliedLast) | CGBitmapInfo(kCGBitmapByteOrder32Big));
        CGColorSpaceRelease(space);
        if (context) {
            CGContextSetInterpolationQuality(context, kCGInterpolationHigh);
            const double scale = double(art_size) / std::min(width, height);
            const double w = width * scale, h = height * scale;
            CGContextDrawImage(context, CGRectMake((art_size - w) * .5, (art_size - h) * .5, w, h), image);
            CGContextRelease(context);
        } else {
            out.clear();
        }
    }
    CGImageRelease(image);
    return out;
}

struct Child {
    pid_t pid = -1;
    int fd = -1;
    ~Child() {
        if (fd >= 0) close(fd);
        if (pid > 0) {
            kill(pid, SIGTERM);
            int status = 0;
            waitpid(pid, &status, 0);
        }
    }
};

template <class T> bool take(const uint8_t*& at, const uint8_t* end, T& value) {
    if (size_t(end - at) < sizeof(T)) return false;
    std::memcpy(&value, at, sizeof(T));
    at += sizeof(T);
    return true;
}
bool take_bytes(const uint8_t*& at, const uint8_t* end, const uint8_t*& data, uint32_t& size) {
    if (!take(at, end, size) || size_t(end - at) < size) return false;
    data = at;
    at += size;
    return true;
}
}

void run(Sink& sink) {
    const std::string helper = helper_path();
    int pipe_fds[2];
    if (pipe(pipe_fds) != 0) throw std::runtime_error("unable to open a pipe");
    Child child;
    child.fd = pipe_fds[0];
    fcntl(pipe_fds[0], F_SETFD, FD_CLOEXEC);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, pipe_fds[1], STDOUT_FILENO);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawnattr_t attributes;
    posix_spawnattr_init(&attributes);

    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_CLOEXEC_DEFAULT);

#if defined(__arm64__) || defined(__aarch64__)
    cpu_type_t preference = CPU_TYPE_ARM64;
#else
    cpu_type_t preference = CPU_TYPE_X86_64;
#endif
    size_t matched = 0;
    posix_spawnattr_setbinpref_np(&attributes, 1, &preference, &matched);
    char perl[] = "/usr/bin/perl", flag[] = "-e";
    std::string code = script;
    std::string argument = helper;
    char* argv[] = {perl, flag, code.data(), argument.data(), nullptr};
    const int spawned = posix_spawn(&child.pid, perl, &actions, &attributes, argv, environ);
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attributes);
    close(pipe_fds[1]);
    if (spawned != 0) { child.pid = -1; throw std::runtime_error("unable to start /usr/bin/perl"); }

    std::string buffer;
    char chunk[65536];
    while (!sink.cancelled() && sink.wanted()) {
        pollfd waiting{child.fd, POLLIN, 0};
        const int ready = poll(&waiting, 1, 250);
        if (ready < 0) { if (errno == EINTR) continue; throw std::runtime_error("helper pipe failed"); }
        if (ready == 0) continue;
        const ssize_t got = read(child.fd, chunk, sizeof(chunk));
        if (got <= 0) throw std::runtime_error("the MediaRemote helper stopped");
        buffer.append(chunk, size_t(got));


        while (buffer.size() >= 8) {
            if (buffer.compare(0, 4, "ONP1") != 0) throw std::runtime_error("the MediaRemote helper spoke nonsense");
            uint32_t size = 0;
            std::memcpy(&size, buffer.data() + 4, 4);
            if (size > (32u << 20)) throw std::runtime_error("the MediaRemote helper sent an oversized record");
            if (buffer.size() < 8 + size_t(size)) break;
            const auto* at = reinterpret_cast<const uint8_t*>(buffer.data() + 8);
            const auto* end = at + size;
            uint8_t flags = 0;
            double duration = 0, elapsed = 0, rate = 0;
            const uint8_t *title = nullptr, *artist = nullptr, *art = nullptr;
            uint32_t title_size = 0, artist_size = 0, art_bytes = 0;
            if (!take(at, end, flags) || !take(at, end, duration) || !take(at, end, elapsed) || !take(at, end, rate)
                || !take_bytes(at, end, title, title_size) || !take_bytes(at, end, artist, artist_size)
                || !take_bytes(at, end, art, art_bytes))
                throw std::runtime_error("the MediaRemote helper sent a short record");
            Track track;
            track.present = flags & 1;
            track.playing = flags & 2;
            track.title.assign(reinterpret_cast<const char*>(title), title_size);
            track.artist.assign(reinterpret_cast<const char*>(artist), artist_size);
            track.duration = std::isfinite(duration) ? std::max(0.0, duration) : 0;
            track.position = std::isfinite(elapsed) ? std::max(0.0, elapsed) : 0;
            if (track.duration > 0) track.position = std::min(track.position, track.duration);
            track.rate = std::isfinite(rate) && rate > 0 ? rate : 1;
            track.stamp = clock();
            if (flags & 4) sink.publish(track, true, decode_cover(art, art_bytes));
            else sink.publish(track, false, {});
            buffer.erase(0, 8 + size_t(size));
        }
    }
}
}
#endif
