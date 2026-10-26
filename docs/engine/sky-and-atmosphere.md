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
Clouds: share             optional share of a physical sky its fair-weather clouds cover (default 0.25)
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
`HoSky::Draw` skips its Sun, Moon and Clouds layers and draws its Space layer
with `RenderDevice::SetSkyBackdrop(SkyBackdropMode::Atmosphere)`: the dome
keeps its coverage and fade but shows the atmosphere. Hill layers draw as
`SkyBackdropMode::Scenery` (painted, seen through the air, below); haze and
Other layers draw as before.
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
Nubis). They are not meant to be studied up close: they must look right at a
glance, move with the wind and shade the ground, at a small cost. The
`Clouds` graphics setting (off in the Low preset) removes them and their
shadow; without cover the cloud passes stop after one whole pattern.

Image: the clouds over the upper hemisphere, 768x768 RGBA16F (rgb the light
they send toward the viewer, a their transmittance), in a stereographic
projection (`AtmosphereCloudsUv`): the zenith at the centre, the horizon on the
inscribed circle, twice the zenith's resolution at the horizon and no pole
where texels pinch (a latitude-longitude image smeared the clouds overhead
into streaks). Texels just beyond the circle hold the horizon for the stage's
filter; the rest are not marched. The stage adds the sky view behind them.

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

Weather. The client decides it from the game clock the server synchronizes
(`dwGameWorldTime`, so every player sees the same weather), in `playmain.cpp`:
within each cycle of 8192 clock units a window of 420 (`RainTime`,
`RainLength`) is cloudy (`WeatherMode` 1) in its first and last 60 units and
rainy (2) between them; the rest is clear (0). Ice, Sod and dungeon fields
never rain, and `RainMode=off` in `ptReg.rgx` turns the weather off.
`EnvironmentWeatherBlend` (`EnvironmentLighting.h`) eases the cloud and rain
blends toward the mode over about two seconds; the same blends dim the sun
(the weather transmission of `ResolvePhotometricDaylight`), start the rain's
particles and sound, and gather the clouds.

Coverage (`CloudCoverage`): a share of the visible sky. Fair weather covers the
block's `Clouds:` share, else `kFairWeatherCloudCover` (a quarter of the sky);
as the cloud blend gathers it rises to `kOvercastCloudCover` (95%, a few gaps
left) and rain closes the sky (coverage one, the stratus deck); rain also makes
the clouds 2.5 times denser (`CloudDensity`), so their bases darken.
`CloudCoverageForSky` turns the share into the density's coverage parameter
through a table measured over the noise volume: the visible sky fills far
faster than the ground under it, since low views cross tens of km of the layer
(the parameter 0.4 covers 44% of the ground but 68% of the sky, which made the
first fair-weather sky too cloudy).

Marching (`AtmosphereCloudsFragment`): from the viewer through the layer, 32
jittered steps over at most 120 km; empty air is crossed in double steps after
two empty samples, and a cloud found that way is revisited from one step back.
Beyond 25 km the detail noise is skipped. Each cloud sample takes the light
toward the dominant light (the sun, or the moon at night) through four
lengthening steps of the layer, scatters the sun's
and the moon's transmitted light with a two-lobe Henyey-Greenstein phase in
three fading octaves (Wrenninge's multiple scattering), a powder term and the
light that diffuses through the cloud's depth (`1 / (4 pi (1 + 0.11 depth))`,
about a tenth under the thickest clouds), plus the sky's light: the sky's
colour at the top, a neutral grey of its level at the base. The march ends where
the view's transmittance falls below 1%, which then counts as opaque so the
sun's disc does not show through. Clouds beyond 8 km take the colour of the air
in front of them over 25 km while they keep covering what lies behind.

Updates: each frame marches one texel of every 8x4 block
(`kCloudUpdatePhases` 32), so a texel renders twice a second at 60 frames
while the wind moves the clouds by less than a texel. The march renders only
those texels, packed into an eighth by a quarter of the image, so neighbouring
fragments march neighbouring directions; a full-size pass that skipped the
other texels left one busy lane per 32-thread warp and cost as much as
marching every texel (1.57 against 0.24 ms). A merge
(`AtmosphereCloudMergeFragment`) then writes the other of two cloud images:
the history, with this frame's texels blended in by 0.4, which averages the
march's jitter (interleaved gradient noise advanced by the golden ratio each
frame) instead of showing it. The whole image marches at once when the sky is
new or jumps: a light moving by a degree, its illuminance by 5%, the cover by
0.05 or the camera by a kilometre.

Motion: the field drifts with `kCloudWind` (12 and 4 m/s) and is placed by the
camera's world position (`kWorldUnitsPerKilometre` 25000), wrapped every 60 km
for precision.

