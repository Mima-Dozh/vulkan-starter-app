#ifndef CG_UNIFORMS_GLSL
#define CG_UNIFORMS_GLSL
layout(set=0,binding=0,std140) uniform SceneUniform {
    vec4 cameraTargetDistance; // xyz target, w orbit distance
    vec4 cameraAnglesProjection; // yaw, pitch, roll in degrees; w orthographic flag
    vec4 projectionParameters; // field of view, orthographic height, aspect, near plane
    vec4 clipAnimation; // far plane, animation time, accumulated rotation in degrees
    vec4 animationParameters; // radius, height, vertical frequency
    vec4 ambient, direction, directionalColor;
    uvec4 counts;
    vec4 shadowParameters, shadowCenter, shadowOptions;
} scene;
layout(set=1,binding=0,std140) uniform ObjectUniform {
    vec4 positionPhase; // xyz position, w animation phase
    vec4 rotation, scale, slope; // rotation and slope in degrees
    vec4 tint, specular;
    vec4 options; // vertex colors, unlit, draw kind, animated transform
} object;
const int DRAW_OBJECT=0;
const int DRAW_POINT_MARKER=1;
const int DRAW_SPOT_MARKER=2;
const int DRAW_SPOT_CONE=3;
#endif
