#ifndef CG_LIGHTING_GLSL
#define CG_LIGHTING_GLSL

#include "light_sources.glsl"
#include "shadows.glsl"

vec3 normalizeSafely(vec3 vector) { return vector*inversesqrt(max(dot(vector,vector),1e-12)); }
vec3 calculateBlinnPhong(MaterialSample material, vec3 surfaceNormal, vec3 directionToCamera, vec3 directionToLight, vec3 radiance) {
    float diffuse=max(dot(surfaceNormal,directionToLight),0);
    float specular=diffuse>0 ? pow(max(dot(surfaceNormal,normalizeSafely(directionToLight+directionToCamera)),0),object.specular.w) : 0;
    return (material.albedo*diffuse+material.specularColor*specular)*radiance;
}

vec3 calculatePointLight(PointLight light, MaterialSample material, vec3 surfaceNormal, vec3 directionToCamera) {
    vec3 offsetToLight=light.position.xyz-worldPosition;
    float distanceSquared=max(dot(offsetToLight,offsetToLight),0.01); // singularity clamp within 0.1 units
    return calculateBlinnPhong(material,surfaceNormal,directionToCamera,normalizeSafely(offsetToLight),light.color.rgb*light.color.w/distanceSquared);
}

vec3 calculateSpotLight(SpotLight light, MaterialSample material, vec3 surfaceNormal, vec3 directionToCamera) {
    vec3 offsetToLight=light.position.xyz-worldPosition;
    vec3 directionToLight=normalizeSafely(offsetToLight);
    float coneAngleCosine=dot(-directionToLight,calculateSpotlightDirection(light));
    vec2 coneCosines=cos(radians(light.angles.xy));
    float coneAttenuation=light.angles.x==light.angles.y ? step(coneCosines.y,coneAngleCosine)
              : smoothstep(coneCosines.y,coneCosines.x,coneAngleCosine);
    return calculateBlinnPhong(material,surfaceNormal,directionToCamera,directionToLight,light.color.rgb*light.color.w*coneAttenuation/max(dot(offsetToLight,offsetToLight),0.01));
}

vec3 calculateLighting(MaterialSample material) {
    vec3 surfaceNormal=normalizeSafely(worldNormal);
    vec3 directionToCamera=scene.cameraAnglesProjection.w>0.5 ? -cameraViewDirection : normalizeSafely(cameraWorldPosition-worldPosition);
    vec3 result=material.albedo*scene.ambient.rgb*scene.ambient.w;
    result+=sunVisibility()*calculateBlinnPhong(material,surfaceNormal,directionToCamera,-normalizeLightDirection(scene.direction.xyz),scene.directionalColor.rgb*scene.directionalColor.w);
    for(uint i=0;i<scene.counts.x;++i)
        result+=calculatePointLight(points.lights[i],material,surfaceNormal,directionToCamera);
    for(uint i=0;i<scene.counts.y;++i)
        result+=spotlightVisibility(i)*calculateSpotLight(spots.lights[i],material,surfaceNormal,directionToCamera);
    return result;
}

#endif // CG_LIGHTING_GLSL
