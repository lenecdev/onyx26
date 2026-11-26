#version 450
#extension GL_GOOGLE_include_directive : require









layout(set = 0, binding = 0) uniform sampler2D scene;
layout(set = 1, binding = 0) uniform sampler2D sceneDepth;
#include "weather_common.glsl"
layout(set = 3, binding = 0) uniform sampler2D wetnessField;
layout(push_constant) uniform Draw { ivec4 mode; } draw;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

vec3 positionAt(vec2 at, float depth) {
    vec4 point = frame.inverseProjection * vec4(at * 2.0 - 1.0, depth, 1.0);
    return point.xyz / point.w;
}



vec3 normalAt(vec3 centre) {
    vec2 texel = frame.screen.zw;
    vec3 right = positionAt(uv + vec2(texel.x, 0), texture(sceneDepth, uv + vec2(texel.x, 0)).r);
    vec3 left = positionAt(uv - vec2(texel.x, 0), texture(sceneDepth, uv - vec2(texel.x, 0)).r);
    vec3 down = positionAt(uv + vec2(0, texel.y), texture(sceneDepth, uv + vec2(0, texel.y)).r);
    vec3 up = positionAt(uv - vec2(0, texel.y), texture(sceneDepth, uv - vec2(0, texel.y)).r);
    vec3 dx = abs(right.z - centre.z) + abs(right.y - centre.y) < abs(centre.z - left.z) + abs(centre.y - left.y)
        ? right - centre : centre - left;
    vec3 dy = abs(down.z - centre.z) + abs(down.y - centre.y) < abs(centre.z - up.z) + abs(centre.y - up.y)
        ? down - centre : centre - up;
    vec3 normal = normalize(cross(dy, dx));
    return dot(normal, centre) > 0.0 ? -normal : normal;
}



float groundWetness(vec3 point, float exposed) {
    if (exposed >= 0.999) return 1.0;
    ivec2 size = textureSize(wetnessField, 0);
    vec2 at = uv * vec2(size) - 0.5;
    ivec2 base = ivec2(floor(at));
    vec2 f = fract(at);
    float sum = 0.0, total = 0.0;
    float nearest = 1e9, fallback = exposed;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x) {
            vec2 tap = texelFetch(wetnessField,
                clamp(base + ivec2(x, y), ivec2(0), size - 1), 0).rg;
            float apart = abs(tap.y - point.y);
            float weight = (x == 1 ? f.x : 1.0 - f.x) * (y == 1 ? f.y : 1.0 - f.y)
                         * (1.0 - smoothstep(1.25, 3.0, apart));
            sum += tap.x * weight;
            total += weight;
            if (apart < nearest) { nearest = apart; fallback = tap.x; }
        }
    return max(exposed, total > 1e-4 ? sum / total : (nearest < 3.0 ? fallback : exposed));
}







vec2 ripples(vec2 world, float time, float rain, out float ring) {
    vec2 slope = vec2(0);
    ring = 0.0;
    float rate = 0.55 + 1.6 * rain;
    const float width = 0.045;
    for (int layer = 0; layer < 2; ++layer) {
        vec2 grid = world * 2.0 + float(layer) * vec2(0.37, 0.61);
        vec2 cell = floor(grid);
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x) {
                vec2 id = cell + vec2(x, y);
                uvec2 key = uvec2(ivec2(id) + 65536) + uvec2(layer * 7919);
                vec2 centre = id + 0.15 + 0.7 * vec2(random2(key), random2(key + 13u));
                float age = fract(time * rate * (0.8 + 0.4 * random2(key + 29u)) + random2(key + 41u));
                vec2 offset = grid - centre;
                float distance = length(offset);
                float fade = pow(1.0 - age, 1.5);
                vec2 outward = offset / max(distance, 1e-3);

                for (int k = 0; k < 2; ++k) {
                    float radius = age * (k == 0 ? 0.85 : 0.55);
                    float amplitude = fade * (k == 0 ? 1.0 : 0.5);
                    float across = (distance - radius) / width;
                    float profile = exp(-across * across);
                    ring += profile * amplitude;
                    slope += outward * (-across * profile) * amplitude;
                }
            }
    }
    return slope;
}



