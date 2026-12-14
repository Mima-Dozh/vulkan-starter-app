#ifndef CG_TRANSFORMS_GLSL
#define CG_TRANSFORMS_GLSL

vec3 normalizeLightDirection(vec3 direction) {
    return dot(direction,direction)>1e-10 ? normalize(direction) : vec3(0,-1,0);
}
mat3 createRotationMatrix(vec3 anglesDegrees) {
    vec3 angles=radians(anglesDegrees), sine=sin(angles), cosine=cos(angles);
    mat3 rotationX=mat3(1,0,0, 0,cosine.x,sine.x, 0,-sine.x,cosine.x);
    mat3 rotationY=mat3(cosine.y,0,-sine.y, 0,1,0, sine.y,0,cosine.y);
    mat3 rotationZ=mat3(cosine.z,sine.z,0, -sine.z,cosine.z,0, 0,0,1);
    return rotationZ*rotationY*rotationX;
}
mat3 createSlopeMatrix(vec3 anglesDegrees) {
    mat3 slopeX=mat3(1), slopeY=mat3(1), slopeZ=mat3(1);
    vec3 angles=radians(anglesDegrees);
    if(anglesDegrees.x!=90) { slopeX[1][0]=cos(angles.x); slopeX[1][1]=sin(angles.x); }
    if(anglesDegrees.y!=90) { slopeY[2][1]=cos(angles.y); slopeY[2][2]=sin(angles.y); }
    if(anglesDegrees.z!=90) { slopeZ[0][2]=cos(angles.z); slopeZ[0][0]=sin(angles.z); }
    return slopeZ*slopeY*slopeX;
}
vec3 calculateAnimationOffset(float phase) {
    float animationTime=scene.clipAnimation.y+phase;
    float radius=scene.animationParameters.x, height=scene.animationParameters.y;
    float frequency=scene.animationParameters.z;
    return vec3(radius*(sin(animationTime)-sin(phase)),
                height*(sin(frequency*animationTime)-sin(frequency*phase)),
                0.5*radius*(sin(2*animationTime)-sin(2*phase)));
}
mat4 calculateModelMatrix() {
    bool animated=object.options.w>0.5;
    vec3 rotation=object.rotation.xyz+vec3(animated?scene.clipAnimation.z:0);
    mat3 scaleMatrix=mat3(object.scale.x,0,0, 0,object.scale.y,0, 0,0,object.scale.z);
    mat4 model=mat4(createRotationMatrix(rotation)*createSlopeMatrix(object.slope.xyz)*scaleMatrix);
    model[3]=vec4(object.positionPhase.xyz+(animated?calculateAnimationOffset(object.positionPhase.w):vec3(0)),1);
    return model;
}
vec3 calculateCameraPosition() {
    vec2 orbit=radians(scene.cameraAnglesProjection.xy);
    return scene.cameraTargetDistance.xyz+scene.cameraTargetDistance.w*
        vec3(cos(orbit.y)*sin(orbit.x),sin(orbit.y),cos(orbit.y)*cos(orbit.x));
}
mat4 calculateViewMatrix(vec3 cameraPosition) {
    vec3 forward=normalize(scene.cameraTargetDistance.xyz-cameraPosition);
    vec3 right=normalize(cross(forward,vec3(0,1,0))), up=cross(right,forward);
    mat4 view=mat4(vec4(right.x,up.x,-forward.x,0),vec4(right.y,up.y,-forward.y,0),
                   vec4(right.z,up.z,-forward.z,0),vec4(-dot(right,cameraPosition),-dot(up,cameraPosition),dot(forward,cameraPosition),1));
    return mat4(createRotationMatrix(vec3(0,0,-scene.cameraAnglesProjection.z)))*view;
}
mat4 calculateProjectionMatrix() {
    float aspect=scene.projectionParameters.z, nearPlane=scene.projectionParameters.w, farPlane=scene.clipAnimation.x;
    mat4 projection=mat4(0);
    if(scene.cameraAnglesProjection.w<0.5) {
        float cotangent=1/tan(radians(scene.projectionParameters.x)/2);
        projection[0][0]=cotangent/aspect; projection[1][1]=-cotangent;
        projection[2][2]=farPlane/(nearPlane-farPlane); projection[3][2]=nearPlane*farPlane/(nearPlane-farPlane);
        projection[2][3]=-1;
    } else {
        float height=scene.projectionParameters.y;
        projection[0][0]=2/(height*aspect); projection[1][1]=-2/height;
        projection[2][2]=1/(nearPlane-farPlane); projection[3][2]=nearPlane/(nearPlane-farPlane);
        projection[3][3]=1;
    }
    return projection;
}
#endif
