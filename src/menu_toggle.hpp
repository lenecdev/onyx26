#pragma once
#include <cstdint>

namespace onyx {

class MenuToggle {
public:
    bool visible() const { return visible_; }
    void set_visible(bool value) { visible_ = value; }
    bool update(std::uint64_t window, bool focused, bool right_shift_down) {
        if (window != window_) {
            window_ = window;
            visible_ = false;
            armed_ = false;
        }
        if (!window || !focused) {
            armed_ = false;
            return false;
        }


        if (!right_shift_down) armed_ = true;
        else if (armed_) {
            visible_ = !visible_;
            armed_ = false;
        }
        return visible_;
    }
private:
    std::uint64_t window_{};
    bool visible_{};
    bool armed_{};
};
}
