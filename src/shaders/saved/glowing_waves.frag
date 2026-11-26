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


void main() {
    float time=floor(In.UV.x*.5)/60.0;
    float phase=time*6.28318530718/64.0;
    float x=fract(In.UV.x*.5)*2.0,y=clamp(In.UV.y,0.0,1.0);
    float wave1=.38+.21*sin(x*18.84956-phase*9.0)
                     +.075*sin(x*31.41593+phase*5.0);
    float wave2=.46+.18*sin(x*18.84956+phase*7.0+1.2)
                      +.065*sin(x*25.13274-phase*4.0);
    float wave3=.26+.13*sin(x*12.56637-phase*6.0+2.1);
    float d1=y-wave1,d2=y-wave2,d3=y-wave3;
    float soft1=exp(-d1*d1/ .010);
    float soft2=exp(-d2*d2/ .018);
    float soft3=exp(-d3*d3/ .012);
    float ribbon1=exp(-d1*d1/ .0015);
    float ribbon2=exp(-d2*d2/ .0028);
    float baseGlow=exp(-y*5.5);
    vec3 base=paletteBase(In.Color.rgb);
    vec3 deep=hsv(vec3(base.x-.035,base.y,max(base.z,.65)));
    vec3 middle=hsv(vec3(base.x+.02,base.y*.8,.95));
    vec3 light=hsv(vec3(base.x+.05,base.y*.5,1.0));
    vec3 energy=deep*(soft2*.25+baseGlow*.20)
               +middle*(soft1*.30+soft3*.18)
               +light*(ribbon1*.30+ribbon2*.16);
    energy*=1.0-smoothstep(.84,1.0,y);
    fColor=vec4(energy,.9*In.Color.a);
}
