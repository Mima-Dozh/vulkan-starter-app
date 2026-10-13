#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec3 vertexColor;
layout(set=0,binding=0,std140) uniform ObjectUniform {
    mat4 mvp;
    vec4 tint;
    vec4 options;
} object;
layout(location=0) out vec3 color;
void main() {
    gl_Position=object.mvp*vec4(position,1.0);
    color=object.tint.rgb*mix(vec3(1.0),vertexColor,object.options.x);
}
