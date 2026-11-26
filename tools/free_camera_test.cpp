
#include "free_camera_policy.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace onyx;

static bool near(double a, double b) { return std::abs(a - b) < 1e-4; }

int main() {
    FreeCameraInput input;
    input.eye[0] = 10; input.eye[1] = 64; input.eye[2] = -5;
    input.yaw = 30; input.pitch = 12;
    input.camera_type = camera_first_person;


    {
        FreeCameraRuntime runtime;
        const auto frame = runtime.advance({}, input);
        assert(frame.mode == FreeCameraMode::None && frame.camera_type == -1);
        assert(!runtime.holding_perspective());
    }

    {
        FreeCameraRuntime runtime;
        FreeCameraSnapshot look; look.freelook = true; look.perspective = 1;
        auto frame = runtime.advance(look, input);
        assert(frame.mode == FreeCameraMode::Look);
        assert(frame.camera_type == camera_second_person);
        assert(near(frame.yaw, 30) && near(frame.pitch, 12));

        input.turn_x = 100; input.turn_y = 1000;
        input.camera_type = camera_second_person;
        frame = runtime.advance(look, input);
        assert(frame.camera_type == -1);
        assert(near(frame.yaw, 45) && near(frame.pitch, 90));
        input.turn_x = input.turn_y = 0;
        frame = runtime.advance({}, input);
        assert(frame.mode == FreeCameraMode::None && frame.camera_type == camera_first_person);
        assert(!runtime.holding_perspective());
        input.camera_type = camera_first_person;
    }

    {
        FreeCameraRuntime runtime;
        FreeCameraSnapshot look; look.freelook = true; look.perspective = 2;
        assert(runtime.advance(look, input).camera_type == -1);
        assert(runtime.advance({}, input).camera_type == -1);
    }

    {
        FreeCameraRuntime runtime;
        FreeCameraSnapshot look; look.freelook = true;
        assert(runtime.advance(look, input).camera_type == camera_third_person);
        int type = -1;
        assert(runtime.release(type) && type == camera_first_person);
        assert(!runtime.release(type));
    }

    {
        FreeCameraRuntime runtime;
        FreeCameraSnapshot fly; fly.freecam = true; fly.speed = 10;
        input.yaw = 0;
        auto frame = runtime.advance(fly, input);
        assert(frame.mode == FreeCameraMode::Fly);
        assert(near(frame.position[0], 10) && near(frame.position[1], 64) && near(frame.position[2], -5));
        input.forward = true; input.delta = 0.05f;
        frame = runtime.advance(fly, input);

        assert(near(frame.position[0], 10) && near(frame.position[2], -4.5));
        input.forward = false; input.left = true;
        frame = runtime.advance(fly, input);
        assert(near(frame.position[0], 10.5) && near(frame.position[2], -4.5));

        input.forward = true; input.delta = 5;
        const double x = frame.position[0], z = frame.position[2];
        frame = runtime.advance(fly, input);
        const double travelled = std::hypot(frame.position[0] - x, frame.position[2] - z);
        assert(near(travelled, 10 * free_camera_max_delta));
        input.forward = input.left = false; input.up = true; input.delta = 0.1f;
        const double y = frame.position[1];
        frame = runtime.advance(fly, input);
        assert(near(frame.position[1] - y, 1));

        input.eye[0] = 1000;
        assert(!near(runtime.advance(fly, input).position[0], 1000));
        input.up = false;
    }

    {
        FreeCameraRuntime runtime;
        FreeCameraSnapshot look; look.freelook = true;
        assert(runtime.advance(look, input).camera_type == camera_third_person);
        FreeCameraSnapshot fly; fly.freecam = true;
        const auto frame = runtime.advance(fly, input);
        assert(frame.mode == FreeCameraMode::Fly && frame.camera_type == camera_first_person);
    }
    std::puts("free camera: ok");
}
