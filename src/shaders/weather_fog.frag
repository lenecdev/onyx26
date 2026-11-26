#version 450
#extension GL_GOOGLE_include_directive : require













layout(set = 0, binding = 0) uniform sampler3D noise;
layout(set = 1, binding = 0) uniform sampler2D sceneDepth;
#include "weather_common.glsl"
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

const int steps = 24;
const float reach = 150.0;




float billows(vec3 world, float time) {
    float speed = frame.fog.z;
    float size = max(frame.fog.w, 0.1) * 11.0;
    vec3 wind = vec3(1.0, 0.08, 0.55) * time * speed;
    vec3 q = (world - wind) / (size * 4.0);
    vec4 coarse = texture(noise, q * 0.5 + vec3(0.0, time * speed * 0.004, time * speed * 0.003));
    q += (coarse.agr - 0.5) * 0.6;
    vec4 fine = texture(noise, q);
    float field = fine.r * 0.62 + fine.g * 0.28 + fine.b * 0.1;
    return smoothstep(0.38, 0.78, field);
}

void main() {
    float amount = frame.fogColor.w;
    float depth = texture(sceneDepth, uv).r;
    vec4 target = frame.inverseProjection * vec4(uv * 2.0 - 1.0, depth <= 0.0 ? 1.0 : depth, 1.0);
    vec3 point = target.xyz / target.w;
    vec3 direction = normalize(point);
    float end = depth <= 0.0 ? reach : min(length(point), reach);
    if (amount <= 0.0) { color = vec4(0.0, end, 0.0, 1.0); return; }


    float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))
                         + frame.camera.w * 7.31);
    float stride = end / float(steps);
    float density = mix(0.015, 0.22, frame.fog.x) * amount;
    float height = max(frame.fog.y, 1.0);
    float floorLevel = frame.camera.y - 2.5;
    float time = frame.camera.w;
    float transmittance = 1.0;
    for (int i = 0; i < steps; ++i) {
        float along = (float(i) + jitter) * stride;
        vec3 relative = direction * along;
        vec3 world = vec3(frame.camera.x, frame.camera.y, frame.camera.z) + relative;

        float layer = exp(-max(world.y - floorLevel, 0.0) / height);

        float local = density * layer * (0.12 + 0.88 * billows(world, time));
        transmittance *= exp(-local * stride);
        if (transmittance < 0.01) break;
    }


    color = vec4(1.0 - transmittance, end, 0.0, 1.0);
}
