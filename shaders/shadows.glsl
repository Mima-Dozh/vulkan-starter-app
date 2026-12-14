#ifndef CG_SHADOWS_GLSL
#define CG_SHADOWS_GLSL
#include "shadow_transforms.glsl"
layout(set=0,binding=3) uniform sampler2DShadow sunShadowMap;
layout(set=0,binding=4) uniform sampler2DShadow spotShadowMap;
float sampleShadow(sampler2DShadow shadowMap, mat4 lightMatrix) {
    vec4 clip=lightMatrix*vec4(worldPosition,1);
    if(clip.w<=0) return 1;
    vec3 projected=clip.xyz/clip.w;
    vec2 uv=projected.xy*0.5+0.5;
    if(projected.z<0 || projected.z>=1 || any(lessThan(uv,vec2(0))) || any(greaterThan(uv,vec2(1)))) return 1;
    if(scene.shadowParameters.w<0.5) return texture(shadowMap,vec3(uv,projected.z));
    vec2 texel=1.0/vec2(textureSize(shadowMap,0));
    float visibility=0;
    for(int y=-1;y<=1;++y)
        for(int x=-1;x<=1;++x)
            visibility+=texture(shadowMap,vec3(uv+vec2(x,y)*texel,projected.z));
    return visibility/9;
}
float sunVisibility() {
    if (scene.shadowOptions.x > 0.5) {
        return sampleShadow(sunShadowMap, calculateSunShadowMatrix());
    }
    return 1.0;
}
float spotlightVisibility(uint index) {
    if (index == 0u && scene.shadowOptions.y > 0.5) {
        return sampleShadow(spotShadowMap, calculateSpotlightShadowMatrix());
    }
    return 1.0;
}
#endif
