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
void main(){
    vec3 c=texture(scene,uv).rgb*exp2(outputParams.x);
    if(outputParams.y>0.)c=aces(c);
    result=vec4(encodeSRGB(c),1.);
}
