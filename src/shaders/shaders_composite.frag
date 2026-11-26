#version 450




layout(set = 0, binding = 0) uniform sampler2D scene;
layout(set = 1, binding = 0) uniform sampler2D bloomed;
layout(set = 2, binding = 0) uniform sampler2D sceneDepth;
layout(push_constant) uniform Shaders {
    vec4 projection;
    vec4 sun;
    vec4 sunColor;
    vec4 fogColor;
    vec4 effects;
    vec4 grade;
    vec4 screen;
} p;



const int MAX_LIGHTS = 64;
layout(std430, set = 3, binding = 0) readonly buffer Lights {
    vec4 header;
    mat4 inverseViewProjection;
    vec4 light[MAX_LIGHTS * 4];

} lights;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

const int OCCLUSION_TAPS = 12;
const int RAY_STEPS = 24;
const float GOLDEN_ANGLE = 2.39996323;


bool isSky(float depth) { return depth <= 0.0; }

float viewDistance(float depth) { return p.projection.w / (depth + p.projection.z); }
vec3 viewPosition(vec2 at, float depth) {
    float z = viewDistance(depth);
    vec2 ndc = at * 2.0 - 1.0;
    return vec3(ndc.x * z / p.projection.x, ndc.y * z / p.projection.y, z);
}
vec3 viewPositionAt(vec2 at) { return viewPosition(at, texture(sceneDepth, at).r); }
float luma(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }


float noise(vec2 pixel) { return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))); }



vec3 surfaceNormal(vec3 center) {
    vec2 px = p.screen.xy;
    vec3 right = viewPositionAt(uv + vec2(px.x, 0.0)) - center;
    vec3 left = center - viewPositionAt(uv - vec2(px.x, 0.0));
    vec3 down = viewPositionAt(uv + vec2(0.0, px.y)) - center;
    vec3 up = center - viewPositionAt(uv - vec2(0.0, px.y));
    vec3 dx = abs(right.z) < abs(left.z) ? right : left;
    vec3 dy = abs(down.z) < abs(up.z) ? down : up;
    vec3 n = normalize(cross(dx, dy));
    return dot(n, center) > 0.0 ? -n : n;
}



