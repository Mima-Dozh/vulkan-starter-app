#version 450

layout(location=0) in vec3 position;
layout(location=1) in vec3 vertexColor;
layout(location=2) in vec3 normal;

layout(set=0,binding=0,std140) uniform SceneUniform {
    mat4 viewProjection;
    vec4 camera, viewDirection, ambient, direction, directionalColor;
    uvec4 counts;
} scene;

layout(set=1,binding=0,std140) uniform ObjectUniform {
    mat4 model;
    vec4 tint, specular, options;
} object;

layout(location=0) out vec3 color;
layout(location=1) out vec3 worldPosition;
layout(location=2) out vec3 worldNormal;

void main() {
    vec4 world=object.model*vec4(position,1);
    worldPosition=world.xyz;
    worldNormal=transpose(inverse(mat3(object.model)))*normal;
    gl_Position=scene.viewProjection*world;
    color=object.tint.rgb*mix(vec3(1),vertexColor,object.options.x);
}
