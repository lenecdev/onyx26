


layout(std430, set = 2, binding = 0) readonly buffer Frame {
    mat4 viewProjection;
    mat4 inverseProjection;
    vec4 camera;
    vec4 screen;
    vec4 rain;
    vec4 motion;
    vec4 phase;
    vec4 depthLine;
    ivec4 field;
    vec4 sky;
    vec4 extra;
    vec4 counts;
    vec4 haze;
    vec4 fog;
    vec4 fogColor;
    float heights[96 * 96];


    vec4 items[];
} frame;

const float unknownHeight = -100000.0;



float linearDepth(float depth) {
    return frame.depthLine.y / (depth + frame.depthLine.x);
}


float columnSurface(vec2 relative) {
    ivec2 cell = ivec2(floor(frame.camera.xz + relative)) - ivec2(floor(frame.camera.xz)) - frame.field.xy;
    int size = min(frame.field.z, 96);
    if (frame.field.w == 0 || cell.x < 0 || cell.y < 0 || cell.x >= size || cell.y >= size)
        return unknownHeight;
    return frame.heights[cell.y * size + cell.x];
}

float columnHeight(vec2 relative) { return floor(columnSurface(relative)); }
bool fluidSurface(vec3 point) {
    float surface=columnSurface(point.xz);
    return fract(surface)>.125 && frame.camera.y+point.y<=floor(surface)+.15;
}

uint scramble(uint value) {
    value ^= value >> 16; value *= 0x7feb352du;
    value ^= value >> 15; value *= 0x846ca68bu;
    value ^= value >> 16;
    return value;
}
float random1(uint value) { return float(scramble(value) & 0xFFFFFFu) / 16777216.0; }
float random2(uvec2 value) { return random1(value.x * 0x9E3779B9u ^ scramble(value.y + 0x632BE5ABu)); }




float valueNoise(vec2 point, uint period) {
    vec2 cell = floor(point);
    vec2 f = point - cell;
    uvec2 base = uvec2(ivec2(cell) & ivec2(period - 1u));
    uvec2 next = (base + 1u) & uvec2(period - 1u);
    float a = random2(base), b = random2(uvec2(next.x, base.y));
    float c = random2(uvec2(base.x, next.y)), d = random2(next);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}
