#version 450
layout(push_constant) uniform Background {
    vec2 extent;
    float phase;
    float wipe;
    float flip;
    float scale;
    float feather;
    float tilt;
} bg;
layout(location = 0) out vec4 color;

void main() {


    vec2 pixel = floor(gl_FragCoord.xy);
    if (bg.flip > 0.5) pixel.y = bg.extent.y - 1.0 - pixel.y;
    vec2 uv = (pixel + 0.5) / bg.extent;
    vec2 p = (uv - 0.5) * vec2(bg.extent.x / bg.extent.y, 1.0);



    float a = p.y - (0.31 + 0.14 * sin(1.8 * p.x + bg.phase) + 0.12 * p.x);
    float b = p.y - (-0.39 + 0.12 * sin(1.4 * p.x - bg.phase + 1.8) - 0.10 * p.x);
    float folds = 0.095 * exp(-a * a / 0.020) + 0.065 * exp(-b * b / 0.014);
    float rim = 0.042 * exp(-a * a / 0.00065) + 0.025 * exp(-b * b / 0.0005);
    float vignette = 1.0 - smoothstep(0.35, 1.0, length((uv - 0.5) * 1.35));
    float quiet = 1.0 - 0.40 * exp(-dot(p * vec2(2.2, 3.0), p * vec2(2.2, 3.0)));
    float light = 0.027 + 0.013 * vignette + (folds + rim) * vignette * quiet;



    uvec2 q = uvec2(pixel);
    uint hash = q.x * 1973u + q.y * 9277u + 89173u;
    hash = (hash ^ (hash >> 13u)) * 1274126177u;
    light += (float(hash & 1023u) / 1023.0 - 0.5) / 255.0;



    vec2 size = bg.extent / bg.scale;
    float lean = (size.y + 2.0 * bg.feather) * bg.tilt * 0.5;
    float middle = mix(-bg.feather - lean - 2.0,
                       size.x + lean + bg.feather + 2.0, bg.wipe);
    float edge = middle + (size.y * 0.5 - uv.y * size.y) * bg.tilt;
    float alpha = clamp((edge - uv.x * size.x) / bg.feather, 0.0, 1.0);
    if (bg.wipe <= 0.0) alpha = 0.0;
    if (bg.wipe >= 1.0) alpha = 1.0;
    color = vec4(vec3(light), alpha);
}
