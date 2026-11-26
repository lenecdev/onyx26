#version 450




layout(set = 0, binding = 0) uniform sampler2D mask;
layout(push_constant) uniform Glow {
    vec2 direction;
    vec2 in_size;
    float radius;
    float intensity;
    float time;
} glow;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p) {
    vec2 cell = floor(p);
    vec2 local = fract(p);
    local = local * local * (3.0 - 2.0 * local);

    return mix(mix(hash(cell), hash(cell + vec2(1.0, 0.0)), local.x),
               mix(hash(cell + vec2(0.0, 1.0)), hash(cell + vec2(1.0)), local.x), local.y);
}

void main() {
    vec4 centre = texture(mask, uv);
    if (centre.a <= 0.001) discard;

    float time = glow.time;
    vec2 aspect_uv = vec2(uv.x * glow.in_size.x / max(glow.in_size.y, 1.0), uv.y);
    vec2 flow_uv = aspect_uv * 8.0 + vec2(time * 0.32, -time * 0.21);

    float flow = noise(flow_uv) * 0.65 + noise(flow_uv * 2.1 + 7.3) * 0.35;
    float wave = 0.5 + 0.5 * sin((aspect_uv.y * 14.0 + aspect_uv.x * 5.0 + flow * 3.0) - time * 2.2);
    float metal = smoothstep(0.18, 0.82, flow * 0.72 + wave * 0.45);
    float highlight = pow(smoothstep(0.62, 0.96, metal), 2.0);



    vec3 tint = centre.rgb;

    vec3 shadow = tint * 0.16;
    vec3 body = mix(tint * 0.42, tint * 1.18, metal);
    vec3 lit = mix(shadow, body, 0.45 + flow * 0.55);
    lit = mix(lit, vec3(1.0), highlight * 0.78);

    vec2 texel = 1.0 / glow.in_size;
    float edge = clamp(centre.a - min(min(texture(mask, uv + vec2(texel.x, 0.0)).a,
                                         texture(mask, uv - vec2(texel.x, 0.0)).a),
                                     min(texture(mask, uv + vec2(0.0, texel.y)).a,
                                         texture(mask, uv - vec2(0.0, texel.y)).a)), 0.0, 1.0);
    lit += mix(tint, vec3(1.0), 0.65) * edge * 0.55;

    color = vec4(lit, centre.a * glow.intensity);
}
