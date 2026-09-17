
out vec4 fragmentColor;
uniform sampler2D uTexture[8];
uniform sampler2DShadow uShadowMap[3];
centroid in vec4 vDiffuse;
centroid in vec3 vSpecular;
centroid in vec2 vTexCoord[8];
in vec2 vTexCoordCenter[8];
in float vFogAmount;
in vec3 vShadowReceiverPosition;
in vec4 vLightPosition0;
in vec4 vLightPosition1;
in vec4 vLightPosition2;
