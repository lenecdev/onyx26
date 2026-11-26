#version 450


















layout(push_constant) uniform Sky {
    mat4 inverse;
    vec4 sky;
    vec4 accent;
    vec4 params;
} sky;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec2 field;




const float spread = 3.6;


const float warp = 1.35;







const float flow_turns = 20.0;
const float back_turns = 13.0;







const uint key_x = 73856093u, key_y = 19349663u, key_z = 83492791u;
uint corner(uint x, uint y, uint z) {
    uint h = x ^ y ^ z;
    h = (h ^ (h >> 13u)) * 1274126177u;
    return h ^ (h >> 16u);
}
float noise3(vec3 p) {
    vec3 base = floor(p);
    vec3 f = p - base;
    f = f * f * (3.0 - 2.0 * f);
    uvec3 c = uvec3(ivec3(base) + 8192);
    uint x0 = c.x * key_x, x1 = x0 + key_x;
    uint y0 = c.y * key_y, y1 = y0 + key_y;
    uint z0 = c.z * key_z, z1 = z0 + key_z;
    const float scale = 1.0 / 65535.0;
    float a = float(corner(x0, y0, z0) & 0xFFFFu) * scale;
    float b = float(corner(x1, y0, z0) & 0xFFFFu) * scale;
    float cc = float(corner(x0, y1, z0) & 0xFFFFu) * scale;
    float d = float(corner(x1, y1, z0) & 0xFFFFu) * scale;
    float e = float(corner(x0, y0, z1) & 0xFFFFu) * scale;
    float g = float(corner(x1, y0, z1) & 0xFFFFu) * scale;
    float h = float(corner(x0, y1, z1) & 0xFFFFu) * scale;
    float i = float(corner(x1, y1, z1) & 0xFFFFu) * scale;
    return mix(mix(mix(a, b, f.x), mix(cc, d, f.x), f.y),
               mix(mix(e, g, f.x), mix(h, i, f.x), f.y), f.z);
}




vec3 noise3v(vec3 p) {
    vec3 base = floor(p);
    vec3 f = p - base;
    f = f * f * (3.0 - 2.0 * f);
    uvec3 c = uvec3(ivec3(base) + 8192);
    uint x0 = c.x * key_x, x1 = x0 + key_x;
    uint y0 = c.y * key_y, y1 = y0 + key_y;
    uint z0 = c.z * key_z, z1 = z0 + key_z;
    uint k[8];
    k[0] = corner(x0, y0, z0); k[1] = corner(x1, y0, z0);
    k[2] = corner(x0, y1, z0); k[3] = corner(x1, y1, z0);
    k[4] = corner(x0, y0, z1); k[5] = corner(x1, y0, z1);
    k[6] = corner(x0, y1, z1); k[7] = corner(x1, y1, z1);
    const float scale = 1.0 / 1023.0;
    vec3 out0 = vec3(0.0);
    for (int j = 0; j < 3; ++j) {
        uint shift = uint(j) * 10u;
        float a = float((k[0] >> shift) & 1023u) * scale;
        float b = float((k[1] >> shift) & 1023u) * scale;
        float cc = float((k[2] >> shift) & 1023u) * scale;
        float d = float((k[3] >> shift) & 1023u) * scale;
        float e = float((k[4] >> shift) & 1023u) * scale;
        float g = float((k[5] >> shift) & 1023u) * scale;
        float h = float((k[6] >> shift) & 1023u) * scale;
        float i = float((k[7] >> shift) & 1023u) * scale;
        out0[j] = mix(mix(mix(a, b, f.x), mix(cc, d, f.x), f.y),
                      mix(mix(e, g, f.x), mix(h, i, f.x), f.y), f.z);
    }
    return out0;
}





float fbm(vec3 p, int octaves, float footprint) {
    float sum = 0.0, total = 0.0, amplitude = 1.0, frequency = 1.0;
    for (int i = 0; i < octaves; ++i) {
        float n = noise3(p * frequency + vec3(float(i) * 31.7, float(i) * 17.3, float(i) * 23.1));
        sum += amplitude * mix(n, 0.5, smoothstep(0.30, 0.90, footprint * frequency));
        total += amplitude;
        amplitude *= 0.52;
        frequency *= 2.03;
    }
    return sum / max(total, 1e-4);
}




float turbulence(vec3 p, int octaves, float footprint) {
    float sum = 0.0, total = 0.0, amplitude = 1.0, frequency = 1.0;
    for (int i = 0; i < octaves; ++i) {
        float n = noise3(p * frequency + vec3(float(i) * 31.7, float(i) * 17.3, float(i) * 23.1));
        float folded = abs(2.0 * n - 1.0);
        sum += amplitude * mix(folded, 0.5, smoothstep(0.30, 0.90, footprint * frequency));
        total += amplitude;
        amplitude *= 0.52;
        frequency *= 2.03;
    }
    return sum / max(total, 1e-4);
}

void main() {
    vec2 ndc = uv * 2.0 - 1.0;




    vec4 a = sky.inverse * vec4(ndc, 0.0, 1.0);


    vec4 b = a + sky.inverse[2];
    vec4 point = abs(a.w) > abs(b.w) ? a : b;
    vec3 dir = normalize(point.xyz * (point.w < 0.0 ? -1.0 : 1.0));




    float turn = sky.params.x / 64.0;



    float ca = cos(turn), sa = sin(turn);
    vec3 spun = vec3(dir.x * ca - dir.z * sa, dir.y, dir.x * sa + dir.z * ca);
    vec3 plane = spun * spread;
    float footprint = length(fwidth(plane));

    int octaves = int(sky.params.w);
    float flow = turn * flow_turns, back = -turn * back_turns;
    vec3 drift = 2.0 * vec3(cos(flow), 0.6 * sin(flow), sin(flow + 1.7));
    vec3 undrift = 1.6 * vec3(cos(back), 0.6 * sin(back + 2.3), sin(back));
    vec3 coarse = plane * 0.55;





    vec3 wander = vec3(0.0);
    float amplitude = 1.0, frequency = 1.0, total = 0.0;
    for (int i = 0; i < 2; ++i) {
        vec3 pair = 0.5 * (noise3v(coarse * frequency + vec3(11.3, 4.1, 7.9) + drift) +
                           noise3v(coarse * frequency + vec3(63.7, 29.9, 41.3) + undrift));
        wander += amplitude * mix(pair, vec3(0.5),
                                  smoothstep(0.30, 0.90, footprint * 0.55 * frequency));
        total += amplitude;
        amplitude *= 0.52;
        frequency *= 2.03;
    }
    wander /= max(total, 1e-4);
    vec3 warped = plane + warp * (wander - 0.5) * 2.0;


    float veins = 1.0 - turbulence(warped, octaves, footprint);



    float slow = fbm(plane * 0.20 + vec3(91.3, 57.1, 33.7) + drift * 0.15, 1, footprint * 0.20);

    field = vec2(veins, slow);
}
