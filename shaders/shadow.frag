#version 450
layout(location=1) in vec2 uv;
layout(location=7) flat in vec4 options;
layout(set=1,binding=0) uniform sampler2D maps[7];
void main(){
    if(texture(maps[0],uv).a*options.x<options.y)discard;
}
