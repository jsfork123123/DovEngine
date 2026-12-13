#version 450 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 color;
layout(location=2) in vec2 coord;
layout(location=3) in uvec3 rangeInfo;
layout(location=4) in vec3 faceNormal;
layout(location=5) in vec2 material;
layout(location=0) out vec3 tint;
layout(location=1) out vec2 uv;
layout(location=2) flat out uvec3 info;
layout(location=3) out vec3 world;
layout(location=4) flat out vec3 normal;
layout(location=5) flat out vec2 surface;
#ifdef VULKAN
layout(push_constant) uniform View { mat4 vp; };
#else
layout(location=0) uniform mat4 vp;
#endif
void main(){
    gl_Position = material.x < -1.5 ? vec4(coord,0.9999998,1.0) : vp*vec4(position,1.0);
#ifdef VULKAN
    gl_Position.y=-gl_Position.y;
    gl_Position.z=(gl_Position.z+gl_Position.w)*0.5;
#endif
    tint=color;
    uv=coord;
    info=rangeInfo;
    world=position;
    normal=faceNormal;
    surface=material;
}
