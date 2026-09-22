float PointShadowVisibility(int slot, vec3 offset, vec3 normal)
{
    vec3 a = abs(offset);
    int face;
    vec2 projected;
    vec2 projectedNormal;
    float depth;
    if(a.x >= a.y && a.x >= a.z)
    {
        face = offset.x >= 0.0 ? 0 : 1;
        projected = vec2(offset.x >= 0.0 ? -offset.z : offset.z, offset.y);
        projectedNormal = vec2(offset.x >= 0.0 ? -normal.z : normal.z, normal.y);
        depth = a.x;
    }
    else if(a.y >= a.z)
    {
        face = offset.y >= 0.0 ? 2 : 3;
        projected = vec2(offset.x, offset.y >= 0.0 ? -offset.z : offset.z);
        projectedNormal = vec2(normal.x, offset.y >= 0.0 ? -normal.z : normal.z);
        depth = a.y;
    }
    else
    {
        face = offset.z >= 0.0 ? 4 : 5;
        projected = vec2(offset.z >= 0.0 ? offset.x : -offset.x, offset.y);
        projectedNormal = vec2(offset.z >= 0.0 ? normal.x : -normal.x, normal.y);
        depth = a.z;
    }
    float nearPlane = uPointShadowParameters.z;
    float farPlane = uPointShadowPositionRange[slot].w;
    if(depth <= nearPlane || depth >= farPlane) return 1.0;
    float scale = farPlane / (farPlane - nearPlane);
    float reference = scale * (1.0 - nearPlane / depth) - 0.000002;
    // Correct the perspective receiver plane at each PCF texel. A fixed
    // slope-bias cap causes bands at grazing angles and erases close blockers.
    float planeDistance = dot(normal, offset);
    vec2 gradient = abs(planeDistance) > 0.00001
        ? -2.0 * scale * nearPlane / planeDistance * projectedNormal : vec2(0.0);
    vec2 uv = projected / depth * 0.5 + 0.5;
    int resolution = int(1.0 / uPointShadowParameters.y + 0.5);
    vec2 pixel = uv * float(resolution) - 0.5;
    ivec2 base = ivec2(floor(pixel));
    vec2 fraction = fract(pixel);
    ivec2 origin = ivec2(face % 3, face / 3) * resolution;
    float visibility = 0.0;
    for(int y = 0; y < 2; ++y)
    for(int x = 0; x < 2; ++x)
    {
        ivec2 cell = clamp(base + ivec2(x, y), ivec2(0), ivec2(resolution - 1));
        ivec2 texel = origin + cell;
        float receiverDepth = reference + dot(gradient, (vec2(cell) + 0.5) / float(resolution) - uv);
        float weight = (x != 0 ? fraction.x : 1.0 - fraction.x) * (y != 0 ? fraction.y : 1.0 - fraction.y);
        visibility += (receiverDepth <= texelFetch(uPointShadowAtlas, ivec3(texel, slot), 0).r ? 1.0 : 0.0) * weight;
    }
    return mix(1.0, visibility, uPointShadowStrength[slot / 4][slot % 4]);
}

vec4 EvaluateShadowedPointLights(vec3 relativePosition, vec3 shadingNormal)
{
    vec3 origin = vec3(uShadowReceiverOriginX, uShadowReceiverOriginY, uShadowReceiverOriginZ);
    // Effects use distance-only lighting. Keep derivatives in a draw-uniform
    // branch so only authored lamp incidence or atlas shadows require them.
    if(uPointShadowParameters.x <= 0.0 && uPointLightParameters.z <= 0.0)
        return EvaluatePointLights(relativePosition, origin);
    vec3 worldDx = dFdx(relativePosition), worldDy = dFdy(relativePosition);
    vec3 normal = cross(worldDx, worldDy);
    normal *= inversesqrt(max(dot(normal, normal), 0.00000001));
    vec3 surfaceNormal = SurfaceShadingNormal(worldDx, worldDy, shadingNormal);
    vec4 contribution = vec4(0.0);
    for(int i = 0; i < 8; ++i)
    {
        if(i >= int(uPointLightParameters.x + 0.5)) break;
        vec3 offset = relativePosition - (uPointLightPositionRange[i].xyz - origin);
        float attenuation = max(1.0 - dot(offset, offset) * uPointLightPositionRange[i].w, 0.0);
        if((uint(uPointLightParameters.z) & (1u << uint(i))) != 0u)
            attenuation *= clamp(dot(surfaceNormal, -offset) * inversesqrt(max(dot(offset, offset), 1e-12)), 0.0, 1.0);
        int slot = int(uPointLightShadowSlots[i / 4][i % 4]);
        float visibility = 1.0;
        if(attenuation > 0.0 && slot >= 0 && slot < int(uPointShadowParameters.x))
            visibility = PointShadowVisibility(slot, offset, normal);
        attenuation *= visibility;
        contribution += uPointLightColor[i] * attenuation;
    }
    return contribution;
}
