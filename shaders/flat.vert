#version 450 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 color;
layout(location=2) in vec2 coord;
layout(location=3) in uvec3 rangeInfo;
layout(location=4) in vec3 vertexNormal;
layout(location=5) in vec2 material;
layout(location=0) out vec3 tint;
layout(location=1) out vec2 uv;
layout(location=2) flat out uvec3 info;
layout(location=3) out vec3 world;
layout(location=4) out vec3 normal;
layout(location=5) flat out vec2 surface;
#ifdef VULKAN
layout(location=6) in mat4 model;
layout(location=10) in vec3 instanceTint;
layout(location=11) in uvec3 instanceTexture;
layout(location=12) in vec2 instanceMaterial;
layout(location=13) in vec4 uvTransform;
layout(location=14) in vec4 instanceGlow;
layout(location=15) in vec4 instanceOptions;
layout(location=6) flat out vec4 glow;
layout(location=7) flat out vec4 options;
layout(push_constant) uniform View { mat4 vp; };
#else
layout(location=0) uniform mat4 vp;
#endif
void main(){
    tint=color;
    uv=coord;
    info=rangeInfo;
    world=position;
    normal=vertexNormal;
    surface=material;
#ifdef VULKAN
    glow=instanceGlow;
    options=instanceOptions;
    uv=coord*uvTransform.xy+uvTransform.zw;
    if(instanceMaterial.x > -9.0){
        world=(model*vec4(position,1)).xyz;
        mat3 basis=mat3(model);
        if(abs(determinant(basis))>1.e-20)
            normal=normalize(transpose(inverse(basis))*vertexNormal);
        tint=instanceTint;
        info=instanceTexture;
        surface=instanceMaterial;
    }
#endif
    gl_Position=surface.x < -2.5 ? vec4(position.xy,-1.0,1.0) :
                surface.x < -1.5 ? vec4(coord,0.9999998,1.0) : vp*vec4(world,1.0);
#ifdef VULKAN
    gl_Position.y=-gl_Position.y;
    gl_Position.z=(gl_Position.z+gl_Position.w)*0.5;
#endif
}
