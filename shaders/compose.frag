#version 450
layout(location=0) in vec2 uv;
layout(location=0) out vec4 result;
layout(set=0,binding=0) uniform sampler2D scene;
#ifdef MS_DEPTH
layout(set=0,binding=1) uniform sampler2DMS depthImage;
#else
layout(set=0,binding=1) uniform sampler2D depthImage;
#endif
layout(set=0,binding=2,std140) uniform History{mat4 currentToPrevious;};
layout(push_constant) uniform Settings {
    vec4 outputParams,grade,effects,depthEffects,motion,projection;
};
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
float rawDepth(vec2 p){
    ivec2 size=textureSize(scene,0);
    return texelFetch(depthImage,clamp(ivec2(p*size),ivec2(0),size-1),0).r;
}
float distanceAt(float z){
    float n=projection.x,f=projection.y;
    return outputParams.w>0.?mix(n,f,z):n*f/max(f-z*(f-n),.00001);
}
vec3 viewPosition(vec2 p,float d){
    return vec3((p*2.-1.)*vec2(1,-1)*projection.zw*(outputParams.w>0.?1.:d),-d);
}
vec2 project(vec3 v){
    return .5+.5*vec2(1,-1)*v.xy/(projection.zw*(outputParams.w>0.?1.:-v.z));
}
vec3 reflection(vec3 v,vec3 n){
    vec3 dir=reflect(outputParams.w>0.?vec3(0,0,-1):normalize(v),n);
    float stride=max(.035,-v.z*.025);
    vec3 point=v+n*stride*.6;
    for(int i=1;i<=40;i++){
        point+=stride*dir;
        if(point.z>=-projection.x)break;
        vec2 st=project(point);
        if(any(lessThanEqual(st,vec2(0)))||any(greaterThanEqual(st,vec2(1))))break;
        float d=distanceAt(rawDepth(st));
        float gap=-point.z-d;
        if(gap>0. && gap<stride*2. && abs(d+v.z)>stride*.6){
            vec2 edges=min(st,1.-st);
            return textureLod(scene,st,0.).rgb*smoothstep(0.,.12,min(edges.x,edges.y))*(1.-float(i)/41.);
        }
        stride*=1.08;
    }
    return vec3(0.);
}
vec2 ring(int i){
    float angle=2.399963*float(i);
    return vec2(cos(angle),sin(angle))*sqrt(float(i+1)/16.);
}
float occlusion(vec3 v,vec3 n){
    float radius=depthEffects.y;
    vec2 scale=.5*radius/(projection.zw*(outputParams.w>0.?1.:-v.z));
    float total=0.;
    for(int i=0;i<16;i++){
        vec2 p=uv+ring(i)*scale;
        vec3 delta=viewPosition(p,distanceAt(rawDepth(p)))-v;
        float len=max(.00001,length(delta));
        total+=max(dot(n,delta)/len-.06,0.)*(1.-smoothstep(.0,radius,len));
    }
    return clamp(1.-total*depthEffects.x/8.,0.,1.);
}
void main(){
    vec2 px=1./vec2(textureSize(scene,0));
    vec3 c=outputParams.z>0.?fxaa(uv):texture(scene,uv).rgb;
    float z=rawDepth(uv),d=distanceAt(z);
    vec3 pos=viewPosition(uv,d);
    vec3 n=cross(dFdx(pos),dFdy(pos));
    n*=inversesqrt(max(dot(n,n),1.e-20));
    if(n.z<0.)n=-n;
    if(motion.x>0.){
        vec4 old=currentToPrevious*vec4((uv*2.-1.)*vec2(1,-1),z*2.-1.,1.);
        if(old.w>.0001){
            vec2 velocity=clamp((old.xy/old.w*vec2(.5,-.5)+.5-uv)*motion.x,vec2(-.1),vec2(.1));
            for(int i=1;i<8;i++)c+=textureLod(scene,uv+velocity*(float(i)/7.),0.).rgb;
            c/=8.;
        }
    }
    if(depthEffects.z>0.){
        float coc=depthEffects.z*clamp(abs(d-depthEffects.w)/max(d,.001),0.,1.);
        if(coc>.35){
            for(int i=0;i<16;i++)c+=textureLod(scene,uv+px*ring(i)*coc,0.).rgb;
            c/=17.;
        }
    }
    if(z<.999999 && depthEffects.x>0.)c*=occlusion(pos,n);
    if(z<.999999 && motion.y>0.)c+=motion.y*reflection(pos,n);
    if(effects.x>0.){
        vec3 bloom=vec3(0.);
        for(int i=0;i<16;i++){
            vec3 b=textureLod(scene,uv+px*ring(i)*9.,0.).rgb;
            bloom+=max(b-vec3(effects.y),vec3(0.))*(1.-float(i)/17.);
        }
        c+=effects.x*bloom/9.;
    }
    c*=exp2(outputParams.x);
    if(outputParams.y>0.)c=aces(c);
    c*=grade.rgb;
    c=mix(vec3(dot(c,vec3(.2126,.7152,.0722))),c,effects.z);
    c=(c-.18)*grade.w+.18;
    c*=1.-effects.w*smoothstep(.15,.72,length(uv-.5));
    result=vec4(encodeSRGB(c),1.);
}