float occlusion(vec3 center, float depth) {
    if (p.effects.x <= 0.0 || center.z > 96.0) return 1.0;
    vec3 n = surfaceNormal(center);
    vec3 helper = abs(n.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 t = normalize(cross(helper, n));
    vec3 b = cross(n, t);
    float radius = 0.75;
    float spin = noise(gl_FragCoord.xy) * 6.2831853;
    float blocked = 0.0;
    for (int i = 0; i < OCCLUSION_TAPS; ++i) {
        float f = (float(i) + 0.5) / float(OCCLUSION_TAPS);
        float angle = float(i) * GOLDEN_ANGLE + spin;
        float r = sqrt(f);
        vec3 dir = vec3(cos(angle) * r, sin(angle) * r, sqrt(1.0 - f));
        float reach = radius * mix(0.15, 1.0, f * f);
        vec3 s = center + (t * dir.x + b * dir.y + n * dir.z) * reach;
        if (s.z <= 0.05) continue;
        vec2 at = vec2(s.x * p.projection.x / s.z, s.y * p.projection.y / s.z) * 0.5 + 0.5;
        if (any(lessThan(at, vec2(0.0))) || any(greaterThan(at, vec2(1.0)))) continue;
        float d = texture(sceneDepth, at).r;
        if (isSky(d)) continue;
        float found = viewDistance(d);
        float contact = smoothstep(0.0, 1.0, radius / max(abs(center.z - found), 1e-3));
        blocked += (found < s.z - 0.03 ? 1.0 : 0.0) * contact;
    }
    float ao = 1.0 - blocked / float(OCCLUSION_TAPS);

    float fade = 1.0 - smoothstep(48.0, 96.0, center.z);
    return mix(1.0, pow(clamp(ao, 0.0, 1.0), 1.0 + p.effects.x), fade);
}



float shafts() {
    if (p.sun.z <= 0.0) return 0.0;
    vec2 delta = (p.sun.xy - uv) / float(RAY_STEPS);
    vec2 at = uv + delta * noise(gl_FragCoord.xy);
    float decay = 1.0, light = 0.0, total = 0.0;
    for (int i = 0; i < RAY_STEPS; ++i) {
        at += delta;
        bool inside = all(greaterThanEqual(at, vec2(0.0))) && all(lessThanEqual(at, vec2(1.0)));
        light += (inside && isSky(texture(sceneDepth, at).r) ? 1.0 : 0.0) * decay;
        total += decay;
        decay *= 0.95;
    }
    vec2 away = (uv - p.sun.xy) * vec2(p.screen.z, 1.0);
    float glow = exp(-length(away) * 2.2);
    return light / total * glow * p.sun.z;
}

vec3 worldAt(vec2 at, float depth) {
    vec4 h = lights.inverseViewProjection * vec4(at * 2.0 - 1.0, depth, 1.0);
    return h.xyz / h.w;
}
vec3 worldNormal(vec3 center) {
    vec2 px = p.screen.xy;
    vec3 right = worldAt(uv + vec2(px.x, 0.0), texture(sceneDepth, uv + vec2(px.x, 0.0)).r) - center;
    vec3 left = center - worldAt(uv - vec2(px.x, 0.0), texture(sceneDepth, uv - vec2(px.x, 0.0)).r);
    vec3 down = worldAt(uv + vec2(0.0, px.y), texture(sceneDepth, uv + vec2(0.0, px.y)).r) - center;
    vec3 up = center - worldAt(uv - vec2(0.0, px.y), texture(sceneDepth, uv - vec2(0.0, px.y)).r);
    vec3 dx = dot(right, right) < dot(left, left) ? right : left;
    vec3 dy = dot(down, down) < dot(up, up) ? down : up;
    vec3 n = normalize(cross(dx, dy));
    return dot(n, center) > 0.0 ? -n : n;
}


vec3 dynamicLights(bool sky, float depth, vec3 lin) {
    int count = min(int(lights.header.x + 0.5), MAX_LIGHTS);
    if (count <= 0) return vec3(0.0);

    vec3 ray = normalize(worldAt(uv, 1.0));
    vec3 surface = vec3(0.0), halo = vec3(0.0), n = vec3(0.0), position = vec3(0.0);
    float reach = 1e4;
    if (!sky) {
        position = worldAt(uv, depth);
        n = worldNormal(position);
        reach = length(position);
    }
    for (int i = 0; i < count; ++i) {
        vec4 at = lights.light[i * 4];
        vec4 tone = lights.light[i * 4 + 1];
        vec3 extent = lights.light[i * 4 + 3].xyz;
        bool box = extent.x > 0.0;
        vec4 shape = lights.light[i * 4 + 2];
        float ring = shape.x, span = shape.y, body = shape.z;
        vec3 color = pow(max(tone.rgb, vec3(0.0)), vec3(2.2)) * tone.w;
        float radius = max(at.w, 0.1);
        if (!sky) {


            vec3 source = at.xyz;

            source.y += clamp(position.y - at.y, -span, span);

            if (box) source = at.xyz + clamp(position - at.xyz, -extent, extent);
            if (ring > 0.0) {
                vec2 across = position.xz - at.xz;
                float outward = length(across);
                source.xz = at.xz + (outward > 1e-4 ? across / outward : vec2(1.0, 0.0)) * ring;
            }
            vec3 toward = source - position;
            float distance = max(length(toward) - body, 0.0);


            bool itself = (body > 0.0 && length(toward) < body * 1.15 + 0.05) ||
                (box && all(lessThan(abs(position - at.xyz), extent + 0.02)));
            if (distance < radius && !itself) {
                float falloff = 1.0 - distance / radius;
                falloff *= falloff;
                float facing = clamp(dot(n, toward / max(length(toward), 1e-3)) * 0.75 + 0.25, 0.0, 1.0);


                vec3 thrown = mix(vec3(dot(color, vec3(0.2126, 0.7152, 0.0722))), color,
                                clamp(lights.header.z, 0.0, 1.0));
                surface += thrown * falloff * facing;
            }
        }


        if (ring > 0.0 || body > 0.0 || box) continue;

        float along = clamp(dot(at.xyz, ray), 0.0, reach);
        float miss = length(at.xyz - ray * along);
        float size = 0.06 * radius + 0.12;


        float away = smoothstep(0.75, 2.5, length(at.xyz));
        halo += color * exp(-(miss * miss) / (size * size)) * 0.3 * away;
    }



    float peak = max(lin.r, max(lin.g, lin.b));
    vec3 albedo = lin / max(peak, 1e-3) * clamp(peak * 4.0, 0.25, 1.0) * 0.8;
    float grey = dot(albedo, vec3(0.2126, 0.7152, 0.0722));
    float saturation = clamp((peak - min(lin.r, min(lin.g, lin.b))) / max(peak, 1e-3), 0.0, 1.0);
    albedo = mix(vec3(grey), albedo, saturation * 0.6 + 0.4);
    return albedo * surface + halo;
}

vec3 aces(vec3 x) {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}
vec3 hable(vec3 x) {
    const float A = 0.15, B = 0.50, C = 0.10, D = 0.20, E = 0.02, F = 0.30;
    return ((x * (A * x + C * B) + D * E) / (x * (A * x + B) + D * F)) - E / F;
}


vec3 tonemap(vec3 x, int preset) {
    const float white = 1.6;
    if (preset == 1) return hable(x * 2.0) / hable(vec3(white * 2.0));
    return aces(x) / aces(vec3(white));
}

void main() {
    vec3 original = texture(scene, uv).rgb;
    float depth = texture(sceneDepth, uv).r;
    bool sky = isSky(depth);
    int preset = int(p.grade.w + 0.5);
    vec3 lin = pow(max(original, vec3(0.0)), vec3(2.2));
    vec3 lit = dynamicLights(sky, depth, lin);


    if (lights.header.y < 0.5) {
        vec3 plain = pow(lin + lit, vec3(1.0 / 2.2));
        color = vec4(mix(original, clamp(plain, 0.0, 1.0), p.grade.z), 1.0);
        return;
    }
    vec3 sunLin = pow(p.sunColor.rgb, vec3(2.2));
    float daylight = p.sun.w;
    if (!sky) {
        vec3 center = viewPosition(uv, depth);
        lin *= occlusion(center, depth);


        float lit = smoothstep(0.05, 0.5, luma(lin));
        vec3 cool = vec3(0.86, 0.94, 1.10);
        vec3 tint = mix(cool, mix(vec3(1.0), sunLin * 1.25, lit), daylight);
        lin *= mix(vec3(1.0), tint, p.sunColor.w);

        float range = center.z;
        float haze = p.fogColor.w * (1.0 - exp(-max(range - 12.0, 0.0) * 0.012)) * 0.65;
        lin = mix(lin, pow(p.fogColor.rgb, vec3(2.2)), haze);
    }
    lin += lit;
    vec3 glow = pow(texture(bloomed, uv).rgb, vec3(2.2));
    float bright = smoothstep(0.35, 0.9, luma(glow));
    lin += glow * bright * p.effects.y * 0.55;
    lin += sunLin * shafts() * 1.4;
    if (p.screen.w > 0.5) lin *= vec3(0.85, 0.97, 1.05);
    float exposure = p.effects.z * (preset == 2 ? 1.1 : 1.0);
    vec3 mapped = pow(tonemap(lin * exposure, preset), vec3(1.0 / 2.2));
    float saturation = p.effects.w * (preset == 2 ? 1.25 : preset == 1 ? 0.9 : 1.05);
    mapped = mix(vec3(luma(mapped)), mapped, saturation);
    float contrast = p.grade.x * (preset == 2 ? 1.06 : preset == 1 ? 0.96 : 1.0);
    mapped = (mapped - 0.5) * contrast + 0.5;
    if (preset == 1) mapped = mix(mapped, mapped * vec3(1.03, 1.0, 0.94), 0.8);
    vec2 edge = (uv - 0.5) * vec2(p.screen.z, 1.0);
    mapped *= mix(1.0, smoothstep(1.15, 0.35, length(edge)), p.grade.y);
    color = vec4(mix(original, clamp(mapped, 0.0, 1.0), p.grade.z), 1.0);
}
