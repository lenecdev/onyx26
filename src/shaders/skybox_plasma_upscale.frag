#version 450
















layout(set = 0, binding = 0) uniform sampler2D density;
layout(push_constant) uniform Sky {
    mat4 inverse;
    vec4 sky;
    vec4 accent;
    vec4 params;
} sky;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

void main() {
    vec2 ndc = uv * 2.0 - 1.0;
    vec4 a = sky.inverse * vec4(ndc, 0.0, 1.0);


    vec4 b = a + sky.inverse[2];
    vec4 point = abs(a.w) > abs(b.w) ? a : b;
    vec3 dir = normalize(point.xyz * (point.w < 0.0 ? -1.0 : 1.0));



    vec3 tone = sky.sky.rgb;

    vec2 field = texture(density, uv).rg;
    float slow = field.y;


    float low = mix(0.75, 0.15, sky.params.z);
    float r = clamp((field.x - low) / max(1.0 - low, 1e-3), 0.0, 1.0);

    float region = clamp(0.30 + 1.40 * slow * slow, 0.0, 1.5);

    float bright = sky.params.y;










    float soft = r * sqrt(r);
    float x = r * r;
    float wisp = x * x * r;
    tone += sky.accent.rgb * (0.30 * soft * (0.55 + 0.45 * region)) * bright;


    tone += mix(sky.accent.rgb, vec3(1.0), 0.72) * (1.5 * wisp * region) * bright;





    uvec3 cell = uvec3(ivec3(dir * 420.0) + 4096);
    uint hash = cell.x * 2654435761u ^ cell.y * 246822519u ^ cell.z * 3266489917u;
    hash = (hash ^ (hash >> 15u)) * 2246822519u;
    hash ^= hash >> 13u;
    tone += (float(hash & 1023u) / 1023.0 - 0.5) / 255.0;


    color = vec4(max(tone, vec3(0.0)), 1.0);
}
