#version 450
layout(set = 0, binding = 0) uniform sampler2D scene;
layout(push_constant) uniform Blur { vec2 direction; } blur;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;
void main() {


    vec3 sum = texture(scene, uv).rgb;
    float total = 1.0;
    for (int i = 1; i <= 16; i += 2) {
        float a = exp(-float(i * i) / 50.0);
        float b = exp(-float((i + 1) * (i + 1)) / 50.0);
        float weight = a + b;
        vec2 offset = blur.direction * (float(i) + b / weight);
        sum += weight * (texture(scene, uv + offset).rgb + texture(scene, uv - offset).rgb);
        total += 2.0 * weight;
    }
    color = vec4(sum / total, 1.0);
}
