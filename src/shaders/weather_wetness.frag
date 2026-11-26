#version 450
#extension GL_GOOGLE_include_directive : require
layout(set = 1, binding = 0) uniform sampler2D sceneDepth;
#include "weather_common.glsl"
#include "weather_wetness_common.glsl"
layout(location = 0) in vec2 uv;
layout(location = 0) out vec2 color;
void main() {
    float depth = texture(sceneDepth, uv).r;
    if (depth <= 0.0) { color = vec2(1.0, 65504.0); return; }
    vec4 projected = frame.inverseProjection * vec4(uv * 2.0 - 1.0, depth, 1.0);
    vec3 point = projected.xyz / projected.w;
    if(fluidSurface(point)) { color=vec2(0.0,point.y); return; }
    vec2 world = frame.camera.xz + point.xz;
    float receiving = frame.camera.y + point.y;
    float exposed = receiving >= columnHeight(point.xz) - 0.4 ? 1.0 : 0.0;
    float wet = length(point) >= 88.0 ? exposed
        : surfaceWater(point, world, frame.rain.z, exposed).x;
    color = vec2(wet, point.y);
}
