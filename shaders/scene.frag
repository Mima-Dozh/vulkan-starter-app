#version 450

layout(location=0) in vec3 color;
layout(location=1) in vec3 worldPosition;
layout(location=2) in vec3 worldNormal;
layout(location=0) out vec4 outColor;

layout(set=0,binding=0,std140) uniform SceneUniform {
    mat4 viewProjection;
    vec4 camera, viewDirection, ambient, direction, directionalColor;
    uvec4 counts;
} scene;

layout(set=1,binding=0,std140) uniform ObjectUniform {
    mat4 model;
    vec4 tint, specular, options;
} object;

struct PointLight { vec4 position, color; };
struct SpotLight { vec4 position, color, direction, angles; };
layout(set=0,binding=1,std430) readonly buffer PointLights { PointLight lights[]; } points;
layout(set=0,binding=2,std430) readonly buffer SpotLights { SpotLight lights[]; } spots;

vec3 safeNormalize(vec3 v) { return v*inversesqrt(max(dot(v,v),1e-12)); }
vec3 blinnPhong(vec3 N, vec3 V, vec3 L, vec3 radiance) {
    float diffuse=max(dot(N,L),0);
    float specular=diffuse>0 ? pow(max(dot(N,safeNormalize(L+V)),0),object.specular.w) : 0;
    return (color*diffuse+object.specular.rgb*specular)*radiance;
}

void main() {
    if(object.options.y>0.5) { outColor=vec4(color,1); return; }
    vec3 N=safeNormalize(worldNormal), V=scene.camera.w>0.5 ? -scene.viewDirection.xyz : safeNormalize(scene.camera.xyz-worldPosition);
    vec3 result=color*scene.ambient.rgb*scene.ambient.w;
    result+=blinnPhong(N,V,-scene.direction.xyz,scene.directionalColor.rgb*scene.directionalColor.w);
    for(uint i=0;i<scene.counts.x;++i) {
        vec3 delta=points.lights[i].position.xyz-worldPosition;
        float distanceSquared=max(dot(delta,delta),0.01); // singularity clamp within 0.1 units
        result+=blinnPhong(N,V,safeNormalize(delta),points.lights[i].color.rgb*points.lights[i].color.w/distanceSquared);
    }
    for(uint i=0;i<scene.counts.y;++i) {
        SpotLight light=spots.lights[i];
        vec3 delta=light.position.xyz-worldPosition, L=safeNormalize(delta);
        float theta=dot(-L,light.direction.xyz);
        float cone=light.angles.x==light.angles.y ? step(light.angles.y,theta)
                  : smoothstep(light.angles.y,light.angles.x,theta);
        result+=blinnPhong(N,V,L,light.color.rgb*light.color.w*cone/max(dot(delta,delta),0.01));
    }
    outColor=vec4(result,1);
}
