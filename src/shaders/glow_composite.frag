#version 450





layout(set = 0, binding = 0) uniform sampler2D mask;


layout(set = 1, binding = 0) uniform sampler2D halo;
layout(push_constant) uniform Glow {
    vec2 direction;
    vec2 in_size;
    float radius;
    float intensity;
    float time;
    float edge;
} glow;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

vec2 one_texel() { return 1.0 / glow.in_size; }

vec3 saturate_rgb(vec3 rgb, float amount) {
    float luma = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
    return mix(vec3(luma), rgb, amount);
}

float occupied(vec2 offset) {
    return step(0.001, texture(mask, uv + offset).a);
}

void main() {
    vec4 centre = texture(mask, uv);
    vec4 bloom = texture(halo, uv);

    float inside = step(0.001, centre.a);



    float core = clamp(
        abs(inside - occupied(vec2(-one_texel().x, 0.0)))
        + abs(inside - occupied(vec2(one_texel().x, 0.0)))
        + abs(inside - occupied(vec2(0.0, -one_texel().y)))
        + abs(inside - occupied(vec2(0.0, one_texel().y))),
        0.0,
        1.0) * glow.edge;




    float amplified = 1.0 - exp(-bloom.a * 7.0);
    float halo_alpha = amplified * glow.intensity * (1.0 - inside);
    float alpha = 1.0 - (1.0 - core) * (1.0 - halo_alpha);
    if (alpha <= 0.0) discard;







    vec3 tint = mix(bloom.rgb, centre.rgb, inside);
    vec3 lit = clamp(saturate_rgb(tint, 1.35) * 1.18, 0.0, 1.0);
    color = vec4(mix(lit, tint, step(0.001, core) * inside), clamp(alpha, 0.0, 1.0));
}