Shadow: `AtmosphereCloudShadowFragment` renders every frame a 256x256 R8 map
of the clouds' transmittance to the ground over 16 km around the camera (62.5 m
per texel): the eroded density the sky shows where the dominant light's ray
crosses three heights of the layer, letting through
`exp(-density * extinction * thickness / sin(elevation))` (the elevation at
least 0.2), so only the ground under a visible cloud is shaded. In fair
weather (a quarter of the sky) about 14% of the ground lies under clouds and
the map lets through 87% of the direct light on average; it shaded 26% when it
left out the erosion and darkened the whole map. `CloudShadow`
(`shadow_receiver.glsl`, binding 26, `StageShaderConstants::cloudShadow`) reads
it once per fragment, fading to none at the map's edges, and multiplies the
directional shadow of outdoor surfaces, so it dims every receiver of the sun or
moon, classic and physically based. Its strength is one minus the weather's
cloud blend: the overcast weather already dims the direct light evenly
(the daylight model's weather transmission), so the clouds' shadow fades as it gathers instead of
dimming it twice. (Evaluating the density per fragment instead cost 0.6 ms of
world time.)

## Moon and stars

The moon (`Moon` in `stage.frag`) is a sphere of angular radius
`kMoonAngularRadius` (0.75 degrees, about three times the real moon's so it
reads at the game's field of view) at the moon's direction, lit from the sun's
direction: its phase follows their angle, a thin crescent where the moon rises
near the set sun and full when the sun stands opposite. Its lit face has
`kMoonDiscRadiance` (2, in sky-view units, times the radiance scale) faded
with the moon's light, the maria from the cloud noise (albedo 0.55 to 1), a
1.5% earthshine on its dark side and a soft limb.

The stars (`Stars`) are fixed in the world: one cell in seventy of a
cube-mapped grid of 320 cells per face holds a star at a random place, with a
brightness falling steeply (most are faint) and a tint between blue-white and
warm; each spreads over at least 0.8 of a pixel's angle so it does not flicker
under temporal antialiasing. They appear as the sun sinks from 6 to 15 degrees
below the horizon (`kStarsFadeStart`, `kStarsFadeEnd`). The clouds in front of
the moon and the stars hide them.

## Distant scenery

A backdrop drawn as `SkyBackdropMode::Scenery` (`atmosphere.x = 2`: the hill
layers of physical skies) keeps its painted shading and then takes
`kSceneryAerial` (35%) of the sky's colour just above the horizon in its
direction, so the hills fade into the air of the hour and weather.

## Drawing

`stage.frag` draws such a backdrop as the sky along the view ray (from the
draw's camera, so the probe's cube faces see it too): the sky view (binding 25)
seen through the clouds (binding 23, sampled with a cubic B-spline from four
bilinear taps so their magnified texels show no grid) times
`kAtmosphereRadianceScale` (6, calibrated so the clear noon sky matches the
painted day domes), plus the sun's disc of angular
radius 0.27 degrees with limb darkening (`1 - 0.6 (1 - mu)`), times the
clouds' transmittance in front of it. The disc's radiance is
`kSunDiscRadiance` (80) times the scale and the transmittance toward the sun
(`AtmosphereTransmittance`, computed on the CPU): bright enough for bloom to
spread it into glare, bounded so it does not swamp the classic colour domain.
The output is linear light for the scene and the probe; alpha is the dome's
vertex and texture alpha, so fades and cut-outs stay.

Coherence: the sky stays display-referred, as Etervale's painted domes are:
its scale does not follow the photometric exposure of the world (see
[outdoor light](lighting-and-shadows.md#outdoor-time-of-day-and-weather-lighting)),
whose sun takes the daylight model's hue, Etervale's colour keys reddened by
the air mass, and so reddens toward the horizon with the disc. The environment
probe captures the atmosphere like any backdrop, so physically based ambient,
reflections and the distance fog toward the sky behind a surface follow it.

## Cost and tests

On a GTX 1050 Ti at 1920x1009 (crowd benchmark, Ricarten, 30 actors, night with
moon) rendering the sky view on every frame stays within the frame's
measurement noise against the painted-style sphere (21.0 against 21.3 ms); in
the game it is rendered a few times per second as the sun moves. The clouds
cost the GPU `atmosphere` scope 0.24 ms (march, merge and shadow map) and
their shadow 0.1 ms of world time: the day frame takes 15.2-15.4 ms against
14.9 ms with `Clouds=off`.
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
sky alternates clouds and blue around the horizon, that a sunlit floor
darkens under a fair-weather sky the clouds close and keeps its light in
overcast weather; that the moon's disc is bright when the
sun lights its face and dark at its centre when the sun stands beside it, that
stars show on a clear night but not by day nor behind rain clouds, and that
painted scenery takes the air's colour. `atmosphere` also checks that the
noise tiles and spans its range, that the cover follows the weather and,
with a CPU copy of the density over the same noise volume, that a requested
share of the sky (10, 25, 50 and 80%) is the share covered within 5% (measured
10.0, 24.2, 50.3 and 79.8%), that an overcast sky covers 95% and that rain
closes it, and that the shadow map shades the ground under the visible clouds
and no wider (25, 50 and 80% of the sky: 13.6, 28.0 and 60.6% of the ground
under clouds, 14.0, 29.2 and 61.2% shaded) while a closed sky shades it all.

Limits: one cumulus layer (no cirrus or towering cumulonimbus); the cloud
light takes the sky's light from two directions, not an irradiance probe; the
stars do not turn with the night; painted haze bands keep their colours; one
viewer altitude for the whole map.
