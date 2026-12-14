#ifndef CG_SHADOW_TRANSFORMS_GLSL
#define CG_SHADOW_TRANSFORMS_GLSL
#include "light_sources.glsl"
// Right-handed LookAt; alternate up vector also supports a vertical sun/spotlight.
mat4 lightLookAt(vec3 eye, vec3 direction) {
    mat3 basis=createLightBasis(normalizeLightDirection(direction));
    mat3 viewRotation=transpose(basis);
    mat4 view=mat4(viewRotation);
    view[3]=vec4(-viewRotation*eye,1);
    return view;
}
mat4 calculateSunShadowMatrix() {
    float nearPlane=0.1, farPlane=scene.shadowParameters.z;
    mat4 projection=mat4(0);
    vec3 direction=normalizeLightDirection(scene.direction.xyz);
    vec3 eye=scene.shadowCenter.xyz-direction*scene.shadowParameters.y;
    float area=scene.shadowParameters.x;
    projection[0][0]=2/area;
    projection[1][1]=-2/area;
    projection[2][2]=1/(nearPlane-farPlane);
    projection[3][2]=nearPlane/(nearPlane-farPlane);
    projection[3][3]=1;
    return projection*lightLookAt(eye,direction);
}
mat4 calculateSpotlightShadowMatrix() {
    float nearPlane=0.1, farPlane=scene.shadowParameters.z;
    mat4 projection=mat4(0);
    SpotLight light=spots.lights[0];

    float cotangent=1/tan(radians(max(light.angles.y,0.5)));
    projection[0][0]=cotangent;
    projection[1][1]=-cotangent;
    projection[2][2]=farPlane/(nearPlane-farPlane);
    projection[3][2]=nearPlane*farPlane/(nearPlane-farPlane);
    projection[2][3]=-1;
    return projection*lightLookAt(light.position.xyz,calculateSpotlightDirection(light));
}
#endif
