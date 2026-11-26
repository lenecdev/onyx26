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










float filaments(vec3 dir, float phase, float footprint, float height) {
    float azimuth = atan(dir.z, dir.x);



    float wander = 1.7 * sin(azimuth * 23.0 + sin(phase) * 1.3)
                 + 0.8 * sin(azimuth * 61.0 - sin(2.0 * phase));
    const float count = 160.0;



    float blur = count * footprint;
    float keep = exp(-blur * blur * 0.22);


    float groove = 0.5 - 0.5 * sin(azimuth * count + wander);
    groove *= groove;



    float patchy = 0.5 + 0.5 * sin(azimuth * 6.0 - sin(phase * 0.7) * 1.4);
    float broken = 0.5 + 0.5 * sin(height * 9.0 + azimuth * 13.0 + phase * 0.6);
    return 0.22 * keep * groove
         * (0.05 + 0.95 * patchy * patchy) * (0.15 + 0.85 * broken * broken);
}

void main() {
    vec2 ndc = uv * 2.0 - 1.0;
    vec4 a = sky.inverse * vec4(ndc, 0.0, 1.0);


    vec4 b = a + sky.inverse[2];
    vec4 point = abs(a.w) > abs(b.w) ? a : b;
    vec3 dir = normalize(point.xyz * (point.w < 0.0 ? -1.0 : 1.0));





    vec3 tone = sky.sky.rgb;

    vec2 field = texture(density, uv).rg;


    float gain = mix(2.6, 5.0, sky.params.z);







    float steep = max(0.0, field.x * gain);
    steep *= steep;
    steep *= steep;
    float drawn = steep / (1.0 + steep);


    float footprint = length(fwidth(dir.xz)) / max(length(dir.xz), 1e-3);


    float rayed = smoothstep(0.02, 0.16, dir.y) * (1.0 - 0.65 * field.y);



    float cut = 0.0;
    if (drawn > 0.003 && rayed > 0.0) cut = filaments(dir, sky.params.x, footprint, dir.y) * rayed;



    float core = max(drawn * drawn * (1.0 - 2.6 * cut), 0.0);
    drawn *= 1.0 - cut;
    vec3 upper = sky.accent.rgb * vec3(0.66, 0.81, 1.19);
    tone += mix(sky.accent.rgb, upper, field.y) * drawn * sky.params.y;



    tone += vec3(1.0) * core * 0.34 * sky.params.y;





    uvec3 cell = uvec3(ivec3(dir * 420.0) + 4096);
    uint hash = cell.x * 2654435761u ^ cell.y * 246822519u ^ cell.z * 3266489917u;
    hash = (hash ^ (hash >> 15u)) * 2246822519u;
    hash ^= hash >> 13u;
    tone += (float(hash & 1023u) / 1023.0 - 0.5) / 255.0;


    color = vec4(max(tone, vec3(0.0)), 1.0);
}
