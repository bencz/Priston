
layout(std140) uniform BonePalette
{
    mat4 uBones[128];
};
struct ActorBoneLighting
{
    vec4 endpointNormal;
    vec4 legacyNormal;
};
layout(std140) uniform ActorLighting
{
    ActorBoneLighting uBoneLighting[128];
};
