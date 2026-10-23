// Procedural cloud density (render/shared/Clouds.h), shared by the sky pass
// and the clouds' shadow on the ground. Positions in km: x and z horizontal
// (with the wind's and the camera's offset), y the altitude above the ground.
// The noise volume holds R Perlin-Worley and G, B, A Worley fBm.
const float kCloudBottom = 1.5;
const float kCloudThickness = 2.5;
const float kCloudNoiseTile = 12.0;
const float kCloudCoverageTile = 60.0;
const float kCloudExtinction = 40.0;
const float kWorldUnitsPerKilometre = 25000.0;
const float kCloudShadowExtent = 16.0;

float CloudRemap(float value, float low, float high, float newLow, float newHigh)
{
    return newLow + (value - low) * (newHigh - newLow) / max(high - low, 1e-5);
}

// Coverage at a horizontal position: the weather's share, varied by a broad
// pattern so clear and clouded regions alternate.
float CloudCoverageAt(sampler3D noise, vec2 position, float coverage)
{
    float pattern = textureLod(noise, vec3(position.x, 0.37 * kCloudCoverageTile, position.y) / kCloudCoverageTile, 0.0).r;
    return clamp(coverage + (pattern - 0.5) * 0.7, 0.0, 1.0);
}

// Density (0..1) at a position whose height runs 0..1 through the layer;
// detail erodes the edges, wispy below and billowing above.
float CloudDensityAt(sampler3D noise, vec3 position, float height, float coverage, bool detail)
{
    if(height <= 0.0 || height >= 1.0)
        return 0.0;
    float local = CloudCoverageAt(noise, position.xz, coverage);
    if(local <= 0.0)
        return 0.0;
    // Cumulus profile: a rounded base and a top that rises with the coverage.
    float profile = clamp(height * 5.0, 0.0, 1.0) * clamp((1.0 - height) * (1.0 + 2.0 * (1.0 - local)), 0.0, 1.0);
    vec4 shapeNoise = textureLod(noise, position / kCloudNoiseTile, 0.0);
    float fbm = shapeNoise.g * 0.625 + shapeNoise.b * 0.25 + shapeNoise.a * 0.125;
    float shape = CloudRemap(shapeNoise.r, fbm - 1.0, 1.0, 0.0, 1.0) * profile;
    float density = clamp(CloudRemap(shape, 1.0 - local, 1.0, 0.0, 1.0), 0.0, 1.0) * local;
    if(detail && density > 0.0)
    {
        vec4 detailNoise = textureLod(noise, position / (kCloudNoiseTile * 0.18), 0.0);
        float erosion = detailNoise.g * 0.625 + detailNoise.b * 0.25 + detailNoise.a * 0.125;
        erosion = mix(erosion, 1.0 - erosion, clamp(height * 4.0, 0.0, 1.0));
        density = clamp(CloudRemap(density, erosion * 0.35, 1.0, 0.0, 1.0), 0.0, 1.0);
    }
    // A closing sky lays a stratus deck in the lower half of the layer.
    float stratus = clamp((coverage - 0.7) / 0.3, 0.0, 1.0) * clamp(height * 8.0, 0.0, 1.0) *
        clamp((0.6 - height) * 4.0, 0.0, 1.0);
    return max(density, stratus * 0.35);
}