float traceReflection(vec3 origin, vec3 direction, vec3 normal, out vec2 hit) {
    hit = uv;
    float travelled = 0.25;
    float stride = 0.35;
    vec3 previous = origin;
    bool inFront = false;
    for (int i = 0; i < 28; ++i) {
        vec3 point = origin + direction * travelled;
        vec4 clip = frame.viewProjection * vec4(point, 1.0);
        if (clip.w <= 0.05 || travelled > 80.0) return 0.0;
        vec2 at = clip.xy / clip.w * 0.5 + 0.5;
        if (any(lessThan(at, vec2(0))) || any(greaterThan(at, vec2(1)))) return 0.0;
        float depth = texture(sceneDepth, at).r;
        float behind = depth > 0.0 ? clip.w - linearDepth(depth) : -1e9;
        if (behind > 0.0 && inFront) {
            vec3 front = previous, back = point;
            for (int j = 0; j < 5; ++j) {
                vec3 middle = (front + back) * 0.5;
                vec4 m = frame.viewProjection * vec4(middle, 1.0);
                vec2 mat = m.xy / m.w * 0.5 + 0.5;
                float md = texture(sceneDepth, mat).r;
                if (md > 0.0 && m.w > linearDepth(md)) back = middle; else front = middle;
            }
            vec4 final = frame.viewProjection * vec4(back, 1.0);
            hit = final.xy / final.w * 0.5 + 0.5;
            float hitDepth = texture(sceneDepth, hit).r;
            if (hitDepth <= 0.0) return 0.0;


            float error = abs(final.w - linearDepth(hitDepth));
            float thickness = 0.08 + min(0.24, final.w * 0.0015);
            vec3 reflectedPoint = positionAt(hit, hitDepth);
            float aboveWater = dot(reflectedPoint - origin, normal);
            if (error >= thickness || aboveWater <= 0.02) return 0.0;
            float border = min(min(hit.x, hit.y), min(1.0 - hit.x, 1.0 - hit.y));
            return (1.0 - smoothstep(thickness * 0.35, thickness, error))
                 * smoothstep(0.0, 0.08, border)
                 * smoothstep(0.02, 0.15, aboveWater)
                 * (1.0 - smoothstep(32.0, 80.0, travelled));
        }
        inFront = behind <= 0.0;
        previous = point;
        travelled += stride;
        stride *= 1.18;
    }
    return 0.0;
}

float luminance(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }



bool snowing() { return int(frame.extra.x + 0.5) == 3; }
vec3 veilColor(float overcast) {
    if (snowing()) return vec3(luminance(frame.sky.rgb)) * vec3(0.97, 0.99, 1.06);
    return frame.sky.rgb * (1.0 - 0.3 * overcast);
}

