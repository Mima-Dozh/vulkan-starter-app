#ifndef CG_MATERIAL_GLSL
#define CG_MATERIAL_GLSL

layout(set=1,binding=1) uniform sampler2D albedoMap;
layout(set=1,binding=2) uniform sampler2D specularMap;
layout(set=1,binding=3) uniform sampler2D emissiveMap;
layout(push_constant) uniform TexturePushConstants {
    float time;
    float scale;
    uint animated;
    float padding;
} textureEffect;

struct MaterialSample {
    vec3 albedo;
    vec3 specularColor;
    vec3 emission;
};

void applyAnimatedTextureEffect(inout vec2 primaryTexCoords, out vec2 secondaryTexCoords,
                                out float textureBlendWeight, out vec3 colorModulation) {
    float animationTime=textureEffect.time;
    primaryTexCoords+=vec2(sin(primaryTexCoords.y+animationTime),cos(primaryTexCoords.x+animationTime));
    primaryTexCoords+=vec2(animationTime,-animationTime);
    secondaryTexCoords=textureCoordinates*textureEffect.scale+vec2(-animationTime,animationTime);
    textureBlendWeight=sin(animationTime);
    colorModulation=cos(vec3(1,1,1)+animationTime);
}

MaterialSample sampleMaterial() {
    vec2 primaryTexCoords=textureCoordinates*textureEffect.scale;
    vec2 secondaryTexCoords=primaryTexCoords;
    float textureBlendWeight=0.0;
    vec3 colorModulation=vec3(1);
    if(textureEffect.animated!=0u) {
        applyAnimatedTextureEffect(primaryTexCoords, secondaryTexCoords,
                                   textureBlendWeight, colorModulation);
    }

    MaterialSample material;
    material.albedo=color*mix(texture(albedoMap,primaryTexCoords).rgb,texture(albedoMap,secondaryTexCoords).rgb,textureBlendWeight)*colorModulation;
    material.specularColor=object.specular.rgb*mix(texture(specularMap,primaryTexCoords).rgb,texture(specularMap,secondaryTexCoords).rgb,textureBlendWeight);
    material.emission=mix(texture(emissiveMap,primaryTexCoords).rgb,texture(emissiveMap,secondaryTexCoords).rgb,textureBlendWeight)*colorModulation;
    return material;
}

#endif // CG_MATERIAL_GLSL
