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
tables sampled, rendering the sky view when its lights move and the clouds
(below) while the sky holds them. A backdrop captured with `atmosphere.x = 1` takes the latest
tables' constants at replay and in the environment probe's capture
(`PopulateAtmosphere`); before the first tables it keeps its painted texture.

## Clouds

`render/shared/Clouds.{h,cpp}`, `shaders/clouds.glsl` and the cloud passes of
`shaders/atmosphere.frag` model a cumulus layer from 1.5 to 4 km above the
ground over the curved planet (after Schneider's Nubis), ported from Etervale's
`Atmosphere.fx`. They must look right at a glance, move with the wind and shade
the ground. The `Clouds` graphics setting picks their image's size (`off`,
`low`, `medium`, `high`; off in the Low preset, low in Medium, medium in High,
high in Ultra); off removes them and their shadow, and an overcast weather then
greys the sky instead.

Image: the clouds over the upper hemisphere, RGBA16F (rgb the light they send
toward the viewer, a the share of the sky behind they let through), by azimuth
(u, wrapping) and elevation (`AtmosphereCloudsUv`: v the square root of the
elevation's share of a right angle, 0 at the horizon), so the low sky the camera
looks at holds most of the texels: the first degree above the horizon takes a
tenth of the rows. `CloudImageSize` gives 768x192, 1024x256 or 1536x384
texels (`Clouds=off` keeps an 8x2 image); the stage reads the image only while
it holds clouds (`atmosphereDrift.w`). `cloud_image.glsl` holds the mapping and two reads. `CloudImageAt`, a
Catmull-Rom read in nine bilinear fetches, passes through every texel and bends smoothly between them; the history's
reprojection uses it. The sky reads the image with `CloudImageShown`: the average of four bilinear reads half a texel
around the direction on each axis. The march renews one texel of each 2x2 block a frame and the moved history softens
a little each time, so the texel marched last stands out from its block; this read cancels that two-texel period at
every sub-texel position, where the spline sharpened it into a grain that grew as the clouds drifted (Etervale
`5e46abc`), and takes four fetches instead of nine.

Noise. `GenerateCloudNoise` fills a 64^3 RGBA16F volume on the first frame with
a physical sky (on the job system, then uploaded): R Perlin-Worley (four
Perlin octaves remapped by Worley fBm), G, B and A Worley fBm at 4-16, 8-32
and 16-64 cells, every channel tiling across the cube and stretched to its full
range. Half floats keep the coverage threshold, which stretches the density,
from showing 8-bit terraces. It repeats every 12 km as the shape and every
1.5 km as the detail; a broad coverage pattern every 60 km, the shape channel's
horizontal slice at 0.37 of the volume's height (`CloudCoverageSlice`, the two
layers there eased as the volume's lookup read them) in a 64x64 R16F texture,
so the coverage costs a 2D fetch instead of a 3D one. Each
divides the 60 km at which the field's offset wraps, so the wrap moves no
cloud. `SmoothCloudNoise` eases each fetch's fraction
between texels (one trilinear fetch at a moved coordinate): plain linear
interpolation bends at every texel, and the threshold turned those bends into
contour lines.

Density (`CloudDensityAt`): the coverage at a place is the weather's share
varied by the broad pattern; the shape (Perlin-Worley eroded by its fBm) times a
cumulus profile (rounded base, a top that rises with the coverage) is
thresholded by the coverage (the remapped shape is at most one, so where the
profile stays within the clear share the shape noise is not read); detail noise repeating every 1.5 km erodes the
edges by up to 0.38, wispy below and billowing above, by a weight the march fades
out with distance. A sky closing beyond 0.7 coverage adds a uniform stratus deck
in the lower half of the layer, so rain leaves no gaps.

Weather. The client decides it from the game clock the server synchronizes
(`dwGameWorldTime`, so every player sees the same weather), in `playmain.cpp`:
within each cycle of 8192 clock units a window of 420 (`RainTime`,
`RainLength`) is cloudy (`WeatherMode` 1) in its first and last 60 units and
rainy (2) between them; the rest is clear (0). Ice, Sod and dungeon fields
never rain (`FieldTakesWeather`), and there the weather shown is clear although
`WeatherMode` keeps its value across a warp; `RainMode=off` in `ptReg.rgx`
turns the weather off.

Each cycle draws its own rain from its number (`WeatherAt`,
`game/world/WeatherSchedule.{h,cpp}`, after Etervale's `WeatherSchedule`, so
every client agrees): three cycles in ten rain lightly (density 96 of 255), a
third steadily (160), a fifth heavily (224) and the rest storm (255), each with
a wind heading and strength (stronger for heavier rain, half of it while the
clouds gather). The rain starts at a third of its peak, swells to it over 30
game minutes, eases off over the last 30, and between them comes and goes in
spells of 15 minutes from 60% to all of it, in steps of 8. `FieldWeather`
(`WorldPresentation.cpp`) takes `WeatherMode` (the window and the field's
rules) with that cycle's kind, density and wind.

`WeatherPresentation` (`presentation/environment/WeatherPresentation.{h,cpp}`,
after Etervale's) shows it: entering the world takes it at once; afterwards the
clouds gather and part over 6 s, the rain swells and stops over 4 s (its blend
is the density) and the wind turns over 3 s, by real time whatever the frame
rate; with `RainMode=off` it eases to clear. A storm strikes lightning as a real
storm does, never on a beat: its activity wanders between quiet and fierce
spells of about 40 s, the wait to the next strike is drawn from an exponential
law around 9 s over the activity, and three strikes in ten bring another within
2.5 s. Nearness is drawn with its square, so most strikes are far: a faint
flash and a late, low rumble (`thunder1.wav`, up to 6 s after), none for the
farthest; a few are near, bright and loud at once. Each flickers in one to four
fading flashes. Under a light rain the clouds break over the sun in four spells
in ten (`SunBreak`, 20 to 60 s each, opening over 6 s). It draws from its own
generator, never the game's.

The blends dim the sun (the weather transmission of
`ResolvePhotometricDaylight`, at least 70% of it through a break), start the
rain's particles and sound, and gather the clouds; the flash adds cold sky light
that doubles a storm's light at its peak without moving the exposure, and
lights the clouds from inside on the strike's side of the sky.

Fog and mist (after Etervale's weather fog): in full rain the field's distance
fog starts at 35% of its distance and grows four times as dense
(`WeatherFog`, applied at replay to the frame's world draws). A morning mist
rises on forests (strength 1) and Ricarten (0.8, `sFIELD::MorningMist`,
`MorningMistStrength`) from 3:00, is thickest at 4:30 and lifts by 8:00
(`MorningMist`); at its thickest it brings the fog to a third of its distance,
three times as dense, makes the volumetric light's air four times as dense, so a
low morning sun draws shafts through it, and veils the sun's disc to 4% while
widening its glow (`atmosphereAir.w`). The rain also lights the night lamps
([lighting and shadows](lighting-and-shadows.md)).

Snow belongs to the sky, not to the weather: under a snow sky (`IsSnowSky`: the
`DAYSNOW`, `GLOWSNOW` and `NIGHTSNOW` backdrops of Ice 1, Ice 2 and Ice Ura), at
every hour, the field tick (`playmain.cpp`) keeps one `AssaNatureSnow` running
(`AssaParticle_FieldSnow`): the `Snow` particle script (`snow.part`, flakes and
drifting dust) with its source 40 units ahead of the player's facing and high
above it. Under any other sky it stops the source and the born flakes play out.

Coverage (`CloudCoverage`): a share of the visible sky. Fair weather covers the
block's `Clouds:` share, else `kFairWeatherCloudCover` (a quarter of the sky);
as the cloud blend gathers it rises to `kOvercastCloudCover` (95%, a few gaps
left) and rain closes the sky (coverage one, the stratus deck); rain also makes
the clouds 2.5 times denser (`CloudDensity`), so their bases darken.
`CloudCoverageForSky` turns the share into the density's coverage parameter
through a table measured over the noise volume: the visible sky fills far
faster than the ground under it, since low views cross tens of km of the layer.

Marching (`AtmosphereCloudsFragment`): from the viewer through the layer in
steps of about 0.25 km, 12 straight up to 48 toward the horizon, over at most
60 km; the eroding detail fades out from 12 to 30 km, since its fine cells
would shimmer between the texels of a distant stretch of sky. The sun lights the
clouds while the sine of its elevation is above -0.02, the moon after it sets.
Each cloud sample takes the optical depth toward that light through four
lengthening steps of the layer, each at a jitter of its step (fixed sample
points lit the clouds in contour bands that drifted with them), and scatters:

- single scattering by Beer's law with a two-lobe Henyey-Greenstein phase
  (0.8 forward, -0.3 backward, mixed 0.3) and the powder term that darkens a
  dense cloud's sunward edge;
- the light that scatters many times and diffuses through thick cloud
  (`0.25 / (1 + 0.11 depth)`, white and nearly isotropic), which keeps an
  overcast deck's base grey instead of the sky's blue;
- the sky's light from its zenith and the horizon in the view's azimuth, darker
  at a rain cloud's base and turning grey as the sky closes (the clouds light
  each other);
- at night a glow of their own (`kNightCloudGlow` times the night sky's glow,
  `NightShare` of it), so a stormy night shows its deck against the darker
  sky.

The march ends where the view's transmittance falls below 1%. Far clouds fade
into the haze over 35 km while they keep covering what lies behind; under a
closing sky (coverage 0.45 to 0.8, `kDeckClosesAt`, `kDeckCloses`) the deck
goes on past the march, so the haze takes the deck's grey instead of opening
onto the sky.

Updates: each march renews one texel of every 2x2 block (`kCloudUpdatePhases`
4), the march count choosing which. The clouds march at most every
`kCloudMarchInterval` (1/60 s): faster frames keep the last march's images,
and the drift since then joins the next march's reprojection; a new sky, and
the sun starting to cast the clouds' shadow, march at once. The shadow map
renders with the march and the surfaces read it around the camera it was
rendered for. The march renders those texels packed
into a half-by-half target, so neighbouring fragments march neighbouring
directions; a full-size pass that skipped the other texels left idle lanes and
cost as much as marching every texel. A merge (`AtmosphereCloudMergeFragment`)
then writes the other of two cloud images: the history moved with the clouds
(the cloud at a texel's direction, taken 0.35 of the way up the layer, stood
the field's motion farther back last frame, so the history is read where that
point was seen through `CloudImageAt`), with this frame's texels blended in by
`kCloudHistoryShare` (0.1). The jitter (interleaved gradient noise advanced by
the golden ratio at each march of a texel) averages out over about forty
frames, and a drifting cloud leaves no second, wavering edge. The history
converges through the sky's gradual changes (the lights moving, the cover
gathering), so a sunset or a change of weather never restarts it. A new sky
marches all four phases at once: when the clouds appear or vanish, when their
image changes size and when the field jumps more than `kCloudMotionReset`
(2 km) in a frame (a teleport) and after frames without the sky. A clear sky
renders once to clear the images, then needs no pass. In Ricarten at noon
(crowd benchmark, no actors, GTX 1050 Ti) the 2D coverage and the early exit
took the pass from 1.07 to 0.86 ms at `medium` and from 1.99 to 1.59 ms at
`high`; at the benchmark's 140 to 150 frames a second the march interval then
took them to 0.28 and 0.53 ms (at 60 frames a second or fewer it changes
nothing). A history of 97% with a third fewer
steps (0.375 km, 8 to 32) saved 0.13 ms more but thinned the clouds' bodies and
edges, and was not taken. The earlier scheme marched one texel of every 8x4 block
blended by 0.4 and restarted on every degree of the sun or 5% of light: its
texels showed through at sunrise, sunset, weather changes and near the horizon.

Motion: the field drifts with `kCloudWind` (12 and 4 m/s) and is placed by the
camera's world position (`kWorldUnitsPerKilometre` 25000), wrapped every 60 km
for precision.

Shadow: `AtmosphereCloudShadowFragment` renders a 256x256 R8 map of the
clouds' transmittance toward the sun over `kCloudShadowExtent` (6 km) around
the camera (23 m per texel), marching ten steps along the sun's ray through the
layer (the elevation at least `kSunCastsCloudShadows`, 0.05) with the eroding
detail the sky shows, so only the ground under a visible cloud is shaded; the
ground takes half the optical depth, as the light the clouds scatter forward
softens the shadow's edges. Etervale's march leaves the detail out: there the
clouds' faint fringes shaded four times as much ground as the clouds cover. In
fair weather (a quarter of the sky) 9% of the ground lies under clouds, 5% takes
less than half the sun and the mean light is 94%; at half the sky 17% and 83%.
`CloudShadow` (`shadow_receiver.glsl`, binding 26,
`StageShaderConstants::cloudShadow`) reads it once per fragment, fading to none
at the map's edges, and multiplies the directional shadow of outdoor surfaces,
classic and physically based. It casts while the sun stands above
`kSunCastsCloudShadows`, at the sun's share through the weather's clouds
(`SunThroughClouds`: the square of the clear share), since an overcast weather
already dims the direct light evenly; otherwise the pass does not render.

## Rain

Rain falls in the scene (after Etervale's `PristonRain`; `render/shared/Rain.h`,
`shaders/rain.vert` and `rain.frag`, `VulkanRain`, `passes/RainPass.cpp`) in
place of the original's screen overlay of rain textures.

Drops: a fixed buffer of 18000 near and 10000 far streaks (`BuildRainDrops`,
the same seeds every run), each placed by its seed in a box of the world 900 or
2600 units wide and 900 high that wraps around a centre 240 units ahead of the
eye, and falling at 850 units a second (0.8 to 1.2 times that by its draw) and
drifting with the weather's wind by time alone, so no drop moves on the CPU. The
weather's rain draws that share of each layer. A streak runs from the drop back
along its velocity less the camera's (smoothed over a tenth of a second) over
1/26 s, at least 1.3 pixels wide at 1080 lines; a drop thinner than that is
drawn at that width, fainter by the ratio, so far rain reads as a veil. Streaks
fade at their box's sides and next to the eye. They test the scene's depth and
do not write it, and take the frame's temporal jitter.

Roofs: `RainOcclusion` (`presentation/environment/RainPresentation.cpp`) keeps
the highest surface of every 8-unit cell in a square of 256 x 256 around the
player, read from the field's collision (`Stage::GetHeight`, solid faces, so
roofs too), toroidally, so a moving player reads only the cells it uncovers, at
most a sixteenth of the map a frame. `VulkanRain` keeps it in host-visible copies
read as a texel buffer and writes a copy only once the GPU is done with it. A
streak below the surface over it is not drawn: rain stops at roofs and the
ground within 1024 units of the player (about 40 m); farther drops fall as
they are. A teleport leaves the map unready, without roofs, until its square is
read again, within sixteen frames. The map reaches the renderer at most every
0.1 s while it changes, and the presentation follows every frame on the open
fields, dry or not; off them, or with new stages (`StageCollisionGeneration`),
it starts over.

Splashes: up to 520 at once land at random points within 460 units of the
player on the map's surface, roofs included, their number following the rain
to the power 1.5, smaller and fainter in a light rain; each lives 0.3 s as a
thin ring spreading on the surface and a spray of four droplets thrown up and
out, facing the camera. They draw from their own generator, never the game's.

Light: a drop takes the frame's sky light plus a quarter of the sun's on a white
surface, and at least 7% of the metered level (`DrawFieldRain`,
`WorldPresentation.cpp`), so a night's rain still catches the town's light and
a lightning flash lights it. Rain falls only on the fields that take weather and
outdoors; a new field reads the map again.

Cost: on a GTX 1050 Ti at 1920x1009 (crowd benchmark, `--rain 100`) the world
pass grows by about 0.07 ms in full rain.

## Moon and stars

The moon (`Moon` in `stage.frag`) is a sphere of angular radius
`kMoonAngularRadius` (0.75 degrees, about three times the real moon's so it
reads at the game's field of view) at the moon's direction, lit from the sun's
direction: its phase follows their angle, a thin crescent where the moon rises
near the set sun and full when the sun stands opposite. Its lit face has
`kMoonDiscRadiance` (2, in sky-view units, times the radiance scale) faded
with the moon's light, the maria from the cloud noise (albedo 0.55 to 1), a
1.5% earthshine on its dark side and a soft limb.

The night's sights fade in as the sun sinks from 2 to 12 degrees below the
horizon (`NightShare`). The stars (`Stars`) turn with the hour
(`EnvironmentLightingFrame::skyTurn`, one turn a day): one cell in twelve of a
grid of 180 cells per radian holds a star at a random place, a brighter few, a
tint between blue-white and warm, twinkling with the sky's clock (each star at a
whole number of cycles in its 500 s period, so its wrap shows no jump); the Milky
Way is a faint band along a tilted great circle, mottled by the cloud noise.
Their level is the square of the night's share times `kStarLevel`, and the air
dims them toward the horizon by its optical depth straight up times the
relative air mass (Kasten and Young). The aurora (`Aurora`): on fields whose
night sky is the Iron fields' (`skyAurora`), thin folded curtains between the
horizon and the zenith, green below and violet at their tops, twenty layers
sampled a little higher each so they stand in vertical rays, at the night's
share times `kAuroraLevel`. A cloud with a body hides the stars, the aurora and
the moon (`smoothstep(0.5, 0.95)` of the clouds' transmittance): they outshine
a dark cloud's share of them.

## Distant scenery

A backdrop drawn as `SkyBackdropMode::Scenery` (`atmosphere.x = 2`: the hill
layers of physical skies) keeps its painted shading and then takes
`kSceneryAerial` (35%) of the sky's colour just above the horizon in its
direction, so the hills fade into the air of the hour and weather.

## Drawing

`stage.frag` draws such a backdrop as the sky along the view ray
(`AtmosphereRadiance`, from the draw's camera, so the probe's cube faces see it
too), Etervale's sky composite in sky-view units times
`kAtmosphereRadianceScale` (6, calibrated so the clear noon sky matches the
painted day domes):

1. The sky view (binding 25); the stars, the aurora and the moon behind the
   clouds.
2. The sun: a disc of angular radius 0.008 (0.46 degrees, a little larger than
   true, to read at the game's view) with a soft edge (15% of the radius) and
   limb darkening (`0.45 + 0.55 sqrt(1 - r)`), at 80 times the sun's light
   (bounded so bloom spreads it into glare without swamping the classic colour
   domain), and its aureole, the glow the air scatters around it: six times the
   sun's light at the disc's edge in a tight core (`exp(-60 angle)`) and a wide
   glow (`0.25 exp(-14 angle)`), white within a few degrees and fading into the
   sky within about twenty-five. The sun's light is its illuminance through the
   air toward it (`AtmosphereTransmittance`, computed on the CPU), so it reddens
   and dims as it sets, and both burn white-gold rather than a flat disc. A
   cloud with a body hides it (`smoothstep(0.6, 0.97)` of the clouds'
   transmittance): its share through a cloud would still clip white, and the
   light it sends through is the cloud's own forward scattering. The horizon
   hides it over about a degree.
3. Cirrus 8 km up, above the cumulus: a few patches of fine fibres combed along
   the wind, placed by a broad pattern that leaves most of the sky clear, lit by
   the sun and the sky; `kClearCirrus` (half) of a clear sky, none overcast. Its
   drift wraps every `kCirrusTile` (250 km), where each of its noise scales
   repeats.
4. A lightning strike's glow on the clouds' body: `kFlashCloudLevel` times the
   flash, around the strike's heading 0.35 above the horizon
   (`exp(-6 (1 - cos angle))`), where the clouds stand in front of the sky.
5. The clouds (binding 23, `CloudImageShown`).
6. Below the horizon, a closing sky's deck in each azimuth instead of the clear
   sky's glow; while the deck is open (`atmosphereEffects.y` zero) the band reads no clouds.

Below the horizon the space (stars, aurora, moon) and the sun add nothing (`above` is zero), so the shader computes
neither there, and it skips the space's air transmittance while the space is dark. Where the sky is drawn under the
whole frame, half of it lies below the horizon: the crowd benchmark (Ricarten at noon, 30 actors, `--backdrop 2`,
`--scale 200`) measured the world pass at 12.90 and 12.89 ms before and 11.05 and 11.08 ms after.
7. Without drawn clouds (`Clouds=off`), an overcast sky greys toward 0.8 of its
   own level (`kOvercastSkyGrey`).
8. The rainbow opposite the sun: the primary bow (40.6 to 42.5 degrees, red
   outside) and the fainter secondary (50.5 to 53.5, red inside), in a light
   rain (`RainbowStrength`: fading in over the first 0.08 of the rain and out
   from 0.4 over 0.35) with the sun low (up to 0.73 radians) and shining
   through the clouds.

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
the game it is rendered a few times per second as the sun moves. With the sky in
view at noon (no actors) the GPU `atmosphere` scope (march, merge and shadow
map) takes 0.67, 1.04 and 1.92 ms (median) at `Clouds=low`, `medium` and
`high`, and nothing when off: Etervale's scheme, a quarter of the image marched
each frame. The marching scheme it replaced took 0.24 ms at the cost of the
showing texels described above.
`PristonCrowdRenderingBenchmark --backdrop 2` draws its sky sphere as the
atmosphere (`--backdrop 1` the unlit sphere); `--set Clouds=<quality>` picks the
clouds; `--rain <percent>` lights the weather's rain and draws its drops and
splashes on flat ground at the focus.

`atmosphere` checks the transmittance against the closed form straight up,
its reddening, the ground's shadow and turbidity, the sky-view and cloud-image
mappings (inverse, horizon resolution), the packed constants and the sun's and
moon's arcs (continuous at darkness and dawn, the moon's fade). `atmosphere-render`
(Vulkan) checks that a sky backdrop keeps its colour without tables, that the
noon zenith is blue and the horizon brighter and paler, the sun's disc and an
aureole that fades away from it, the reddening toward a setting sun and a dim
blue moonlit night; with clouds, that rain closes the sky into a grey zenith
that hides the sun, that rain streaks the grey sky and that a roof the
occlusion map holds hides all but the far drops, that a lightning strike lights the storm's clouds on its
side of the sky and not the other, that a fair-weather sky alternates clouds and blue around
the horizon, that a sunlit floor darkens under a fair-weather sky the clouds
close and keeps its light in overcast weather; that the moon's disc is bright
when the sun lights its face and dark at its centre as a crescent, that stars
show on a clear night but not by day nor behind rain clouds, and that painted
scenery takes the air's colour. A new sky renders 48 frames there, one march
interval apart, so the clouds' history settles; frames closer together march at
most once per interval, and a frame after the interval marches. `atmosphere` also checks that the half-float noise
tiles and spans its range, that the coverage slice is the volume's eased slice,
that the cover follows the weather and, with a CPU
copy of the density over the same noise volume and eased lookups, that a
requested share of the sky (10, 25, 50 and 80%) is the share covered within 5%
(measured 9.9, 24.7, 49.9 and 80.0%), that an overcast sky covers 95% and that
rain closes it, that the shadow map shades the ground under the visible clouds
and no wider while a closed sky shades it all, that the sun dims with the
weather's clouds, that the night's sights follow the sun's depth and that the
rainbow needs a light rain and a low sun through the clouds.

Etervale's own captures (`--capture-weather` of its test program) are the
reference for the look: noon, sunrise, sunset, dusk, the moonlit night, the
storm, the rainbow and the aurora.

Limits: one cumulus layer below the cirrus (no towering cumulonimbus); the cloud
light takes the sky's light from two directions, not an irradiance probe;
painted haze bands keep their colours; one viewer altitude for the whole map.
