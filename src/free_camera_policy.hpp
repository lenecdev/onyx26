#pragma once
#include <algorithm>
#include <cmath>

namespace onyx {







struct FreeCameraSnapshot {
    bool freecam{};
    bool freelook{};
    float speed = 10;
    float vertical = 1;
    bool hide_hand = true;


    int perspective{};
};


inline constexpr int camera_first_person = 0;
inline constexpr int camera_third_person = 1;
inline constexpr int camera_second_person = 2;





struct FreeCameraInput {
    double eye[3]{};
    float yaw{}, pitch{};
    float turn_x{}, turn_y{};
    bool forward{}, back{}, left{}, right{}, up{}, down{}, sprint{};
    int camera_type = camera_first_person;
    float delta{};
};

enum class FreeCameraMode { None = 0, Look = 1, Fly = 2 };



struct FreeCameraFrame {
    FreeCameraMode mode = FreeCameraMode::None;
    float yaw{}, pitch{};
    double position[3]{};
    int camera_type = -1;
};



inline constexpr float free_camera_max_delta = 0.1f;



inline void free_camera_turn(float& yaw, float& pitch, float turn_x, float turn_y) {
    if (std::isfinite(turn_x)) yaw += turn_x * 0.15f;
    if (std::isfinite(turn_y)) pitch = std::clamp(pitch + turn_y * 0.15f, -90.0f, 90.0f);
}




inline void free_camera_fly(double (&position)[3], float yaw, const FreeCameraSnapshot& settings,
                            const FreeCameraInput& input) {
    const float delta = std::isfinite(input.delta) ? std::clamp(input.delta, 0.0f, free_camera_max_delta) : 0.0f;
    const float speed = (std::isfinite(settings.speed) ? std::clamp(settings.speed, 0.0f, 200.0f) : 0.0f)
                        * (input.sprint ? 2.0f : 1.0f);
    const float vertical = std::isfinite(settings.vertical) ? std::clamp(settings.vertical, 0.0f, 4.0f) : 1.0f;
    const float forward = (input.forward ? 1.0f : 0.0f) - (input.back ? 1.0f : 0.0f);
    const float strafe = (input.left ? 1.0f : 0.0f) - (input.right ? 1.0f : 0.0f);
    const float lift = (input.up ? 1.0f : 0.0f) - (input.down ? 1.0f : 0.0f);

    const float length = std::sqrt(forward * forward + strafe * strafe);
    const float scale = length > 1 ? 1.0f / length : 1.0f;
    const double radians = static_cast<double>(yaw) * 3.14159265358979323846 / 180.0;
    const double sin = std::sin(radians), cos = std::cos(radians);

    const double step = static_cast<double>(speed) * delta;
    position[0] += (-sin * forward + cos * strafe) * scale * step;
    position[2] += (cos * forward + sin * strafe) * scale * step;
    position[1] += lift * vertical * step;
}




class FreeCameraRuntime {
    FreeCameraMode mode_ = FreeCameraMode::None;
    float yaw_{}, pitch_{};
    double position_[3]{};
    int restore_type_ = -1;
public:
    FreeCameraMode mode() const { return mode_; }
    bool holding_perspective() const { return restore_type_ >= 0; }

    void forget() { *this = FreeCameraRuntime{}; }

    bool release(int& camera_type) {
        if (restore_type_ < 0) return false;
        camera_type = restore_type_;
        restore_type_ = -1;
        return true;
    }
    FreeCameraFrame advance(const FreeCameraSnapshot& settings, const FreeCameraInput& input) {
        FreeCameraFrame frame;

        const FreeCameraMode wanted = settings.freecam ? FreeCameraMode::Fly
            : settings.freelook ? FreeCameraMode::Look : FreeCameraMode::None;
        if (wanted != mode_) {


            if (wanted != FreeCameraMode::None) {
                yaw_ = std::isfinite(input.yaw) ? input.yaw : 0.0f;
                pitch_ = std::isfinite(input.pitch) ? std::clamp(input.pitch, -90.0f, 90.0f) : 0.0f;
            }
            if (wanted == FreeCameraMode::Fly)
                for (int i = 0; i < 3; ++i) position_[i] = std::isfinite(input.eye[i]) ? input.eye[i] : 0.0;



            if (wanted == FreeCameraMode::Look && restore_type_ < 0 && settings.perspective != 2) {
                restore_type_ = input.camera_type;
                frame.camera_type = std::clamp(settings.perspective, 0, 1) + 1;
            } else if (wanted != FreeCameraMode::Look && restore_type_ >= 0) {
                frame.camera_type = restore_type_;
                restore_type_ = -1;
            }
            mode_ = wanted;
        }
        frame.mode = mode_;
        if (mode_ == FreeCameraMode::None) return frame;
        free_camera_turn(yaw_, pitch_, input.turn_x, input.turn_y);
        if (mode_ == FreeCameraMode::Fly) free_camera_fly(position_, yaw_, settings, input);
        frame.yaw = yaw_;
        frame.pitch = pitch_;
        for (int i = 0; i < 3; ++i) frame.position[i] = position_[i];
        return frame;
    }
};
}
