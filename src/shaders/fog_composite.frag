#version 450


layout(set = 0, binding = 0) uniform sampler2D blurred;
layout(set = 1, binding = 0) uniform sampler2D sceneDepth;
layout(push_constant) uniform Fog {
    vec4 tint;
    vec2 depthLine;
    vec2 band;
    float visibility;
} fog;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;
void main() {




    float depth = texture(sceneDepth, uv).r;
    float range = fog.depthLine.x / (depth + fog.depthLine.y);
    float amount = smoothstep(fog.band.x, fog.band.y, range) * fog.visibility;





    if (amount <= 0.0) discard;



    color = vec4(mix(texture(blurred, uv).rgb, fog.tint.rgb, fog.tint.a), amount);
}
