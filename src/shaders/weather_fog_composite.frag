#version 450
#extension GL_GOOGLE_include_directive : require





layout(set = 0, binding = 0) uniform sampler2D fogField;
layout(set = 1, binding = 0) uniform sampler2D sceneDepth;
#include "weather_common.glsl"
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

const float reach = 150.0;

float luminance(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }

void main() {
    float depth = texture(sceneDepth, uv).r;
    vec4 target = frame.inverseProjection * vec4(uv * 2.0 - 1.0, depth <= 0.0 ? 1.0 : depth, 1.0);
    float distance = depth <= 0.0 ? reach : min(length(target.xyz / target.w), reach);
    ivec2 size = textureSize(fogField, 0);
    vec2 at = uv * vec2(size) - 0.5;
    ivec2 base = ivec2(floor(at));
    vec2 f = at - vec2(base);
    float total = 0.0, fog = 0.0;
    float nearest = 1e9, fallback = 0.0;
    for (int y = 0; y <= 1; ++y)
        for (int x = 0; x <= 1; ++x) {
            vec2 texel = texelFetch(fogField, clamp(base + ivec2(x, y), ivec2(0), size - 1), 0).rg;
            float apart = abs(texel.y - distance);
            float weight = (x == 1 ? f.x : 1.0 - f.x) * (y == 1 ? f.y : 1.0 - f.y)
                         * exp(-apart / (0.08 * distance + 0.4));
            total += weight;
            fog += weight * texel.x;
            if (apart < nearest) { nearest = apart; fallback = texel.x; }
        }
    float alpha = total > 1e-4 ? fog / total : fallback;
    if (alpha <= 0.002) discard;


    float sky = luminance(frame.sky.rgb);
    float light = clamp(sky * 1.2, 0.0, 1.0);
    float night = 1.0 - smoothstep(0.08, 0.35, sky);
    vec3 hue = mix(frame.fogColor.rgb, frame.sky.rgb / max(sky, 1e-3) * 0.85, night);
    color = vec4(hue * light, alpha);
}
