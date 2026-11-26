
#include "block_overlay_motion.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace onyx;
using namespace onyx::block_overlay;

static bool near(double a, double b, double tolerance = 1e-4) { return std::abs(a - b) < tolerance; }
static Box block(double x, double y, double z) { return {{x, y, z}, {x + 1, y + 1, z + 1}}; }

int main() {
    BlockOverlaySnapshot config;
    config.fade = 1;
    config.duration = 0.1f;
    Layer layers[2];


    {
        Animator motion;Box boxes[3]{block(0,64,0),block(1,64,0),block(2,64,0)};
        int32_t ids[3]{1,2,3};unsigned hidden[3]{1,2,0};
        motion.advance_trail(boxes,ids,3,0,hidden);
        assert(motion.trail().size()==3 && motion.trail()[0].hidden==1);
        motion.advance_trail(boxes,ids,3,.3f,hidden);
        assert(motion.trail()[0].alpha<.45f);
        motion.advance_trail(boxes,ids,3,.4f,hidden);
        assert(motion.trail().empty());
        motion.advance_trail(boxes,ids,3,.1f,hidden);
        assert(motion.trail().empty());
        motion.forget();motion.advance_trail(boxes,ids,3,0);
        int32_t next=4;Box newest=block(3,64,0);
        motion.advance_trail(&newest,&next,1,.1f);
        assert(motion.trail().size()==4);
        motion.advance_trail(nullptr,nullptr,0,1);
        assert(motion.trail().empty());
    }


    {
        config.motion = BlockOverlayMotion::Slide;
        Animator motion;
        const Box a = block(0, 64, 0), b = block(4, 64, 0);
        motion.advance(config, &a, 1, -1, 0.05f);
        assert(motion.layers(config, layers) == 1);
        assert(near(layers[0].box.min[0], 0) && layers[0].alpha > 0 && layers[0].alpha < 1);
        motion.advance(config, &a, 1, -1, 0.2f);
        assert(motion.layers(config, layers) == 1 && near(layers[0].alpha, 1));
        motion.advance(config, &b, 2, -1, 0.05f);
        motion.layers(config, layers);
        assert(layers[0].box.min[0] > 0 && layers[0].box.min[0] < 4);
        motion.advance(config, &b, 2, -1, 0.2f);
        motion.layers(config, layers);
        assert(near(layers[0].box.min[0], 4) && near(layers[0].box.max[0], 5));

        motion.advance(config, nullptr, 0, -1, 0.05f);
        assert(motion.layers(config, layers) == 1 && layers[0].alpha < 1 && near(layers[0].box.min[0], 4));
        motion.advance(config, nullptr, 0, -1, 0.2f);
        assert(motion.layers(config, layers) == 0);
    }

    {
        config.motion = BlockOverlayMotion::Fade;
        Animator motion;
        const Box a = block(0, 64, 0), b = block(1, 64, 0);
        motion.advance(config, &a, 1, -1, 1);
        motion.advance(config, &b, 2, -1, 0.02f);
        assert(motion.layers(config, layers) == 2);
        assert(near(layers[0].box.min[0], 0) && near(layers[1].box.min[0], 1));
        assert(layers[0].alpha > layers[1].alpha);
        motion.advance(config, &b, 2, -1, 1);
        assert(motion.layers(config, layers) == 1 && near(layers[0].alpha, 1));
    }

    {
        config.motion = BlockOverlayMotion::None;
        Animator motion;
        const Box a = block(0, 64, 0), b = block(9, 64, 0);
        motion.advance(config, &a, 1, -1, 0.001f);
        motion.advance(config, &b, 2, -1, 0.001f);
        assert(motion.layers(config, layers) == 1);
        assert(near(layers[0].box.min[0], 9) && near(layers[0].alpha, 1));
        motion.advance(config, nullptr, 0, -1, 0.001f);
        assert(motion.layers(config, layers) == 0);
    }

    {
        config.motion = BlockOverlayMotion::Pop;
        Animator motion;
        const Box a = block(0, 64, 0);
        motion.advance(config, &a, 1, -1, 0.02f);
        motion.layers(config, layers);
        assert(layers[0].box.size(0) < 1);
        motion.advance(config, &a, 1, -1, 1);
        motion.layers(config, layers);
        assert(near(layers[0].box.size(0), 1));
    }


    {
        config.motion = BlockOverlayMotion::Slide;
        config.breaking = BlockOverlayBreak::Center;
        Animator motion;
        const Box a = block(0, 64, 0), b = block(1, 64, 0);
        motion.advance(config, &a, 1, 0.2f, 0.016f);
        motion.layers(config, layers);
        assert(layers[0].breaking > 0 && layers[0].breaking < 0.2f);
        assert(layers[0].break_fade > 0 && layers[0].break_fade < 1);
        motion.advance(config, &a, 1, 0.5f, 0.016f);
        motion.layers(config, layers);
        assert(layers[0].breaking > 0.2f * 0.2f && layers[0].breaking < 0.5f);
        motion.advance(config, &a, 1, 0.5f, 1);
        motion.layers(config, layers);
        assert(near(layers[0].breaking, 0.5f, 1e-3));
        assert(near(layers[0].break_fade, 1));
        motion.advance(config, &b, 2, 0.1f, 0.016f);
        motion.layers(config, layers);
        assert(layers[0].breaking < 0.1f);
        motion.advance(config, &b, 2, 0.1f, 1);
        motion.advance(config, &b, 2, -1, 0.016f);
        motion.layers(config, layers);
        assert(near(layers[0].breaking, 0.1f, 1e-3));
        assert(layers[0].break_fade > 0 && layers[0].break_fade < 1);
        motion.advance(config, &b, 2, -1, 1);
        motion.layers(config, layers);
        assert(layers[0].break_fade == 0 && layers[0].breaking == 0);
    }

    {
        const Box a = block(0, 0, 0);
        const Box centre = break_box(a, BlockOverlayBreak::Center, 0.5);
        for (int i = 0; i < 3; ++i) assert(near(centre.min[i], 0.25) && near(centre.max[i], 0.75));
        const Box down = break_box(a, BlockOverlayBreak::TopDown, 0.25);
        assert(near(down.min[1], 0.75) && near(down.max[1], 1) && near(down.min[0], 0) && near(down.max[0], 1));
        const Box up = break_box(a, BlockOverlayBreak::BottomUp, 0.25);
        assert(near(up.min[1], 0) && near(up.max[1], 0.25));
    }

    {
        bool past = false;
        for (float t = 0; t < 1; t += 0.01f) past = past || ease(BlockOverlayEasing::Overshoot, t) > 1;
        assert(past && near(ease(BlockOverlayEasing::Overshoot, 1), 1));
        assert(near(ease(BlockOverlayEasing::Smooth, 1), 1) && near(ease(BlockOverlayEasing::Linear, 0.3f), 0.3f));
    }
    std::puts("block overlay: all checks passed");
}
