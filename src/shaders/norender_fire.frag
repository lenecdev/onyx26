#version 450 core
layout(location=0) out vec4 fColor;
layout(location=0) in struct {vec4 Color;vec2 UV;} In;
vec3 hsv(vec3 c) {
    vec3 p=abs(fract(c.xxx+vec3(0,2.0/3.0,1.0/3.0))*6.0-3.0);
    return c.z*mix(vec3(1),clamp(p-1.0,0.0,1.0),c.y);
}
vec3 paletteBase(vec3 c) {
    float hi=max(c.r,max(c.g,c.b)),lo=min(c.r,min(c.g,c.b)),d=hi-lo,h=0;
    if(d>.0001) {
        if(hi==c.r)h=(c.g-c.b)/d;
        else if(hi==c.g)h=2.0+(c.b-c.r)/d;
        else h=4.0+(c.r-c.g)/d;
        h=fract(h/6.0);
    }
    return vec3(h,hi>.0001?d/hi:0,max(hi,.2));
}


float hash(float x) {return fract(sin(x*127.1)*43758.5453);}
float noise(vec2 p) {
    vec2 i=floor(p),f=fract(p);f=f*f*f*(f*(f*6.0-15.0)+10.0);
    float n=i.x+i.y*157.0;
    return mix(mix(hash(n),hash(n+1.0),f.x),mix(hash(n+157.0),hash(n+158.0),f.x),f.y);
}
float crown(float x,float time) {
    float tall=noise(vec2(x*5.0,time*.24));
    return .17+.35*noise(vec2(x*15.0,time*.65))
              +.29*tall+.055*sin(x*61.0-time*1.4);
}
void main() {
    float time=floor(In.UV.x*.5)/60.0;
    float x=fract(In.UV.x*.5)*2.0,y=clamp(In.UV.y,0.0,1.0);

    float drift=.024*sin(time*.8+x*17.0-y*3.0)*y*y
               +.008*sin(x*29.0-time*1.1)*y;
    float u=x+drift;

    float crest=crown(u,time)*.40
        +(crown(u-.009,time)+crown(u+.009,time))*.24
        +(crown(u-.018,time)+crown(u+.018,time))*.06;
    float edge=crest-y;
    float body=smoothstep(-.075,.105,edge);
    float inner=smoothstep(.07,.38,edge);
    float halo=exp(-max(-edge,0.0)*16.0)*(1.0-body);
    float bottom=1.0-smoothstep(0.0,.72,y);
    float heat=clamp(inner*.25+bottom*.75,0.0,1.0);
    heat=heat*heat*heat*(heat*(heat*6.0-15.0)+10.0);
    vec3 base=paletteBase(In.Color.rgb);

    vec3 color=hsv(vec3(base.x-.025+.065*heat,
                       base.y*(1.0-.27*heat),mix(max(.58,base.z),.98,heat)));
    float alpha=body*mix(.12,.60,bottom)+halo*.055;
    alpha*=1.0-smoothstep(.84,1.0,y);

    float dither=(fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5)/255.0;
    color=clamp(color+dither,0.0,1.0);
    alpha=clamp(alpha+dither*smoothstep(0.0,.03,alpha),0.0,1.0);
    fColor=vec4(color,alpha*In.Color.a);
}
