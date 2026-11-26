#version 450













layout(set = 0, binding = 0) uniform sampler2D mask;
layout(set = 1, binding = 0) uniform sampler2D depth;
layout(set = 2, binding = 0) uniform sampler2D scene;
layout(set = 3, binding = 0) uniform sampler2D drawn;
layout(push_constant) uniform Glass {
    vec4 hand;
    vec4 frame;
    vec4 up;
    vec4 sun;
    vec4 zenith;
    vec4 horizon;
    vec4 tint;
} g;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

const float FAR = 1e6;



vec3 viewAt(vec2 at, float d) {
    float distance = g.hand.w / (d + g.hand.z);
    vec2 ndc = at * 2.0 - 1.0;
    return vec3(ndc.x * distance / g.hand.x, ndc.y * distance / g.hand.y, -distance);
}

vec3 sampleView(vec2 at) {
    float d = texture(depth, at).r;
    return d > 0.0 ? viewAt(at, d) : vec3(0.0, 0.0, FAR);
}


vec2 screenOf(vec3 p) {
    vec2 ndc = vec2(g.hand.x * p.x, g.hand.y * p.y) / max(-p.z, 1e-4);
    return ndc * 0.5 + 0.5;
}



vec3 along(vec3 p, vec3 before, vec3 after) {
    vec3 forward = after - p;
    vec3 backward = p - before;
    bool forwardOk = after.z < FAR * 0.5;
    bool backwardOk = before.z < FAR * 0.5;
    if (!forwardOk && !backwardOk) return vec3(0.0);
    if (!forwardOk) return backward;
    if (!backwardOk) return forward;
    return abs(forward.z) < abs(backward.z) ? forward : backward;
}

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }



vec3 sky(vec3 r) {
    float height = dot(r, g.up.xyz);
    vec3 above = mix(g.horizon.rgb, g.zenith.rgb, smoothstep(0.0, 0.55, height));
    vec3 below = g.horizon.rgb * 0.35;
    return mix(below, above, smoothstep(-0.08, 0.04, height));
}



vec3 environment(vec3 r) {
    vec3 around = sky(r);
    if (r.z < -0.05) {
        vec2 ndc = vec2(g.frame.z * r.x, g.frame.w * r.y) / -r.z;
        vec2 at = ndc * 0.5 + 0.5;
        vec2 inside = smoothstep(vec2(0.0), vec2(0.12), at) * smoothstep(vec2(0.0), vec2(0.12), 1.0 - at);
        float seen = inside.x * inside.y * smoothstep(0.05, 0.35, -r.z);
        around = mix(around, texture(scene, clamp(at, 0.0, 1.0)).rgb, seen);
    }
    return around;
}



vec2 exitThrough(vec3 p, vec3 v, vec3 n, float ior, float thickness, out float path) {
    vec3 t = refract(v, n, 1.0 / ior);
    if (dot(t, t) < 1e-6) t = v;

    float across = max(dot(t, -n), 0.2);
    path = thickness / across;
    vec3 bent = p + t * path;
    vec3 straight = p + v * (thickness / max(dot(v, -n), 0.2));


    return uv + (screenOf(bent) - screenOf(straight)) * 3.0;
}

void main() {
    float coverage = texture(mask, uv).a;
    float d = texture(depth, uv).r;
    if (coverage < 0.002 || d <= 0.0) discard;

    vec3 p = viewAt(uv, d);
    vec2 texel = 1.0 / g.frame.xy;
    vec3 dx = along(p, sampleView(uv - vec2(texel.x, 0.0)), sampleView(uv + vec2(texel.x, 0.0)));
    vec3 dy = along(p, sampleView(uv - vec2(0.0, texel.y)), sampleView(uv + vec2(0.0, texel.y)));
    vec3 n = cross(dx, dy);
    n = dot(n, n) > 1e-14 ? normalize(n) : vec3(0.0, 0.0, 1.0);
    vec3 v = normalize(p);
    if (dot(n, v) > 0.0) n = -n;


    float thickness = g.horizon.w;
    float pathR, pathG, pathB;
    vec2 atR = exitThrough(p, v, n, 1.49, thickness, pathR);
    vec2 atG = exitThrough(p, v, n, 1.50, thickness, pathG);
    vec2 atB = exitThrough(p, v, n, 1.52, thickness, pathB);
    vec3 through = vec3(texture(scene, clamp(atR, 0.0, 1.0)).r,
                        texture(scene, clamp(atG, 0.0, 1.0)).g,
                        texture(scene, clamp(atB, 0.0, 1.0)).b);

    float crossing = pathG / max(thickness, 1e-3);
    through *= pow(max(g.tint.rgb, vec3(0.02)), vec3(crossing));



    vec3 r = reflect(v, n);
    float facing = clamp(dot(-v, n), 0.0, 1.0);
    float fresnel = 0.04 + 0.96 * pow(1.0 - facing, 5.0);
    fresnel = clamp(fresnel * g.up.w * 2.0, 0.0, 1.0);
    vec3 reflected = environment(r);
    vec3 glass = mix(through, reflected, fresnel);


    float glint = pow(max(dot(r, g.sun.xyz), 0.0), 900.0) * 6.0 + pow(max(dot(r, g.sun.xyz), 0.0), 60.0) * 0.25;
    glass += vec3(1.0, 0.97, 0.9) * glint * g.sun.w * (0.35 + g.up.w);

    color = vec4(clamp(glass, 0.0, 1.0), coverage);
}