void main() {
    float depth = texture(sceneDepth, uv).r;
    float overcast = frame.sky.w;
    vec3 behind = texture(scene, uv).rgb;


    if (depth <= 0.0) {
        float veil = frame.haze.x;
        float alpha = 1.0 - (1.0 - overcast) * (1.0 - veil);
        if (alpha <= 0.001) discard;
        vec3 grey = vec3(luminance(behind)) * vec3(0.92, 0.95, 1.0);
        vec3 hazeColor = veilColor(overcast);
        color = vec4((grey * overcast * (1.0 - veil) + hazeColor * veil) / alpha, alpha);
        return;
    }

    if (frame.rain.y <= 0.0 && frame.counts.w <= 0.0 && frame.haze.x <= 0.0) discard;
    vec3 point = positionAt(uv, depth);
    float distance = length(point);
    vec3 world = vec3(frame.camera.x + point.x, frame.camera.y + point.y, frame.camera.z + point.z);
    vec3 normal = normalAt(point);
    float up = clamp(normal.y, 0.0, 1.0);







    vec3 probe = point + normal * 0.35;
    vec2 between = fract(frame.camera.xz + probe.xz - 0.5);
    vec2 corner = probe.xz - between;
    float height = frame.camera.y + probe.y;
    vec4 open = vec4(
        height >= columnHeight(corner) - 0.05 ? 1.0 : 0.0,
        height >= columnHeight(corner + vec2(1.0, 0.0)) - 0.05 ? 1.0 : 0.0,
        height >= columnHeight(corner + vec2(0.0, 1.0)) - 0.05 ? 1.0 : 0.0,
        height >= columnHeight(corner + vec2(1.0, 1.0)) - 0.05 ? 1.0 : 0.0);
    vec2 blend = smoothstep(0.0, 1.0, between);
    float exposed = mix(mix(open.x, open.y, blend.x), mix(open.z, open.w, blend.x), blend.y);
    float near = fluidSurface(point) ? 0.0 : 1.0 - smoothstep(56.0, 88.0, distance);
    float level = smoothstep(0.7, 0.95, up);
    vec2 water = vec2(0);
    if (frame.rain.y > 0.0 && level > 0.0 && near > 0.0) {
        float wet = groundWetness(point, exposed);
        water = vec2(wet, wet * frame.rain.z);
    }
    float puddle = water.y * smoothstep(0.25, 0.75, frame.rain.y) * level;


    float wetness = frame.rain.y * mix(exposed, water.x, level) * near;



    float keep = 1.0;
    vec3 added = vec3(0);


    float darken = wetness * mix(0.06, 0.12, up);

    float cover = frame.counts.w * exposed * near * smoothstep(0.55, 0.9, up);
    if (cover > 0.0) {
        float patches = valueNoise(world.xz / 2.0, 2048u) * 0.6 + valueNoise(world.xz, 4096u) * 0.4;
        cover *= smoothstep(1.0 - cover * 1.2, 1.0 - cover * 1.2 + 0.25, patches);
    }
    float mirror = 0.0;
    vec3 reflection = vec3(0);
    float ringAmount = 0.0;
    vec3 ringLight = vec3(0);


    if (wetness > 0.0 && level > 0.0) {

        float sheen = 0.12 * wetness * level;


        float rings = 0.0;
        vec2 slope = vec2(0);
        float close = 1.0 - smoothstep(14.0, 32.0, distance);
        if (frame.rain.x > 0.0 && close > 0.0) {
            slope = ripples(world.xz, frame.camera.w, frame.rain.x, rings) * close * exposed;
            rings *= close * exposed;
        }
        vec3 surface = normalize(vec3(-slope.x * 0.08, 1.0, -slope.y * 0.08));
        vec3 view = normalize(point);
        vec3 ray = reflect(view, surface);
        float facing = clamp(dot(-view, surface), 0.0, 1.0);
        float fresnel = 0.02 + 0.98 * pow(1.0 - facing, 5.0);
        vec2 hit;
        vec3 sky = frame.sky.rgb * (1.0 - 0.35 * overcast);
        reflection = sky;
        float distant = 1.0 - smoothstep(40.0, 88.0, distance);
        if (distant > 0.001 && frame.rain.w > 0.0) {
            float confidence = traceReflection(point + surface * 0.04, ray, surface, hit) * distant;
            if (confidence > 0.001)
                reflection = mix(sky, texture(scene, hit).rgb, confidence);
        }


        mirror = max(puddle * frame.rain.y * near, sheen * wetness)
               * frame.rain.w * mix(0.3, 1.0, fresnel);

        darken *= 1.0 - puddle * 0.5;


        ringAmount = clamp(rings, 0.0, 1.0) * mix(0.12, 0.6, puddle) * wetness * level;
        ringLight = max(reflection, sky) * 1.35 + 0.05;
    }



    float haze = frame.haze.x * (1.0 - exp(-distance / max(frame.haze.y, 1.0)));
    vec3 hazeColor = veilColor(overcast);

    vec3 snow = vec3(0.96, 0.97, 1.0) * (0.9 + 0.1 * up);

    keep *= 1.0 - darken; added *= 1.0 - darken;
    keep *= 1.0 - cover; added = added * (1.0 - cover) + snow * cover;
    keep *= 1.0 - mirror; added = added * (1.0 - mirror) + reflection * mirror;
    keep *= 1.0 - ringAmount; added = added * (1.0 - ringAmount) + ringLight * ringAmount;
    keep *= 1.0 - haze; added = added * (1.0 - haze) + hazeColor * haze;
    float alpha = 1.0 - keep;
    if (alpha <= 0.001) discard;
    color = vec4(added / alpha, alpha);
}
