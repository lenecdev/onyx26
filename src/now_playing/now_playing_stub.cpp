
#if !defined(_WIN32) && !defined(__APPLE__)
#include "now_playing.hpp"

namespace onyx::now_playing::detail {
void run(Sink& sink) {
    sink.publish({}, true, {});
    while (!sink.cancelled() && sink.wanted()) sink.wait(5000);
}
}
#endif
