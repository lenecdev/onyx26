#version 450







































layout(set = 0, binding = 0) uniform sampler2D sceneDepth;
layout(push_constant) uniform Droplet {
    vec4 quad;
    vec4 head;
    vec4 tail;
    vec4 tint;
    vec2 shape;
    vec2 inverse_display;
    vec4 depth;

    vec2 depth_line;
    vec2 waist;
} blob;
layout(location = 0) in vec2 pos;
layout(location = 0) out vec4 color;

const float cutoff = 0.003;
const float veil_reach = 0.75;
const float veil_core = 0.30;
const float tail_veil = 0.40;
const float halo_level = 0.22;
const float halo_dims = 0.85;
const float core_white = 0.95;
const float core_cools = 0.35;
const float covers_from = 0.35;
const float knee = 0.85;




const int body_balls = 8;
const float melt_fraction = 0.6;
















const float passing = 0.3;

const float passing_floor = 0.02;
const float share_falloff = 0.3;
float scene_depth() {
    ivec2 size = textureSize(sceneDepth, 0);
    ivec2 at = clamp(ivec2(gl_FragCoord.xy), ivec2(0), size - 1);
    return blob.depth_line.x / (texelFetch(sceneDepth, at, 0).r + blob.depth_line.y);
}

void ball_light(inout float shown, inout float weight, float scene, vec2 centre, float radius,
                float depth, float head_radius) {
    float share = exp(-max(length(pos - centre) - radius, 0.0) / (share_falloff * head_radius));
    float nearest_point = depth - blob.depth.z * radius / head_radius;
    float soft = max(passing * blob.depth.z, passing_floor);
    shown += share * smoothstep(-soft, soft, scene - nearest_point);
    weight += share;
}

void main() {
    vec2 chord = blob.tail.zw - blob.head.xy;
    float span = max(length(chord), 1e-3);
    vec2 axis = chord / span;
    vec2 rel = pos - blob.head.xy;













    float head_radius = max(blob.head.z, 0.001);
    float tip_radius = max(blob.shape.x, 0.001);
    float melt = melt_fraction * head_radius;
    float surface_distance = length(rel) - head_radius;


    float scene = blob.depth.w < 0.0 ? 0.0 : scene_depth();
    bool tested = blob.depth.w >= 0.0 && scene > blob.depth.w && !isinf(scene);

    float bend_depth = 2.0 * blob.waist.x - 0.5 * (blob.depth.x + blob.depth.y);
    float lit = 0.0, weight = 0.0;
    if (tested) ball_light(lit, weight, scene, blob.head.xy, head_radius, blob.depth.x, head_radius);
    for (int i = 1; i <= body_balls; ++i) {
        float t = float(i) / float(body_balls);
        vec2 centre = mix(mix(blob.head.xy, blob.tail.xy, t), mix(blob.tail.xy, blob.tail.zw, t), t);
        float radius = mix(head_radius, tip_radius, t);
        float ball = length(pos - centre) - radius;
        float h = max(melt - abs(surface_distance - ball), 0.0) / melt;
        surface_distance = min(surface_distance, ball) - h * h * melt * 0.25;
        if (tested)
            ball_light(lit, weight, scene, centre, radius,
                       mix(mix(blob.depth.x, bend_depth, t), mix(bend_depth, blob.depth.y, t), t),
                       head_radius);
    }







    float along = dot(rel, axis);
    float outside = surface_distance / head_radius;
    float reach = max(blob.head.w / head_radius, 0.05);









    float foreshortened = smoothstep(0.5, 2.0, span / head_radius);
    float tailward = smoothstep(-0.5 * head_radius, span + 0.5 * head_radius, along) * foreshortened;

















    float ends_at = 1.0 + reach * veil_reach;
    float out_of_it = clamp((1.0 + outside) / ends_at, 0.0, 1.0);
    float thinning = 1.0 - smoothstep(veil_core, 1.0, out_of_it);



    float density = thinning * mix(1.0, tail_veil, tailward);




    float x = clamp(max(outside, 0.0) / reach, 0.0, 1.0);


    float profile = 1.0 - x * x;
    profile = profile * profile / (1.0 + 6.0 * x * x);
    float halo = profile * mix(1.0, halo_dims, tailward) * halo_level;

    if (max(density, halo) * blob.tint.a < cutoff) discard;
    float shown = tested ? lit / max(weight, 1e-6) : 1.0;
    if (shown <= 0.0) discard;






    float heart = thinning * thinning * (1.0 - core_cools * tailward);
    vec3 hot = mix(blob.tint.rgb, vec3(1.0), core_white * heart);






    float cover = density * smoothstep(0.0, covers_from, blob.shape.y) * blob.tint.a * shown;
    vec3 emission = (hot * density + blob.tint.rgb * halo) * blob.tint.a * blob.shape.y * shown;







    vec3 above = max(emission - knee, 0.0);
    emission = min(emission, vec3(knee)) + (1.0 - knee) * (1.0 - exp(-above / (1.0 - knee)));




    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    color = vec4(max(emission + (noise - 0.5) * (1.0 / 255.0), vec3(0.0)), cover);
}
