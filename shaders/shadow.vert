#version 450
#extension GL_GOOGLE_include_directive : require
layout(location=0) in vec3 position;
#include "uniforms.glsl"
#include "shadow_transforms.glsl"
layout(push_constant) uniform ShadowPushConstants {
    layout(offset=16) uint mapIndex;
} shadow;
void main() {
    mat4 lightMatrix;
    if(shadow.mapIndex==0u) {
        lightMatrix=calculateSunShadowMatrix();
    } else {
        lightMatrix=calculateSpotlightShadowMatrix();
    }
    gl_Position=lightMatrix*calculateModelMatrix()*vec4(position,1);
}
