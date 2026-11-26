#version 450 core
layout(location=0) out vec4 fColor;
layout(location=0) in struct {vec4 Color;vec2 UV;} In;
void main() {

    float packed=floor(In.UV.x*.5)*2.0;
    float aspect=max(packed/128.0,.25);
    vec2 uv=vec2(In.UV.x-packed,In.UV.y);
    vec2 edge=min(uv,1.0-uv)*vec2(aspect,1.0);
    float pulse=In.Color.a;
    float width=.022+.038*pulse;
    vec2 halo=exp(-pow(edge/max(width,.001),vec2(1.45)));
    float glow=1.0-(1.0-halo.x)*(1.0-halo.y);

    float alpha=.38*pulse*glow*smoothstep(.001,.014,glow);
    vec3 tint=mix(In.Color.rgb,vec3(1.0),.055*glow*pulse);
    fColor=vec4(tint,alpha);
}
