#version 450
layout(location=0) in vec2 uv;
layout(location=0) out vec4 result;
layout(set=0,binding=0) uniform sampler2D scene;
layout(push_constant) uniform Settings {vec4 outputParams;};
vec3 aces(vec3 x){
    x=clamp(x,vec3(0.),vec3(10000.));
    return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.);
}
vec3 encodeSRGB(vec3 c){
    return mix(12.92*c,1.055*pow(max(c,vec3(0)),vec3(1./2.4))-.055,greaterThan(c,vec3(.0031308)));
}
float luma(vec3 x){return sqrt(max(0.,dot(x,vec3(.2126,.7152,.0722))));}
// FXAA edge search along the lower-contrast direction in perceptual luma.
vec3 fxaa(vec2 p){
    vec2 d=1./vec2(textureSize(scene,0));
    vec3 center=texture(scene,p).rgb;
    float m=luma(center);
    float nw=luma(texture(scene,p-d).rgb),ne=luma(texture(scene,p+vec2(d.x,-d.y)).rgb);
    float sw=luma(texture(scene,p+vec2(-d.x,d.y)).rgb),se=luma(texture(scene,p+d).rgb);
    float low=min(m,min(min(nw,ne),min(sw,se))),high=max(m,max(max(nw,ne),max(sw,se)));
    if(high-low<max(.0312,high*.125))return center;
    vec2 dir=vec2(sw+se-nw-ne,nw+sw-ne-se);
    float reduce=max((nw+ne+sw+se)/32.,1./128.);
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+reduce),vec2(-8),vec2(8))*d;
    vec3 a=.5*(textureLod(scene,p-dir/6.,0.).rgb+textureLod(scene,p+dir/6.,0.).rgb);
    vec3 b=.5*a+.25*(textureLod(scene,p-dir*.5,0.).rgb+textureLod(scene,p+dir*.5,0.).rgb);
    float value=luma(b);
    return value<low || value>high?a:b;
}
void main(){
    vec3 c=(outputParams.z>0.?fxaa(uv):texture(scene,uv).rgb)*exp2(outputParams.x);
    if(outputParams.y>0.)c=aces(c);
    result=vec4(encodeSRGB(c),1.);
}
