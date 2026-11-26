#version 450











layout(push_constant) uniform Sky {
    mat4 inverse;
    vec4 sky;
    vec4 accent;
    vec4 params;
} sky;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec2 field;




const float foot_height = 10.0;
const float top_height = 60.0;





const float grazing_floor = 0.28;






uint scramble(uint value) {
    value = value * 747796405u + 2891336453u;
    value = ((value >> ((value >> 28u) + 4u)) ^ value) * 277803737u;
    return value ^ (value >> 22u);
}

void main() {
    vec2 ndc = uv * 2.0 - 1.0;





    vec4 a = sky.inverse * vec4(ndc, 0.0, 1.0);


    vec4 b = a + sky.inverse[2];
    vec4 point = abs(a.w) > abs(b.w) ? a : b;
    vec3 dir = normalize(point.xyz * (point.w < 0.0 ? -1.0 : 1.0));




    float above = smoothstep(0.004, 0.055, dir.y);
    float ground = length(dir.xz);
    if (above <= 0.0 || ground < 1e-4) { field = vec2(0.0); return; }
    vec2 heading = dir.xz / ground;
    float rise = dir.y / ground;

    float turn = sin(sky.params.x), turn2 = sin(2.0 * sky.params.x), turn3 = sin(3.0 * sky.params.x);
    vec4 drift = vec4(turn * 1.2 + 0.7, -turn2 * 0.8 + 2.1, turn3 * 0.9 + 1.3, turn * 2.4 + 0.4);

    int curtains = int(sky.params.w);
    float lit = 0.0;
    float tint = 0.0;
    for (int k = 0; k < curtains; ++k) {
        float index = float(k) + 0.5;
        uint seed = scramble(uint(k) + 17u);
        uint seed2 = scramble(seed);
        uint seed3 = scramble(seed2);


        float r1 = float(seed & 1023u) / 1023.0;
        float r2 = float((seed >> 10u) & 1023u) / 1023.0;
        float r3 = float((seed >> 20u) & 1023u) / 1023.0;
        float r4 = float(seed2 & 1023u) / 1023.0;
        float r5 = float((seed2 >> 10u) & 1023u) / 1023.0;
        float r6 = float((seed2 >> 20u) & 1023u) / 1023.0;
        float r7 = float(seed3 & 1023u) / 1023.0;
        float r8 = float((seed3 >> 10u) & 1023u) / 1023.0;
        float r9 = float((seed3 >> 20u) & 1023u) / 1023.0;
        float r10 = float((seed ^ seed3) & 1023u) / 1023.0;


        float angle = r1 * 6.2831853 + 0.18 * sin(drift.x * 0.7 + index * 1.7);
        vec2 normal = vec2(cos(angle), sin(angle));
        vec2 tangent = vec2(-normal.y, normal.x);
        float side = r2 < 0.5 ? -1.0 : 1.0;




        float offset = side * (12.0 + 110.0 * r9 * r9) + 6.0 * sin(drift.y * 0.55 + index * 2.1);
        float bend_size = 8.0 + 34.0 * r3;
        float bend_rate = 0.008 + 0.026 * r4;
        float thickness = 0.5 + 2.4 * r5;
        float glow = 0.10 + 0.90 * r6 * r6;
        float wobble = drift.z * (0.4 + 0.8 * r4) + index * 3.1;
        float lean = 14.0 * (r7 - 0.5);
        float middle = (r8 * 2.0 - 1.0) * 90.0;
        float half_length = 16.0 + 55.0 * r10;







        float denom = dot(heading, normal);
        float grazing = abs(denom);
        float edge = smoothstep(grazing_floor * 0.5, grazing_floor * 2.0, grazing);
        if (edge <= 0.0) continue;
        float range = offset / denom;
        if (range <= 1.0) continue;



        float bend = bend_size * sin(range * dot(heading, tangent) * bend_rate + wobble)
                   + bend_size * 0.5 * sin(range * dot(heading, tangent) * bend_rate * 2.7 + wobble * 1.7);
        range = (offset + bend) / denom;
        if (range <= 1.0) continue;
        float height = clamp((range * rise - foot_height) / (top_height - foot_height), 0.0, 1.0);
        range = (offset + bend + lean * height) / denom;
        if (range <= 1.0) continue;
        float h = (range * rise - foot_height) / (top_height - foot_height);
        if (h < -0.2 || h > 1.2) continue;


        float profile = smoothstep(-0.12, 0.05, h) * (1.0 - smoothstep(0.35, 1.05, h));
        profile *= 1.0 + 1.6 * exp(-max(h, 0.0) * 6.0);


        float along = range * dot(heading, tangent) - middle;
        float window = half_length * half_length / (half_length * half_length + along * along);







        float path = min(thickness / grazing, 3.0) * edge;


        float near = smoothstep(16.0, 42.0, range);
        float weight = glow * profile * window * path * near * exp(-range * 0.009);
        lit += weight;
        tint += weight * clamp(h, 0.0, 1.0);
    }
    float total = lit;
    lit /= 17.0;



    float overhead = smoothstep(0.02, 0.20, ground);
    field = vec2(lit * above * overhead, total > 0.0001 ? tint / total : 0.0);
}
