#version 450
#extension GL_GOOGLE_include_directive : require

layout(location=0) in vec3 color;
layout(location=1) in vec3 worldPosition;
layout(location=2) in vec3 worldNormal;
layout(location=3) in vec2 textureCoordinates;
layout(location=4) flat in vec3 cameraWorldPosition;
layout(location=5) flat in vec3 cameraViewDirection;
layout(location=0) out vec4 outColor;

#include "uniforms.glsl"
#include "material.glsl"
#include "lighting.glsl"

void main() {
    if(object.options.y>0.5) { outColor=vec4(color,1); return; }
    MaterialSample material=sampleMaterial();
    outColor=vec4(calculateLighting(material)+material.emission,1);
}
