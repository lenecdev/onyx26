#version 450













#define MAX_LENSES 6
#define TAPS 9
#define GOLDEN 2.39996323

layout(set = 0, binding = 0) uniform sampler2D scene;


layout(push_constant) uniform Lenses {
    vec4 forward;
    vec4 right;
    vec4 up;
    vec4 view;




    vec4 lens[MAX_LENSES * 2];
} pc;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;


vec3 soften(vec2 at, float radius, vec2 aspect) {
    vec3 sum = texture(scene, at).rgb;
    for (int i = 0; i < TAPS; i++) {
        float angle = float(i) * GOLDEN;
        float reach = sqrt((float(i) + 0.5) / float(TAPS)) * radius;
        sum += texture(scene, clamp(at + vec2(cos(angle), sin(angle)) * reach * aspect,
                                    vec2(0.0), vec2(1.0))).rgb;
    }
    return sum / float(TAPS + 1);
}

void main() {
    bool flipped = pc.view.w > 0.5;

    vec2 ndc = vec2(uv.x * 2.0 - 1.0, flipped ? uv.y * 2.0 - 1.0 : 1.0 - uv.y * 2.0);
    vec3 ray = pc.forward.xyz + pc.right.xyz * (ndc.x * pc.view.x) + pc.up.xyz * (ndc.y * pc.view.y);

    float fall = ray.y;
    float safe_fall = abs(fall) < 1e-5 ? 1e-5 : fall;

    vec2 warp = vec2(0.0);
    float blur = 0.0;
    float glint = 0.0;
    int count = int(pc.up.w + 0.5);
    for (int i = 0; i < MAX_LENSES; i++) {
        if (i >= count) break;
        vec4 lens = pc.lens[i * 2];
        vec4 look = pc.lens[i * 2 + 1];

        float live = lens.w > 0.0 ? 1.0 : 0.0;

        float travel = lens.y / safe_fall;
        vec3 hit = ray * travel;
        vec2 offset = hit.xz - lens.xz;
        float radial = length(offset) / max(lens.w, 1e-4);

        float ahead = travel > 0.0 ? 1.0 : 0.0;
        float edge = smoothstep(1.0, 0.88, radial) * look.x * live * ahead;

        float slope = radial * radial * (3.0 - 2.0 * clamp(radial, 0.0, 1.0));


        vec3 along = vec3(offset.x, 0.0, offset.y);
        vec2 screen = vec2(dot(along, pc.right.xyz), dot(along, pc.up.xyz));
        warp -= normalize(screen + vec2(1e-6)) * (slope * edge * pc.right.w * look.y);
        blur = max(blur, edge * (0.3 + 0.7 * slope) * pc.forward.w * look.y);
        glint = max(glint, edge * slope);
    }
    if (blur <= 0.0 && dot(warp, warp) <= 0.0) discard;


    vec2 aspect = vec2(pc.view.z, 1.0);

    vec2 shift = vec2(warp.x, flipped ? warp.y : -warp.y);
    vec2 at = clamp(uv + shift, vec2(0.0), vec2(1.0));
    vec3 result = soften(at, blur, aspect);

    vec2 split = shift * 0.3;
    result.r = mix(result.r, texture(scene, clamp(at + split, vec2(0.0), vec2(1.0))).r, 0.6);
    result.b = mix(result.b, texture(scene, clamp(at - split, vec2(0.0), vec2(1.0))).b, 0.6);

    result *= 1.0 + glint * 0.12;
    color = vec4(clamp(result, 0.0, 1.0), 1.0);
}
