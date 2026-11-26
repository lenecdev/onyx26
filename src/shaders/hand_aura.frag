#version 450





layout(set = 0, binding = 0) uniform sampler2D mask;
layout(set = 1, binding = 0) uniform sampler2D halo;
layout(set = 2, binding = 0) uniform sampler2D wide;
layout(push_constant) uniform Glow {
    vec2 direction;
    vec2 in_size;
    float radius;
    float intensity;
    float time;
    float edge;
    vec4 centre;
} glow;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

float hash(vec3 p) {
    return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453);
}

float noise(vec3 p) {
    vec3 cell = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float x00 = mix(hash(cell), hash(cell + vec3(1, 0, 0)), f.x);
    float x10 = mix(hash(cell + vec3(0, 1, 0)), hash(cell + vec3(1, 1, 0)), f.x);
    float x01 = mix(hash(cell + vec3(0, 0, 1)), hash(cell + vec3(1, 0, 1)), f.x);
    float x11 = mix(hash(cell + vec3(0, 1, 1)), hash(cell + vec3(1, 1, 1)), f.x);
    return mix(mix(x00, x10, f.y), mix(x01, x11, f.y), f.z);
}

float fbm(vec3 p) {
    float sum = 0.0, amplitude = 0.5, total = 0.0;
    for (int octave = 0; octave < 4; ++octave) {
        sum += amplitude * noise(p);
        total += amplitude;
        p = p * 2.03 + 17.1;
        amplitude *= 0.5;
    }
    return sum / total;
}

void main() {
    if (texture(mask, uv).a > 0.001) discard;


    float near = texture(halo, uv).a;
    if (near < 0.0005 && texture(wide, uv).a < 0.0005) discard;


    float aspect = glow.in_size.x / glow.in_size.y;
    vec2 away = vec2(0.0);
    float nearest = 1e9;
    for (int h = 0; h < 2; ++h) {
        vec2 c = h == 0 ? glow.centre.xy : glow.centre.zw;
        if (c.x < 0.0) continue;
        vec2 d = (uv - c) * vec2(aspect, 1.0);
        float distance2 = dot(d, d);
        if (distance2 < nearest) { nearest = distance2; away = d; }
    }
    float reach = length(away);
    vec2 heading = reach > 0.0 ? away / reach : vec2(0.0);



    vec3 p = vec3(heading * 2.0 + uv * 12.0, reach * 18.0 - glow.time * 3.0);
    float n1 = fbm(p);
    float n2 = fbm(p + vec3(5.2, 1.3, 2.7));
    vec2 warp = (vec2(n1, n2) - 0.5) * 0.008;
    vec4 far = texture(wide, uv + vec2(warp.x / aspect, warp.y));

    float body = (1.0 - exp(-far.a * 6.0)) * (0.75 + 0.5 * n1);
    float rim = smoothstep(0.25, 0.48, near);
    float light = clamp(1.0 - (1.0 - rim) * (1.0 - body), 0.0, 1.0) * glow.intensity;
    if (light <= 0.002) discard;


    vec3 tint = near > 0.01 ? texture(halo, uv).rgb : far.rgb;
    vec3 lit = mix(tint, vec3(1.0), smoothstep(0.5, 0.95, light));

    color = vec4(lit * light, 1.0);
}
