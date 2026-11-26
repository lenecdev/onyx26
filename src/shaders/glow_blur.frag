#version 450







layout(set = 0, binding = 0) uniform sampler2D source;
layout(push_constant) uniform Glow {
    vec2 direction;
    vec2 in_size;
    float radius;
    float intensity;
    float time;
} glow;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;




const int MAX_RADIUS = 24;
const float SPREAD = 1.6;

void main() {
    vec2 tap_step = glow.direction / glow.in_size * SPREAD;
    float sigma = max(glow.radius * 0.5, 0.75);
    float denominator = 2.0 * sigma * sigma;

    vec3 sum = vec3(0.0);
    float alpha_sum = 0.0;
    float weight_sum = 0.0;

    for (int offset = -MAX_RADIUS; offset <= MAX_RADIUS; offset++) {
        float d = float(offset);
        if (abs(d) > glow.radius) continue;

        float weight = exp(-(d * d) / denominator);
        vec4 tap = texture(source, uv + tap_step * d);

        sum += tap.rgb * tap.a * weight;
        alpha_sum += tap.a * weight;
        weight_sum += weight;
    }

    color = vec4(sum / max(alpha_sum, 0.0001), alpha_sum / max(weight_sum, 0.0001));
}
