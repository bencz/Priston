# Sky and Atmosphere

The sky of an outdoor field is drawn by HoSky
(`src/presentation/environment/HoSky.{h,cpp}`) from the sky file
`Effect\Sky\test32.txt` (`test16.txt` for 16-bit colour). Open-field skies are
hybrid: the physical atmosphere replaces their painted dome, sun and clouds,
while their distant hills, horizon haze and moon stay painted. Special skies
(dungeons, boss arenas, the login screen, fantasy realms) stay painted.

## Sky file

The file lists sky blocks in order; a block's index is its draw index, which
the field's `BackImageCode` and the weather select (see
[lighting and shadows](lighting-and-shadows.md#outdoor-time-of-day-and-weather-lighting)).

```text
TestMode: 0
StartSky: 33

<name> {
LightColor: r g b          authored base-light offset of the period
LightDark: n               darkness level of the period
Fog: Start: s End: e Color: r g b a     optional distance fog
Clipping: 0|1              optional
Atmosphere: hybrid|painted optional; otherwise derived (below)
Clouds: share             optional fair-weather cloud cover of a physical sky (default 0.4)
FileName: Effect\\Sky\\...\\layer.ase  FadeDelay: 0|1  RGBA: r g b a  [Role: <role>]
...
}
```

Each `FileName` line is one layer, drawn in order around the camera as a
backdrop (depth writes off, the camera raised by an eighth of its height).
`FadeDelay: 1` fades the layer with the slower of the two crossfades between
sky codes; `RGBA` tints it.

### Layer roles

A layer's role says what it shows (`SkyLayerRole`). An explicit `Role:` at the
end of its line (`space`, `sun`, `moon`, `clouds`, `hill`, `haze`, `other`)
wins; otherwise `SkyLayerRoleFromName` derives it from the file name:

| File name contains | Role |
|---|---|
| `space` | Space: the dome's colour gradient |
| `hill` | Hill: distant scenery cut out with alpha |
| `fog` | Haze: additive bands along the horizon |
| `sun` (with `night`: Moon) | Sun: the painted sun disc |
| `sky` | Clouds: the scrolling cloud dome (it carries the painted blue) |
| `moon` | Moon |
| only a period (`day.`, `evening.`, `night.`) | Clouds |
| anything else (`mark`, `mak`) | Other |

### Hybrid and painted skies

`HoSkyDrawInfo::PhysicalSky`: a block with `Atmosphere:` follows it; otherwise
it is hybrid when it has a Space and a Hill layer and no Other layer. In the
bundled file this selects the wasteland, forest, desert, Mora forest, Iron
(but its marked night variant), ice, Lost island and Lost Temple skies, and
keeps painted the rain dome, the Sod and Nami island skies, the black sky, the
Iron boss sky and the opening sky.

When the block is hybrid and the `PhysicalSky` graphics setting is on
([graphics settings](../data/ini-and-config.md#graphics-settings-ptregrgx)),
`HoSky::Draw` skips its Sun and Clouds layers and draws its Space layer with
`RenderDevice::SetSkyAtmosphere(true)`: the dome keeps its coverage and fade
but shows the atmosphere. Hills, haze, moon and Other layers draw as before.
The crossfade between two sky codes therefore blends atmosphere with
atmosphere (unchanged) or with a painted dome. Weather does not switch a
physical sky to the painted rain dome (`ChangeSky` keeps the field's sky when
its period's block is physical): its clouds gather instead.
`PhysicalSkyShown` tells the presentation whether the sky drawn now is
physical; only then does `EnvironmentLightingFrame::sky` enable the
atmosphere's work and the clouds' shadow.

## Atmosphere

`render/shared/Atmosphere.{h,cpp}` and `shaders/atmosphere.frag` implement
Hillaire's sky (2020, "A Scalable and Production Ready Sky and Atmosphere
Rendering Technique"). `AtmosphereParameters` holds Earth's atmosphere in
kilometres: ground radius 6360, top 6460; Rayleigh scattering (5.802, 13.558,
33.1)e-3 per km with an 8 km scale height; Mie scattering 3.996e-3 and
extinction 4.40e-3 per km with a 1.2 km scale height and anisotropy 0.8
(Cornette-Shanks phase); ozone absorption (0.650, 1.881, 0.085)e-3 per km in a
tent 15 km wide around 25 km; ground albedo 0.3; the viewer 0.2 km above the
ground. `AtmosphereForTurbidity` scales the aerosols (Mie).

Lookup tables (`VulkanAtmosphere`, RGBA16F, linear filtering):

| Table | Size | Content | Rendered |
|---|---|---|---|
| Transmittance | 256x64 | Transmittance to space by radius and zenith cosine (Bruneton's parameterization), 40 steps | When the atmosphere changes |
| Multiple scattering | 32x32 | Light of every scattering order beyond the first by altitude and sun cosine: 64 directions of 20 steps with an isotropic phase and the ground's albedo, summed as a geometric series of the transfer | When the atmosphere changes |
| Sky view | 256x128 | Radiance per unit illuminance around the viewer by world direction, 32 steps crowded toward the viewer, the sun's and the moon's single scattering through the transmittance (none where the planet is in the way) plus their multiple scattering, the lit ground below the horizon and a faint night glow | When a light moves by a twentieth of a degree or its illuminance by a fifth of a percent |

The sky view's coordinates (`AtmosphereSkyViewUv`): u the world azimuth
around y, wrapping; v `0.5 + 0.5 sign(e) sqrt(|e| / 90 deg)` of the elevation
e, so the horizon takes most rows (one degree above it is about six rows).

Lights (`ResolveSkyLights`, `presentation/environment/EnvironmentLighting.h`,
in `EnvironmentLightingFrame::sky*`): by day the sun along its true arc (the
shadow direction `toSun` stays at least 25 degrees high; the sky's sun sets);
at night the sun continues below the horizon from where it set to where it
rises, and the moon follows the night arc with `kMoonSkyIlluminance` (0.05 of
the sun, tint (0.65, 0.78, 1)) faded over ten minutes like its light. The
stylized night keeps the painted nights' level: a moonlit zenith of about
(13, 21, 37) against the painted (15, 21, 29).

Updates. `ModernRenderSystem::UpdateAtmosphere` (`passes/AtmospherePass.cpp`)
runs at the start of `CompleteWorld` on the immediate context and leaves the
tables sampled; it renders the sky with its clouds (below) every frame. A backdrop captured with `atmosphere.x = 1` takes the latest
tables' constants at replay and in the environment probe's capture
(`PopulateAtmosphere`); before the first tables it keeps its painted texture.

## Clouds

`render/shared/Clouds.{h,cpp}` and `shaders/clouds.glsl` model a cumulus layer
from 1.5 to 4 km above the ground over the curved planet (after Schneider's
Nubis), drawn into the sky the stage shows (`AtmosphereSkyFragment`, 512x256
RGBA16F in the sky view's coordinates: rgb the sky seen through the clouds plus
their light, a their transmittance).

Noise. `GenerateCloudNoise` fills a 64^3 RGBA8 volume on the first frame with
a physical sky (on the job system, then uploaded): R Perlin-Worley (four
Perlin octaves remapped by Worley fBm), G, B and A Worley fBm at 4-16, 8-32
and 16-64 cells, every channel tiling across the cube and stretched to its full
range so the coverage threshold carves clear sky between clouds. It repeats
every 12 km; a broad coverage pattern sampled from it every 60 km.

Density (`CloudDensityAt`): the coverage at a place is the weather's share
varied by the broad pattern; the shape (Perlin-Worley eroded by its fBm) times a
cumulus profile (rounded base, a top that rises with the coverage) is
thresholded by the coverage; detail noise at a sixth of the scale erodes the
edges, wispy below and billowing above. A sky closing beyond 0.7 coverage adds
a uniform stratus deck in the lower half of the layer, so rain leaves no gaps.

Coverage (`CloudCoverage`): the fair-weather share (the block's `Clouds:`, else
`kFairWeatherCloudCover` 0.4) rises to 0.85 as the weather's cloud blend
gathers and to one in rain; rain also makes the clouds 2.5 times denser
(`CloudDensity`), so their bases darken.

Marching: from the viewer through the layer, 48 jittered steps over at most
120 km. Each step takes the light toward the dominant light (the sun, or the
moon at night) through six lengthening steps of the layer, scatters the sun's
and the moon's transmitted light with a two-lobe Henyey-Greenstein phase in
three fading octaves (Wrenninge's multiple scattering), a powder term and the
light that diffuses through the cloud's depth (`1 / (4 pi (1 + 0.11 depth))`,
about a tenth under the thickest clouds), plus the sky's light: the sky's
colour at the top, a neutral grey of its level at the base. The march ends where
the view's transmittance falls below 1%, which then counts as opaque so the
sun's disc does not show through. Clouds beyond 8 km take the colour of the air
in front of them over 25 km while they keep covering what lies behind.

Motion: the field drifts with `kCloudWind` (12 and 4 m/s) and is placed by the
camera's world position (`kWorldUnitsPerKilometre` 25000), wrapped every 60 km
for precision. Each frame renders one texel in eight (an ordered 4x2 pattern);
the whole sky renders when it is new or jumps: a light moving by a degree, its
illuminance by 5%, the cover by 0.05 or the camera by a kilometre.

Shadow: `CloudShadow` (`shadow_receiver.glsl`, binding 24 the noise volume,
`StageShaderConstants::cloudShadow`) samples the density where the direct
light's ray crosses three heights of the layer and lets through
`exp(-density * extinction * thickness * 0.1)` (a tenth of the cloud's optical
depth, for the light scattered forward to the ground). It multiplies the
directional shadow of outdoor surfaces, so it dims every receiver of the sun
or moon, classic and physically based.

## Drawing

`stage.frag` draws such a backdrop as the sky along the view ray (from the
draw's camera, so the probe's cube faces see it too): the sky with its clouds
(binding 23, `uSkyView`) times `kAtmosphereRadianceScale` (6, calibrated so the
clear noon sky matches the painted day domes), plus the sun's disc of angular
radius 0.27 degrees with limb darkening (`1 - 0.6 (1 - mu)`), times the
clouds' transmittance in front of it. The disc's radiance is
`kSunDiscRadiance` (80) times the scale and the transmittance toward the sun
(`AtmosphereTransmittance`, computed on the CPU): bright enough for bloom to
spread it into glare, bounded so it does not swamp the classic colour domain.
The output is linear light for the scene and the probe; alpha is the dome's
vertex and texture alpha, so fades and cut-outs stay.

Coherence: the sun's light on surfaces takes the same transmittance's hue
(`SunHue` in `DaylightModel.h`, relative to the zenith), so the disc in the sky
and the light on the ground have one colour. The environment probe captures
the atmosphere like any backdrop, so physically based ambient, reflections and
the distance fog toward the sky behind a surface follow it.

## Cost and tests

On a GTX 1050 Ti at 1920x1009 (crowd benchmark, Ricarten, 30 actors, night with
moon) rendering the sky view on every frame stays within the frame's
measurement noise against the painted-style sphere (21.0 against 21.3 ms); in
the game it is rendered a few times per second as the sun moves. With the
clouds (an eighth of the sky per frame) and their shadow the day frame takes
15.8-15.9 ms against 15.9-16.3 ms for the painted-style sphere, also within
noise.
`PristonCrowdRenderingBenchmark --backdrop 2` draws its sky sphere as the
atmosphere (`--backdrop 1` the unlit sphere).

`atmosphere` checks the transmittance against the closed form straight up,
its reddening, the ground's shadow and turbidity, the sky-view mapping (inverse,
horizon resolution), the packed constants and the sun's and moon's arcs
(continuous at darkness and dawn, the moon's fade). `atmosphere-render` (Vulkan)
checks that a sky backdrop keeps its colour without tables, that the noon
zenith is blue and the horizon brighter and paler, the sun's disc, the
reddening toward a setting sun and a dim blue moonlit night; with clouds, that
rain closes the sky into a grey zenith that hides the sun, that a fair-weather
sky alternates clouds and blue around the horizon, and that a sunlit floor
darkens under the rain clouds' shadow. `atmosphere` also checks that the
noise tiles and spans its range and that the cover follows the weather.

Limits: one cumulus layer (no cirrus or towering cumulonimbus); the cloud
light takes the sky's light from two directions, not an irradiance probe; the
painted moon keeps its place on the dome; hills and haze are not yet tinted by
the atmosphere (aerial perspective); one viewer altitude for the whole map.
