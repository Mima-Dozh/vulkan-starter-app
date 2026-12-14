#ifndef CG_LIGHT_SOURCES_GLSL
#define CG_LIGHT_SOURCES_GLSL
#include "transforms.glsl"
struct PointLight { vec4 position, color; };
struct SpotLight { vec4 position, color, direction, angles, rotation; };
layout(set=0,binding=1,std430) readonly buffer PointLights { PointLight lights[]; } points;
layout(set=0,binding=2,std430) readonly buffer SpotLights { SpotLight lights[]; } spots;
vec3 calculateSpotlightDirection(SpotLight light) {
    return normalizeLightDirection(createRotationMatrix(light.rotation.xyz)*normalizeLightDirection(light.direction.xyz));
}
mat3 createLightBasis(vec3 direction) {
    vec3 right=normalize(cross(direction,abs(direction.y)<0.9?vec3(0,1,0):vec3(1,0,0)));
    return mat3(right,cross(right,direction),-direction);
}
vec3 calculateConeVertex(SpotLight light,int vertexIndex) {
    vec3 direction=calculateSpotlightDirection(light);
    vec3 center=light.position.xyz+direction*1.4;
    if(vertexIndex<2)return vertexIndex==0?light.position.xyz:center;
    int ringIndex=(vertexIndex-2)/72, lineVertex=(vertexIndex-2)%72;
    int segmentIndex;
    if(lineVertex<64)segmentIndex=lineVertex/2+lineVertex%2;
    else {
        if(lineVertex%2==0)return light.position.xyz;
        segmentIndex=((lineVertex-64)/2)*8;
    }
    float angle=radians(float(segmentIndex)*360/32);
    float radius=1.4*tan(radians(light.angles[ringIndex]));
    mat3 basis=createLightBasis(direction);
    return center+radius*(basis[0]*cos(angle)+basis[1]*sin(angle));
}
#endif
