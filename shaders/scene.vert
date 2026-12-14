#version 450
#extension GL_GOOGLE_include_directive : require
layout(location=0) in vec3 position;
layout(location=1) in vec3 vertexColor;
layout(location=2) in vec3 normal;
layout(location=3) in vec2 vertexTexCoords;
#include "uniforms.glsl"
#include "light_sources.glsl"
layout(location=0) out vec3 color;
layout(location=1) out vec3 worldPosition;
layout(location=2) out vec3 worldNormal;
layout(location=3) out vec2 textureCoordinates;
layout(location=4) flat out vec3 cameraWorldPosition;
layout(location=5) flat out vec3 cameraViewDirection;
void main() {
    textureCoordinates=vertexTexCoords;
    int drawKind=int(object.options.z);
    color=object.tint.rgb*mix(vec3(1),vertexColor,object.options.x);
    worldNormal=normal;
    if(drawKind==DRAW_POINT_MARKER) {
        PointLight light=points.lights[gl_InstanceIndex];
        worldPosition=light.position.xyz+position*0.18;
        color=light.color.rgb;
    } else if(drawKind==DRAW_SPOT_MARKER) {
        SpotLight light=spots.lights[gl_InstanceIndex];
        mat3 orientation=createRotationMatrix(light.rotation.xyz)*createLightBasis(normalizeLightDirection(light.direction.xyz));
        worldPosition=light.position.xyz+orientation*position*0.18;
        color=light.color.rgb;
    } else if(drawKind==DRAW_SPOT_CONE) {
        worldPosition=calculateConeVertex(spots.lights[gl_InstanceIndex],gl_VertexIndex);
        color=vec3(1);
    } else {
        mat4 model=calculateModelMatrix();
        worldPosition=(model*vec4(position,1)).xyz;
        worldNormal=transpose(inverse(mat3(model)))*normal;
    }
    cameraWorldPosition=calculateCameraPosition();
    cameraViewDirection=normalize(scene.cameraTargetDistance.xyz-cameraWorldPosition);
    gl_Position=calculateProjectionMatrix()*calculateViewMatrix(cameraWorldPosition)*vec4(worldPosition,1);
}
