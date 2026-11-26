#version 450
#extension GL_GOOGLE_include_directive : require




layout(set = 0, binding = 0) uniform sampler2D scene;
layout(set = 1, binding = 0) uniform sampler2D sceneDepth;
#include "weather_common.glsl"
layout(push_constant) uniform Draw { ivec4 mode; } draw;
layout(location = 0) in vec2 local;
layout(location = 1) in float fade;
layout(location = 2) in float viewDepth;
layout(location = 3) in float age;
layout(location = 0) out vec4 color;



vec4 lightning(vec2 at, float depth, float sceneDistance) {
    if (draw.mode.x == 3) {


        if (depth > 0.0) discard;
        vec4 near = frame.inverseProjection * vec4(at * 2.0 - 1.0, 1.0, 1.0);
        vec3 view = normalize(near.xyz / near.w);
        float bearing = frame.extra.z;
        vec3 towards = normalize(vec3(-sin(bearing), 0.22, cos(bearing)));
        float around = exp(-(1.0 - dot(view, towards)) * 5.0);
        float glow = frame.extra.y * (0.15 + 0.85 * around) * (0.6 + 0.4 * clamp(view.y * 2.0 + 0.5, 0.0, 1.0));
        return vec4(vec3(0.62, 0.66, 0.85) * glow * 0.8, 1.0);
    }

    if (sceneDistance < viewDepth) discard;
    float across = abs(local.x);
    float core = exp(-pow(across / max(age, 0.02), 2.0) * 2.5);
    float halo = exp(-across * 3.2) * 0.45;
    vec3 light = vec3(0.92, 0.94, 1.0) * core * 1.8 + vec3(0.55, 0.58, 1.0) * halo;
    return vec4(light * fade, 1.0);
}

void main() {
    if (fade <= 0.0) discard;
    vec2 at = gl_FragCoord.xy * frame.screen.zw;
    float depth = texture(sceneDepth, at).r;
    float sceneDistance = depth <= 0.0 ? 1e9 : linearDepth(depth);
    if (draw.mode.x == 2 || draw.mode.x == 3) { color = lightning(at, depth, sceneDistance); return; }

    float soft = clamp((sceneDistance - viewDepth) / 0.25, 0.0, 1.0);
    if (soft <= 0.0) discard;
    float alpha;
    vec3 light;
    if (draw.mode.x == 4) {

        float round = length(vec2(local.x, local.y * 2.0 - 1.0));
        alpha = smoothstep(1.0, 0.25, round) * 0.85;


        light = vec3(0.96, 0.97, 1.0);
    } else if (draw.mode.x == 0) {
        float across = 1.0 - abs(local.x);
        float along = smoothstep(0.0, 0.25, local.y) * smoothstep(1.0, 0.55, local.y);
        alpha = across * along * 0.7;


        vec3 bent = texture(scene, at + vec2(local.x * 0.006, -0.004)).rgb * 1.4 + 0.05;
        light = mix(bent, frame.sky.rgb * 1.15 + 0.1, 0.4);
    } else {

        vec2 p = vec2(local.x, local.y * 1.2);
        float rim = smoothstep(0.16, 0.0, abs(length(p) - (0.35 + 0.6 * age))) * step(local.y, 0.55);
        float drops = 0.0;
        for (int i = 0; i < 4; ++i) {
            float angle = (float(i) + 0.5) * 0.785 - 1.57 + 0.3;
            vec2 drop = vec2(sin(angle), cos(angle)) * (0.3 + 0.7 * age);
            drop.y -= age * age * 0.9;
            drops += smoothstep(0.12, 0.0, length(p - drop));
        }
        alpha = clamp(rim * 0.6 + drops * 0.8, 0.0, 1.0) * (1.0 - age) * 0.55;
        light = texture(scene, at).rgb * 1.4 + 0.05;
    }
    alpha *= fade * soft;
    if (alpha <= 0.002) discard;
    color = vec4(light, alpha);
}
