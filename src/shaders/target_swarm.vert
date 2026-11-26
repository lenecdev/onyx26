#version 450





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
layout(location = 0) out vec2 pos;
void main() {

    vec2 corner = vec2(gl_VertexIndex & 1, (gl_VertexIndex >> 1) & 1);
    pos = mix(blob.quad.xy, blob.quad.zw, corner);


    gl_Position = vec4(pos * blob.inverse_display * 2.0 - 1.0, 0.0, 1.0);
}
