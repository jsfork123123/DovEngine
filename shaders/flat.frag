#version 450 core
layout(location=0) in vec3 tint;
layout(location=1) in vec2 uv;
layout(location=2) flat in uvec3 info;
layout(location=3) in vec3 world;
layout(location=4) in vec3 normal;
layout(location=5) flat in vec2 surface;
layout(location=0) out vec4 outColor;
layout(std430,binding=0) readonly buffer Atlas { uint pixels[]; };

#ifdef VULKAN
layout(constant_id=0) const bool linearTarget=false;
layout(set=1,binding=0) uniform sampler2D maps[7];
layout(location=6) flat in vec4 glow;
layout(location=7) flat in vec4 options;
vec3 encodeSRGB(vec3 c){
    return mix(12.92*c,1.055*pow(max(c,vec3(0)),vec3(1./2.4))-.055,greaterThan(c,vec3(.0031308)));
}
#endif
vec3 decodeSRGB(vec3 c){
    c=max(c,vec3(0));
    return mix(c/12.92,pow((c+.055)/1.055,vec3(2.4)),greaterThan(c,vec3(.04045)));
}
vec3 fetch3(uint i){
    return uintBitsToFloat(uvec3(pixels[i],pixels[i+1u],pixels[i+2u]));
}
float visibility(float nl){
    uint base=pixels[0];
    if(base==0u)return 1.0;
    int side=int(pixels[base]);
    vec3 p=vec3(dot(world,fetch3(base+1u)),dot(world,fetch3(base+4u)),
                dot(world,fetch3(base+7u)))+fetch3(base+10u);
    ivec2 c=ivec2(p.xy);
    if(any(lessThan(c,ivec2(1)))||any(greaterThanEqual(c,ivec2(side-1))))return 1.0;
    float sum=0.0;
    float bias=0.75+2.5*(1.0-nl);
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
        uint i=base+13u+uint((c.y+y)*side+c.x+x);
        sum+=step(uintBitsToFloat(pixels[i]),p.z+bias);
    }
    return sum/9.0;
}
vec3 unit(vec3 v){return v*inversesqrt(max(dot(v,v),1.e-12));}
// Cook-Torrance direct light, GGX normal distribution and Schlick approximations.
vec3 directBRDF(vec3 albedo,vec3 n,vec2 rm,vec3 v,vec3 l){
    vec3 h=unit(v+l);
    float nl=max(dot(n,l),0.0),nv=max(dot(n,v),0.001),nh=max(dot(n,h),0.0);
    float r=clamp(rm.x,0.08,1.0),metal=clamp(rm.y,0.0,1.0);
    float a2=r*r*r*r;
    float d=nh*nh*(a2-1.0)+1.0;
    float distribution=a2/(3.14159265*d*d);
    float k=(r+1.0)*(r+1.0)*0.125;
    float masking=nv/(nv*(1.0-k)+k)*nl/(nl*(1.0-k)+k);

    vec3 f0=mix(vec3(.04),albedo,metal);
    vec3 fresnel=f0+(1.0-f0)*pow(clamp(1.0-dot(v,h),0.0,1.0),5.0);
    vec3 spec=distribution*masking*fresnel/max(4.0*nl*nv,0.001);
    vec3 diffuse=(1.0-fresnel)*(1.0-metal)*albedo/3.14159265;
    return (diffuse+spec)*nl*3.1;
}
#ifdef VULKAN
layout(set=0,binding=1) uniform sampler2DArray shadowDepth;
vec4 fetch4(uint i){return vec4(fetch3(i),uintBitsToFloat(pixels[i+3u]));}
float shadowFactor(uint start,uint type,vec3 n,vec3 l){
    if(start==0u || (info.z&2u)==0u)return 1.;
    vec3 delta=world-fetch3(4u);
    float depth=dot(delta,fetch3(start+1u));
    if(depth>uintBitsToFloat(pixels[start+7u]))return 1.;
    uint slice=0u;
    if(type==0u){
        if(depth>uintBitsToFloat(pixels[start+24u]))slice=1u;
        if(depth>uintBitsToFloat(pixels[start+41u]))slice=2u;
    }else if(type==1u){
        vec3 a=abs(l);
        uint axis=a.x>=max(a.y,a.z)?0u:(a.y>=a.z?1u:2u);
        slice=2u*axis+(l[axis]>0.?1u:0u);
    }
    uint b=start+8u+17u*slice;
    mat4 vp=mat4(fetch4(b),fetch4(b+4u),fetch4(b+8u),fetch4(b+12u));
    vec4 clip=vp*vec4(world+n*uintBitsToFloat(pixels[start+5u]),1.);
    if(clip.w<=0.)return 1.;
    vec3 p=clip.xyz/clip.w*vec3(.5,-.5,.5)+.5;
    if(any(lessThan(p,vec3(0.)))||any(greaterThan(p,vec3(1.))))return 1.;
    float bias=uintBitsToFloat(pixels[start+4u])*(2.-max(0.,dot(n,l)));
    int radius=int(pixels[start+6u]);
    float sum=0.;
    vec2 stepUV=1./vec2(textureSize(shadowDepth,0).xy);
    for(int y=-radius;y<=radius;y++)for(int x=-radius;x<=radius;x++){
        float z=textureLod(shadowDepth,vec3(p.xy+vec2(x,y)*stepUV,float(pixels[start]+slice)),0.).r;
        sum+=step(p.z-bias,z);
    }
    return sum/float((radius*2+1)*(radius*2+1));
}
vec3 probe(vec3 dir,float lod){
    vec2 p=vec2(atan(dir.z,dir.x+1e-8)*.15915494+.5,acos(clamp(dir.y,-1.,1.))*.31830989);
    float h=.5/float(textureSize(maps[6],0).y);
    return textureLod(maps[6],vec2(p.x,clamp(p.y,h,1.-h)),lod).rgb;
}
#endif
vec3 shade(vec3 albedo,vec3 n,vec2 rm,float ao){
    vec3 v=unit(fetch3(4u)-world);
    if(dot(v,n)<0.0)n=-n;
    float metal=clamp(rm.y,0.,1.);
    vec3 f0=mix(vec3(.04),albedo,metal);
    vec3 indirect=fetch3(11u)*(albedo+metal*f0*.4444444);
#ifdef VULKAN
    float env=uintBitsToFloat(pixels[14]);
    if(env>0.){
        float levels=float(textureQueryLevels(maps[6])-1);
        vec3 fresnel=f0+(1.-f0)*pow(1.-clamp(dot(n,v),0.,1.),5.);
        indirect+=env*((1.-metal)*(1.-fresnel)*albedo*probe(n,max(0.,levels-2.))
                     +fresnel*probe(reflect(-v,n),clamp(rm.x,0.,1.)*levels));
    }
#endif
    vec3 radiance=indirect*ao;
    if(pixels[10]==0u)
        radiance+=directBRDF(albedo,n,rm,v,fetch3(1u))*fetch3(7u);
    for(uint i=0u;i<pixels[10];++i){
        uint b=15u+16u*i;
        uint type=pixels[b+7u];
        vec3 axis=fetch3(b+4u),l=axis;
        float falloff=1.;
        if(type!=0u){
            vec3 delta=fetch3(b)-world;
            float d2=dot(delta,delta),range=uintBitsToFloat(pixels[b+3u]);
            if(d2>=range*range)continue;
            l=unit(delta);
            float edge=1.-pow(d2/(range*range),2.);
            falloff=edge*edge/max(.01,d2);
            if(type==2u)falloff*=smoothstep(uintBitsToFloat(pixels[b+12u]),uintBitsToFloat(pixels[b+11u]),dot(axis,l));
        }
#ifdef VULKAN
        if(info.x==0xffffffffu)falloff*=shadowFactor(pixels[b+13u],type,n,l);
        else
#endif
        if(i==0u)falloff*=visibility(max(dot(n,l),0.));
        radiance+=directBRDF(albedo,n,rm,v,l)*fetch3(b+8u)*falloff;
    }
    return radiance;
}
// The sky is evaluated on view directions, independently of camera translation.
float hash21(vec2 p){
    vec3 n=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
    n+=dot(n,n.yzx+33.33);
    return fract((n.x+n.y)*n.z);
}
float noise2(vec2 uv){
    vec2 i=floor(uv), f=fract(uv);
    f=f*f*(3.-2.*f);
    return mix(mix(hash21(i), hash21(i+vec2(1,0)),f.x),
               mix(hash21(i+vec2(0,1)),hash21(i+1.),f.x), f.y);
}
float cloudField(vec2 p){
    mat2 roll=mat2(1.69,1.18,-1.18,1.69);
    float v=.55*noise2(p);p=roll*p+4.71;
    v+=.26*noise2(p);p=roll*p+2.06;
    v+=.13*noise2(p);p=roll*p+7.82;
    return v+.06*noise2(p);
}
float air(uint k){return uintBitsToFloat(pixels[15u+16u*pixels[10]+k]);}
vec3 fogColor(float day){
    return mix(vec3(.016,.029,.075),vec3(.59,.76,.96),day);
}
vec3 fogged(vec3 lit){
    float density=air(2u),heightDensity=air(4u);
    if(density<=0. && heightDensity<=0.)return lit;
    vec3 eye=fetch3(4u);
    float falloff=air(5u),base=air(3u);
    // Integral of exp(-k*y) along the view ray, including horizontal rays.
    float a=clamp((base-eye.y)*falloff,-14.,14.);
    float b=clamp((base-world.y)*falloff,-14.,14.);
    float mean=abs(a-b)<.001?exp(a):(exp(b)-exp(a))/(b-a);
    float optical=length(world-eye)*(density+heightDensity*mean);
    return mix(lit,fogColor(air(6u)),1.-exp(-optical));
}
vec3 skyColor(vec3 ray,float hour,float clouds){
    float angle=(hour-6.)*0.261799388;
    float height=sin(angle);
    float day=smoothstep(-.23,.38,height);
    float dusk=1.-smoothstep(.02,.43,abs(height));
    vec3 sun=normalize(vec3(-.72*cos(angle)-.35,height*.79,-1.));
    float glow=max(dot(ray,sun),0.);
    float y=clamp(ray.y,0.,1.);
    vec3 horizon=mix(vec3(.085,.132,.256),vec3(.83,.934,1.),day);
    vec3 top=mix(vec3(.017,.027,.090),vec3(.085,.392,.8),day);
    horizon=mix(horizon,vec3(1.,.51,.294),dusk*(.65+.35*glow));
    top=mix(top,vec3(.244,.2,.447),dusk*.82);
    vec3 sky=mix(horizon,top,1.-exp(-y*3.4));
    sky+=vec3(.92,.63,.3)*(.16+.27*dusk)*pow(glow,16.)*smoothstep(-.18,.05,height);
    // Approximate single Rayleigh and forward Mie scattering along an air mass.
    float mass=1./sqrt(y*y+.035);
    float haze=air(1u);
    vec3 beta=vec3(.048,.108,.24);
    vec3 transmittance=exp(-(beta+vec3(.035)*haze)*mass);
    float rayleigh=.75*(1.+glow*glow);
    float g=.76;
    float mie=(1.-g*g)/pow(max(1.+g*g-2.*g*glow,.01),1.5);
    vec3 sunColor=exp(-beta*max(0.,1./max(height+.1,.085)-1.));
    sky=sky*transmittance+(1.-transmittance)*((.23+.6*day)*rayleigh+
        .067*mie*haze*sunColor*day);
    sky+=sunColor*3.*smoothstep(.99996,.999995,glow)*smoothstep(-.04,.02,height);
    float night=1.-smoothstep(-.45,-.04,height);
    vec2 stars=ray.xz/(1.+max(0.,ray.y))*440.;
    float sparkle=hash21(floor(stars));
    sky+=night*vec3(.82,.89,1.)*smoothstep(.992,1.,sparkle)*(1.-smoothstep(.06,.38,length(fract(stars)-.5)))*smoothstep(.02,.2,y);
    vec3 moon=normalize(vec3(-.55*cos(angle)-.22,-.65*height,-1.));
    float m=max(dot(ray,moon),0.);
    sky+=night*vec3(.7,.82,1.)*(.23*pow(m,75.)+.88*smoothstep(.99925,.99952,m));
    sky+=night*.18*pow(m,430.)+night*.22*smoothstep(.99935,.99965,m)*noise2(ray.xy*150.);
    if(ray.y>0. && clouds>0.){
        vec2 p=ray.xz/(y+.10)*1.48+vec2(4.5,2.1)+air(0u)*vec2(1.,.37);
        float density=cloudField(p);
        float cut=.79-.56*clouds;
        float cover=smoothstep(cut-.08,cut+.07,density)*smoothstep(0.,.135,y)*smoothstep(0.,.16,clouds);
        float lit=smoothstep(cut,cut+.22,density+.07*y);
        vec3 cloud=mix(vec3(.66,.775,.91),vec3(1.,.994,.97),lit);
        cloud=mix(cloud,mix(vec3(.49,.324,.49),vec3(1.,.775,.56),lit),dusk);
        cloud=mix(cloud,vec3(.09,.127,.225)+lit*.075,night);
        sky=mix(sky,cloud,cover*.96);
    }
    vec3 ground=mix(vec3(.033,.06,.12),vec3(.29,.50,.70),day);
    ground=mix(ground,vec3(.26,.205,.384),dusk*.85);
    return mix(sky,ground,1.-exp(3.2*min(ray.y,0.)));
}
void main(){
    vec4 texel=vec4(1.0);
#ifdef VULKAN
    uint debugView=pixels[23u+16u*pixels[10]];
    if(debugView==3u && surface.x== -2.){
        float depth=textureLod(shadowDepth,vec3(uv*vec2(.5,-.5)+.5,0.),0.).r;
        outColor=vec4(vec3(depth),1.);
        return;
    }
    if(info.x==0xffffffffu){
        vec3 n=unit(normal);
        if((info.z&1u)==0u && !gl_FrontFacing)discard;
        texel=texture(maps[0],uv);
        if(texel.a<options.y)discard;
        if(info.y!=0u){
            vec3 px=dFdx(world),py=dFdy(world);
            vec2 ux=dFdx(uv),uy=dFdy(uv);
            float det=ux.x*uy.y-uy.x*ux.y;
            vec3 t=(px*uy.y-py*ux.y)*sign(det);
            vec3 b=(py*ux.x-px*uy.x)*sign(det);
            t=unit(t-n*dot(n,t));
            vec3 c=cross(n,t);
            if(abs(det)>1.e-12 && dot(t,t)>.5){
                vec3 tangent=texture(maps[1],uv).xyz*2.-1.;
                tangent.xy*=options.z;
                n=unit(mat3(t,c*sign(dot(c,b)),n)*tangent);
            }
        }
        vec3 base=decodeSRGB(tint)*texel.rgb;
        if(debugView==1u || debugView==2u){
            vec3 c=debugView==1u?encodeSRGB(base):n*.5+.5;
            outColor=vec4(linearTarget?decodeSRGB(c):c,1.);
            return;
        }
        vec2 rm=surface*vec2(texture(maps[3],uv).r,texture(maps[2],uv).r);
        vec3 lit=surface.x<0.?base:shade(base,n,rm,texture(maps[4],uv).r);
        lit+=decodeSRGB(glow.rgb)*glow.w*texture(maps[5],uv).rgb;
        if(surface.x>=0.)lit=fogged(lit);
        outColor=vec4(linearTarget?lit:encodeSRGB(lit),options.w>0.?texel.a*options.x:1.);
        return;
    }else
#endif
    if(info.y!=0u){
        uvec2 p=uvec2(clamp(uv,vec2(0),vec2(1))*vec2(info.yz-1u)+0.5);
        texel=unpackUnorm4x8(pixels[info.x+p.y*info.y+p.x]);
        if(surface.x < -2.5){if(surface.x < -3.5)texel.a*=surface.y;
            if(texel.a<.001)discard;
#ifdef VULKAN
            if(linearTarget)texel.rgb=decodeSRGB(texel.rgb);
#endif
            outColor=texel;return;}
        if(texel.a<0.5)discard;
    }
    vec3 rgb=tint*texel.rgb;
    if(surface.x>=0.0){
        vec3 linear=shade(decodeSRGB(tint)*decodeSRGB(texel.rgb),unit(normal),surface,1.);
#ifdef VULKAN
        if(linearTarget){outColor=vec4(linear,1.);return;}
        rgb=encodeSRGB(linear);
#else
        rgb=pow(max(linear,vec3(0)),vec3(1./2.2));
#endif
    }
    if(surface.x < -1.5){
#ifdef VULKAN
        float power=uintBitsToFloat(pixels[14]);
        if(power>0.){
            vec3 env=probe(unit(world),0.)*power;
            outColor=vec4(linearTarget?env:encodeSRGB(env),1.);
            return;
        }
#endif
        rgb=skyColor(unit(world),tint.x,tint.y);
    }
#ifdef VULKAN
    if(linearTarget){outColor=vec4(decodeSRGB(rgb),1.);return;}
#endif
    outColor=vec4(clamp(rgb,0.0,1.0),1.0);
}
