#version 450
#extension GL_GOOGLE_include_directive : require







#include "weather_common.glsl"
layout(push_constant) uniform Draw { ivec4 mode; } draw;
layout(location = 0) out vec2 local;
layout(location = 1) out float fade;
layout(location = 2) out float viewDepth;
layout(location = 3) out float age;

const vec2 corners[6] = vec2[](vec2(-1, 0), vec2(1, 0), vec2(1, 1), vec2(-1, 0), vec2(1, 1), vec2(-1, 1));
const float rainBox = 32.0;
const float rainBoxHeight = 32.0;

void hide() {
    gl_Position = vec4(-4.0, -4.0, 0.5, 1.0);
    fade = 0.0;
}

void emit(vec3 point) {
    vec4 clip = frame.viewProjection * vec4(point, 1.0);
    gl_Position = clip;
    viewDepth = clip.w;
}

void rain(uint id, vec2 corner) {
    vec3 seed = vec3(random1(id * 3u), random1(id * 3u + 1u), random1(id * 3u + 2u));
    vec3 head;
    head.xz = mod(seed.xz * rainBox + frame.phase.xz + rainBox * 0.5, rainBox) - rainBox * 0.5;
    head.y = mod(seed.y * rainBoxHeight + frame.phase.y + rainBoxHeight * 0.5, rainBoxHeight) - rainBoxHeight * 0.5;
    if (frame.camera.y + head.y < columnHeight(head.xz)) { hide(); return; }
    vec3 velocity = frame.motion.xyz;
    vec3 direction = normalize(velocity);
    float streak = frame.motion.w * mix(0.75, 1.25, random1(id * 7u + 5u));
    vec3 tail = head - direction * streak;
    float distance = max(length(head), 0.05);

    float width = max(0.011, distance * 0.0016);
    vec3 side = normalize(cross(direction, head));
    local = corner;
    fade = (1.0 - smoothstep(rainBox * 0.35, rainBox * 0.5, length(head.xz))) * smoothstep(0.3, 1.2, distance);
    age = 0.0;
    emit(mix(head, tail, corner.y) + side * corner.x * width);
}

void splash(uint id, vec2 corner) {
    float life = frame.phase.w;
    float clock = frame.camera.w / life + random1(id * 11u + 3u);
    uint round = uint(floor(clock));
    age = fract(clock);
    uint key = scramble(id * 0x9E3779B9u + round * 0x85EBCA6Bu);
    vec2 offset = (vec2(random1(key), random1(key + 1u)) * 2.0 - 1.0) * 14.0;

    vec2 xz = floor(frame.camera.xz + offset) + vec2(random1(key + 2u), random1(key + 3u)) - frame.camera.xz;
    float top = columnHeight(xz);
    float rise = top - frame.camera.y;
    if (top <= unknownHeight + 1.0 || rise < -14.0 || rise > 8.0) { hide(); return; }
    vec3 base = vec3(xz.x, rise + 0.01, xz.y);
    vec3 right = normalize(cross(vec3(0, 1, 0), base));
    float size = 0.07 + 0.09 * age;
    local = corner;
    fade = 1.0 - smoothstep(9.0, 14.0, length(base.xz));
    emit(base + right * corner.x * size + vec3(0, corner.y * size * 0.9, 0));
}





void bolt(uint id, vec2 corner) {
    vec4 a = frame.items[id * 3u], b = frame.items[id * 3u + 1u], c = frame.items[id * 3u + 2u];
    vec3 along = b.xyz - a.xyz;
    vec3 middle = mix(a.xyz, b.xyz, corner.y);
    float halo = max(a.w * 6.0, length(middle) * 0.006);
    vec3 side = normalize(cross(along, middle));
    vec3 direction = normalize(along);

    vec3 point = middle + side * corner.x * halo + direction * halo * (corner.y * 2.0 - 1.0) * 0.5;
    local = corner;
    fade = b.w;
    age = a.w / halo;
    emit(point);
    viewDepth = gl_Position.w / max(c.x, 1e-4);
}



void snowflake(uint id, vec2 corner) {
    vec3 seed = vec3(random1(id * 5u), random1(id * 5u + 1u), random1(id * 5u + 2u));
    float wander = random1(id * 5u + 3u), grain = random1(id * 5u + 4u);
    vec3 centre;
    centre.xz = mod(seed.xz * rainBox + frame.phase.xz + rainBox * 0.5, rainBox) - rainBox * 0.5;
    centre.y = mod(seed.y * rainBoxHeight + frame.phase.y + rainBoxHeight * 0.5, rainBoxHeight) - rainBoxHeight * 0.5;
    float time = frame.camera.w;
    float sway = 0.35 / (1.0 + length(frame.motion.xz) * 0.25);
    centre.x += sin(time * (0.7 + wander) * 1.9 + wander * 6.283) * sway;
    centre.z += cos(time * (0.6 + grain) * 1.6 + grain * 6.283) * sway;
    if (frame.camera.y + centre.y < columnHeight(centre.xz)) { hide(); return; }
    float distance = max(length(centre), 0.05);
    float size = max(mix(0.022, 0.055, grain), distance * 0.0012);
    vec3 right = normalize(cross(centre, vec3(0, 1, 0)));
    vec3 up = normalize(cross(right, centre));
    local = corner;
    fade = (1.0 - smoothstep(rainBox * 0.35, rainBox * 0.5, length(centre.xz))) * smoothstep(0.2, 0.9, distance);
    age = 0.0;
    emit(centre + right * corner.x * size + up * (corner.y * 2.0 - 1.0) * size);
}

void main() {
    uint id = uint(gl_InstanceIndex);
    if (draw.mode.x == 3) {

        vec2 uv = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
        gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);
        local = uv;
        fade = 1.0;
        viewDepth = 0.0;
        age = 0.0;
        return;
    }
    vec2 corner = corners[gl_VertexIndex % 6];
    if (draw.mode.x == 0) rain(id, corner);
    else if (draw.mode.x == 1) splash(id, corner);
    else if (draw.mode.x == 4) snowflake(id, corner);
    else bolt(id, corner);
}
