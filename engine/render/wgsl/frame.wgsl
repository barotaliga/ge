// GROUP 0 OF EVERY DRAW: the frame block and the sky's tables (docs/rendering.md § Geometry and
// resources, bind group frequency), with the shading functions that read them. One copy of
// each idea: the haze, the sun's light at a point and the sky's light are here and nowhere
// else. render/sky.hpp's `frame_layout` is the C++ side of these bindings.
//
// THE WEATHER (`frame.weather`, `frame.deck`: render/view.hpp's `Weather`) enters here and
// nowhere else, so every material, particle and the sky see the same day: the cloud takes its
// share off the sun's direct light (`sun_light`); a DECK spreads a grey over its share of the
// dome (`sky_luminance`), its light the clear day's on the ground over pi times what the deck
// lets down, darker overhead, a pale patch where the sun is behind it, and the sky's light on a
// surface becomes that grey's (`sky_irradiance`), with no direction but up: the flat light; the
// air under it scatters its grey, not the sun's (`haze`); and a fog or a fall closes everything,
// the sky too, into its grey veil at its visual range (`veil_luminance`, `veil_sky`).
//
// THE NIGHT (`frame.moon`, `frame.night`: render/night.hpp) enters here too: the dark sky's own
// glow on the dome and its light on the ground, and the EYE, which adapts to a night only part
// of the way (`exposure`: 0.6 decades of gain a decade of light under 14 lx on white), so a
// full moon's snow reads a fifth as bright as the noon's and a moonless night's an eighth of that,
// and loses its colour (`night_vision`) into the rods' blue grey as the light falls under 3 lx.
// At night the sky is TWO skies, the twilight's (the sun's own table) and the moon's (its own
// table at the moon's height, lit by its light), summed wherever the sky's light is read; the
// KEY LIGHT (`frame.sun`, the one direct light) is the moon once the sun is gone, and the haze
// is the brighter sky's light scattered, the other's added as the sky behind it.
//
// THE SURFACE MODEL (wgsl/surface.wgsl: one physically based response for every material) and
// THE LOCAL LIGHTS (wgsl/lights.wgsl, binding 10: render/lights.hpp's lamps and their clusters)
// are included here, so every draw that reads the frame can light a surface by the sun, the sky
// and the lamps the same way.
#include "render/wgsl/frame_types.wgsl"
#include "render/wgsl/atmosphere.wgsl"
#include "render/wgsl/surface.wgsl"
#include "render/wgsl/surface_sky.wgsl"
#include "render/wgsl/lights.wgsl"
#include "render/wgsl/valley_fog.wgsl"

@group(0) @binding(0) var<uniform> frame: Frame;
@group(0) @binding(1) var linear_clamp: sampler;
@group(0) @binding(2) var transmittance_lut: texture_2d<f32>;
// Binding 3 is free: the multiscattering table is only read where the other tables are made.
@group(0) @binding(4) var sky_view_lut: texture_2d<f32>;
@group(0) @binding(5) var aerial_volume: texture_3d<f32>;

struct SkyLight {
  // the sun's sky's irradiance on an up-facing surface, per unit sun; w: the mean luminance of
  // its bright side (sky_tables.wgsl's `bright_side`), per unit sun
  irradiance_up: vec4f,
  // the sun's transmittance to the eye
  sun_at_eye: vec4f,
  // the moon's sky's, per unit of its light (zero by day), both
  moon_up: vec4f,
  // the moon's transmittance to the eye
  moon_at_eye: vec4f,
  // the eye's adaptation (render/eye.hpp): x the stops it has opened
  eye: vec4f,
                         // past the sky's exposure; zero (the eye at rest) unless it runs
  // THE CLOUD MIRRORED (clouded_sky.wgsl): x its square's texels a side (0: none made), then the
  // texels, four half floats each
  cloud_side: vec4f,
  cloud: array<vec2u>,
}
@group(0) @binding(6) var<storage, read> sky_light: SkyLight;
@group(0) @binding(7) var moon_view_lut: texture_2d<f32>;
// The cloud's noise (render/clouds.hpp: 64^3, 0..1) and its wrapping sampler.
@group(0) @binding(8) var cloud_noise: texture_3d<f32>;
@group(0) @binding(9) var linear_repeat: sampler;
// The fog in areas (render/fog.hpp): the in-scatter toward the eye (rgb) and the transmittance (a)
// over the screen's uv and sqrt(distance / range), read by `local_fog`.
@group(0) @binding(11) var fog_volume: texture_3d<f32>;

// The ambient occlusion (render/ao.hpp: half size, r the occlusion times its strength, g the
// depth it was worked at), or the sky's 1 x 1 blank with it off.
@group(0) @binding(12) var ao_map: texture_2d<f32>;

// The shafts (render/sky.hpp's `Sky::shafts`, made each frame by sky_shafts.wgsl): the share of
// the sun the air along the screen's rays gets, over the screen's uv and sqrt(distance / reach),
// read by `shafts`.
@group(0) @binding(16) var shaft_volume: texture_3d<f32>;

// THE SHARE OF THE SKY a surface drawn at `at` (a fragment's position: the pixel and its depth)
// sees, 0..1: the four half-size texels round it, each by how near it is and how like the
// surface's own its depth is, so one surface's shade stays off the one beside it.
fn sky_seen(at: vec4f) -> f32 {
  let dims = vec2i(textureDimensions(ao_map));
  if (dims.x < 2) {
    return 1.0;
  }
  let q = at.xy * 0.5 - 0.5;
  let b = vec2i(floor(q));
  let f = q - floor(q);
  var sum = 0.0;
  var weights = 0.0;
  for (var k = 0; k < 4; k++) {
    let o = vec2i(k & 1, k >> 1);
    let t = textureLoad(ao_map, clamp(b + o, vec2i(0), dims - 1), 0);
    let near = select(1.0 - f, f, vec2<bool>(o.x == 1, o.y == 1));
    let like = max(1.0 - 10.0 * abs(t.g - at.z) / max(at.z, 1e-6), 1e-3);
    let w = near.x * near.y * like;
    sum += t.r * w;
    weights += w;
  }
  return 1.0 - sum / max(weights, 1e-6);
}

// The lightning's light (the frame's flash rows).
#include "render/wgsl/flash.wgsl"

// A world height (m) as a radius from the planet's centre, km.
fn radius_at(world_y: f32) -> f32 {
  return kGroundRadius + max(frame.world.x + world_y * 1e-3, 0.0);
}

// THE CLOUD'S LAYERS (render/clouds.hpp): layer `i`'s six rows of `frame.clouds`.
struct CloudRows {
  // base, top (world m), the noise's cut, one over the cell (1/m)
  shape: vec4f,
  // the heading (cos, sin), the drift and the age in the noise's tile
  wind: vec4f,
  // one over the stretch, the dome (1 a heap), the density (1/m), the shadow's depth
  look: vec4f,
  // the anvil, the detail's bite, its comb along the wind, the patches
  form: vec4f,
  // its particles' radius (um), their sizes' spread, the 22 degree halo, the deck
  glow: vec4f,
  // the thinnest patches' share of the extinction, one over a patch's cells, the bias, the warp
  thick: vec4f,
}

fn cloud_layer(i: i32) -> CloudRows {
  let r = i * 6;
  return CloudRows(frame.clouds[r], frame.clouds[r + 1], frame.clouds[r + 2], frame.clouds[r + 3],
                   frame.clouds[r + 4], frame.clouds[r + 5]);
}

// render/clouds.hpp's kCloudTileCells: the noise's base lattice across its tile.
const kCloudTileCells = 8.0;

// The noise's tile coordinates of the world point (x, z) for a layer: across the wind, along it
// (stretched, carried by the drift), and its age.
fn cloud_uvw(l: CloudRows, xz: vec2f) -> vec3f {
  let across = xz.x * l.wind.x - xz.y * l.wind.y;
  let along = xz.x * l.wind.y + xz.y * l.wind.x;
  let s = l.shape.w / kCloudTileCells;
  let uvw = vec3f(across * s, along * s * l.look.x - l.wind.z, l.wind.w);
  if (l.thick.w <= 0.0) {
    return uvw;
  }
  return cloud_warped(l, uvw);
}

// THE WARP (thick.w, render/clouds.cpp's `warped`): the point pushed up to thick.w cells by reads
// of the noise set off from the column's, at the tile's scale and at three sevenths of it, so a
// cell's outline leans and twists a different way in each tile and the sky never shows the tile
// repeating (render/clouds.hpp's kWarpTiles; the drift wraps at that period).
// 0.4285714 is 3 / kWarpTiles, 0.7142857 is 5 / kWarpTiles, 1.4072 is 1 / sqrt(0.55^2 + 0.45^2).
const kWarpTiles = 7.0;
fn cloud_warped(l: CloudRows, p: vec3f) -> vec3f {
  let c = vec3f(p.xy * 0.4285714, p.z);
  let a = cloud_read(p + vec3f(0.19, 0.53, 0.61)) + cloud_read(c + vec3f(0.41, 0.07, 0.29));
  let b = cloud_read(p + vec3f(0.67, 0.11, 0.83)) + cloud_read(c + vec3f(0.13, 0.89, 0.47));
  return vec3f(p.xy + (vec2f(a, b) - 1.0) * (l.thick.w / kCloudTileCells), p.z);
}
fn cloud_read(p: vec3f) -> f32 {
  return textureSampleLevel(cloud_noise, linear_repeat, p, 0.0).r;
}

// The noise a layer's column is cut from at `uvw`. A WARPED layer's (thick.w) is blended with a
// read at five sevenths of the tile's scale, spread back to the noise's own range, so the cells
// of one tile are never the cells of the next (render/clouds.cpp's `column_noise`).
fn cloud_column_noise(l: CloudRows, p: vec3f) -> f32 {
  let n = cloud_read(p);
  if (l.thick.w <= 0.0) {
    return n;
  }
  let m = cloud_read(vec3f(p.xy * 0.7142857 + vec2f(0.23, 0.61), p.z + 0.37));
  return clamp(0.5 + (0.55 * n + 0.45 * m - 0.5) * 1.4072, 0.0, 1.0);
}

// How far past the cut the noise climbs to a full column (render/clouds.hpp's kColumnRamp): a
// sheet of a full cover is full nearly everywhere, not as patchy as the noise.
const kColumnRamp = 0.3;

// How full a layer's column is over `xz`, 0..1 (render/clouds.hpp's `cloud_column`): where the
// noise passes the cut, how far past it; with PATCHES (form.w), only where a read at four times
// the cell passes its middle too, so the cells gather into islands with clear sky between.
fn cloud_column_of(l: CloudRows, uvw: vec3f, n: f32) -> f32 {
  var c = clamp((n - l.shape.z) / max(min(1.0 - l.shape.z, kColumnRamp), 1e-3), 0.0, 1.0);
  if (l.form.w > 0.0) {
    let k = select(0.25, 2.0 / kWarpTiles, l.thick.w > 0.0);
    let m = textureSampleLevel(cloud_noise, linear_repeat, vec3f(uvw.xy * k, uvw.z + 0.5), 0.0).r;
    c *= mix(1.0, clamp((m - 0.5) * 4.0 + 0.5, 0.0, 1.0), l.form.w);
  }
  return c;
}

// HOW THICK a layer is over its column `c` at the noise's point `uvw` (render/clouds.hpp's
// `cloud_thickness`): the share of a full cell's extinction it holds there, thick.x (its thinnest
// patches) .. 1. A read of the noise a patch wide (thick.y), set off from the column's, moved by
// the sky's bias (thick.z), and a share of the column itself, so the thin patches gather where the
// cloud thins toward its gaps and its cores are thick.
fn cloud_thickness(l: CloudRows, uvw: vec3f, c: f32) -> f32 {
  if (l.thick.x >= 1.0) {
    return 1.0;
  }
  let q = vec3f(uvw.xy * l.thick.y + vec2f(0.37, 0.71), uvw.z + 0.25);
  let m = textureSampleLevel(cloud_noise, linear_repeat, q, 0.0).r;
  let t = clamp((m - 0.5) * 2.5 + 0.5 + l.thick.z + 0.5 * (c - 1.0), 0.0, 1.0);
  return mix(l.thick.x, 1.0, t * t * (3.0 - 2.0 * t));
}

// The optical depth's share a layer's column over `xz` takes off the key light: how full it is
// times how thick (the shadow's read).
fn cloud_cast(l: CloudRows, xz: vec2f) -> f32 {
  let uvw = cloud_uvw(l, xz);
  let c = cloud_column_of(l, uvw, cloud_column_noise(l, uvw));
  if (c <= 0.0) {
    return 0.0;
  }
  return c * cloud_thickness(l, uvw, c);
}

// THE CLOUD'S SHADOW at a world point: each layer whose middle is above it, read where the beam
// toward the key light crosses that middle, takes exp(-column * its depth) off the light.
fn cloud_shadow(p: vec3f) -> f32 {
  let n = i32(frame.cloud_info.x);
  if (n == 0 || frame.sun.y < 0.02) {
    return 1.0;
  }
  var tau = 0.0;
  for (var i = 0; i < n; i++) {
    let l = cloud_layer(i);
    let mid = 0.5 * (l.shape.x + l.shape.y);
    if (mid > p.y) {
      let at = p.xz + frame.sun.xz * ((mid - p.y) / frame.sun.y);
      tau += cloud_cast(l, at) * l.look.w;
    }
  }
  return exp(-tau);
}

// THE SHAFTS: the share of the sun's light the air along the view ray at the screen's `uv` gets,
// out to `far` m (at most kShaftReach): the mean of the cloud's shadow over its points, bunched
// toward the eye. Where the cloud's shadow crosses the air, the air scatters less of the sun, and
// the sky reads as beams between the heaps. Read from the volume a pass makes each frame
// (sky_shafts.wgsl, render/sky.hpp's kShaftW x kShaftH x kShaftD); 1 with no layer, or with the
// sun low.
const kShaftReach = 20000.0;
const kShaftShare = 0.7;
const kShaftSize = vec3f(128.0, 72.0, 32.0);

fn shafts(uv: vec2f, far: f32) -> f32 {
  if (i32(frame.cloud_info.x) == 0 || frame.sun.y < 0.02 || frame.weather.y > 0.99) {
    return 1.0;
  }
  let s = sqrt(clamp(far / kShaftReach, 0.0, 1.0));
  let w = max(s - 0.5 / kShaftSize.z, 0.5 / kShaftSize.z);
  return textureSampleLevel(shaft_volume, linear_clamp, vec3f(uv, w), 0.0).r;
}

// The sun's light reaching a point at `world_y` (m) over the world's `xz`: illuminance times the
// transmittance, times what the cloud lets through (the deck's mean share, and each layer's
// shadow there).
fn sun_light(world_y: f32, xz: vec2f) -> vec3f {
  if (frame.sun.w * frame.weather.x <= 0.0) {
    return vec3f(0.0);  // no sun: no clouds before it to march
  }
  return sun_light_open(world_y) * cloud_shadow(vec3f(xz.x, world_y, xz.y));
}

// The same before any layer's shadow: the light on the cloud itself, which marches its own.
fn sun_light_open(world_y: f32) -> vec3f {
  return frame.sun.w * frame.weather.x *
         transmittance_to_top(transmittance_lut, linear_clamp, radius_at(world_y), frame.sun.y);
}

const kLuma = vec3f(0.2126, 0.7152, 0.0722);

// The key light's transmittance to the eye: the sun's, or the moon's when it is the key.
fn key_at_eye() -> vec3f {
  if (frame.moon_light.w > 0.5) {
    return sky_light.moon_at_eye.rgb;
  }
  return sky_light.sun_at_eye.rgb;
}

// The clear sky's irradiance on an up-facing surface: the sun's sky and, at night, the moon's.
fn clear_sky_up() -> vec3f {
  return sky_light.irradiance_up.rgb * frame.night_sun.w + sky_light.moon_up.rgb * frame.moon.w;
}

// THE DECK'S GREY at the horizon: the clear day's light on a level face (the sun's and the
// sky's) over pi, as the luminance of a white face under it, times the deck's tint and light.
fn deck_horizon() -> vec3f {
  let sun = key_at_eye() * frame.sun.w * max(frame.sun.y, 0.0);
  let sky = clear_sky_up();
  return frame.deck.rgb * (dot(sun + sky, kLuma) / PI);
}

// The deck's grey overhead over its grey at the horizon: its own darker grey, lost into the
// horizon's grey as the snow in the air hides it.
fn deck_zenith_share() -> f32 {
  return mix(frame.deck.w, 1.0, frame.weather.w);
}

// The deck's luminance along a direction: the horizon's grey up to its grey overhead, and a pale
// patch toward the sun behind it, as bright as the sun gets through.
fn deck_luminance(d: vec3f) -> vec3f {
  let h = deck_horizon();
  let up = sqrt(clamp(d.y, 0.0, 1.0));
  let toward = max(dot(d, frame.sun.xyz), 0.0);
  let halo = 1.5 * frame.weather.x * pow(toward, 8.0) * smoothstep(-0.05, 0.1, frame.sun.y);
  return h * (mix(1.0, deck_zenith_share(), up) + halo);
}

// The sky's irradiance on a surface of normal `n` (the up-facing integral, falling off toward
// a surface that faces the ground), with the ground's bounce for the half that faces down. Under
// a deck, the deck's: pi times its grey, the overhead share weighed as a level face sees it.
fn sky_irradiance(n: vec3f) -> vec3f {
  let clear = clear_sky_up();
  let h = deck_horizon();
  let deck = PI * h * mix(1.0, deck_zenith_share(), 0.8);
  let up = mix(clear, deck, frame.weather.y) + dark_light();
  let sun = key_at_eye() * frame.sun.w * frame.weather.x * max(frame.sun.y, 0.0);
  let ground = (sun + up) * kGroundAlbedo;
  return up * (0.5 + 0.5 * n.y) + ground * (0.5 - 0.5 * n.y) * 0.5;
}

// THE DARK SKY's glow (the airglow, the zodiacal light and the stars too faint to see one by
// one), a little green: its luminance along `d`, brighter toward the horizon as the glowing
// layer 90 km up is seen edge on (van Rhijn's law, held to three times the zenith's by the air
// it shines through), hidden by the deck's share.
const kDarkTint = vec3f(0.92, 1.03, 0.98);

fn dark_sky(d: vec3f) -> vec3f {
  if (frame.night.x <= 0.0) {
    return vec3f(0.0);
  }
  let z = clamp(d.y, 0.0, 1.0);
  let edge = min(inverseSqrt(max(1.0 - 0.9724 * (1.0 - z * z), 1e-4)), 3.0);
  return kDarkTint * (frame.night.x * edge * (1.0 - frame.weather.y));
}

// The dark sky's light on a level face, through what the deck lets down of it, and the moon's
// direct light while the sun is still the key, spread from above.
fn dark_light() -> vec3f {
  return kDarkTint * (frame.night.y * (1.0 - 0.7 * frame.weather.y)) +
         vec3f(frame.world.z * frame.weather.x);
}

// The sun's sky and the moon's along a camera-relative direction, clear.
fn sun_sky(d: vec3f) -> vec3f {
  let r = kGroundRadius + max(frame.eye.w, 0.0);
  let uv = skyview_uv(r, d.y, azimuth_cos(d, frame.night_sun.xyz));
  return textureSampleLevel(sky_view_lut, linear_clamp, uv, 0.0).rgb * frame.night_sun.w;
}

fn moon_sky(d: vec3f) -> vec3f {
  let r = kGroundRadius + max(frame.eye.w, 0.0);
  let uv = skyview_uv(r, d.y, azimuth_cos(d, frame.moon.xyz));
  return textureSampleLevel(moon_view_lut, linear_clamp, uv, 0.0).rgb * frame.moon.w;
}

// The sky's luminance along a camera-relative direction: the sky-view tables' (the sun's, and
// the moon's at night), under the deck's share of the dome its grey, and the dark sky's glow.
fn sky_luminance(d: vec3f) -> vec3f {
  var clear = sun_sky(d);
  if (frame.moon.w > 0.0) {
    clear += moon_sky(d);
  }
  if (frame.weather.y <= 0.0) {
    return clear + dark_sky(d);
  }
  return mix(clear, deck_luminance(d), frame.weather.y) + dark_sky(d);
}

// THE VEIL: the light a fog's droplets or a fall's flakes scatter toward the eye where they are
// thick enough to hide what is behind them. They are far larger than light's wavelengths, so
// they scatter every colour alike: the veil is grey, a white face's light under this sun and sky
// a little dimmed (kVeilAlbedo), never the blue of the clear air beyond. The sky is seen through
// a slab of it kVeilDepth deep over the eye, so looking up through a thick fall the blue is lost
// too, and toward the horizon (kVeilReach) all of it.
const kVeilAlbedo = 0.85;
const kVeilDepth = 800.0;
const kVeilReach = 20000.0;

fn veil_luminance() -> vec3f {
  return vec3f(white_luminance() * kVeilAlbedo);
}

// What of the sky along `d` (camera-relative, unit) the fog or the fall leaves: its colour
// through the slab, the veil for the rest.
fn veil_sky(d: vec3f, colour: vec3f) -> vec3f {
  if (frame.weather.z <= 0.0) {
    return colour;
  }
  let path = min(kVeilDepth / max(d.y, 1e-3), kVeilReach);
  return mix(veil_luminance(), colour, exp(-frame.weather.z * path));
}

// THE REACH'S MIST (FrameView::reach_m): what the sky pass draws along `d` (camera-relative,
// unit) while there is a reach, the sky with a direction under the horizon drawn as the
// horizon's, so a surface the mist has closed is the sky behind it and the ground past the reach
// is never missed: the far land lost in a bright haze, never a dark sea under it.
fn mist_dir(d: vec3f) -> vec3f {
  if (frame.mist.y <= 0.0 || d.y >= 0.0) {
    return d;
  }
  return normalize(vec3f(d.x, 1e-4, d.z));
}

fn mist_sky(d: vec3f) -> vec3f {
  let h = mist_dir(d);
  return veil_sky(h, sky_luminance(h));
}

// THE HAZE: a surface's colour seen through `dist_m` of air at screen `uv` (0..1): first through
// the sea of fog in the valleys (`valley_fog`, lying beyond most of the air); then its colour
// times the air's transmittance plus the light the air scatters in, from the aerial-perspective
// volume (under a deck, the deck's grey in its place); then a fog or a fall closing it into its
// grey veil, so a surface at the visual range keeps 2 % of its contrast against it; then the
// reach's mist closing it into the sky behind it (seen through the valley's sea as the sky is);
// then the fog in areas (`local_fog`). Every world material calls this, and none has its own fog.
fn haze(colour: vec3f, uv: vec2f, dist_m: f32) -> vec3f {
  let c = haze_air(valley_fog(colour, uv, dist_m), uv, dist_m);
  if (frame.mist.y <= 0.0) {
    return local_fog(c, uv, dist_m);
  }
  let t = clamp((dist_m - frame.mist.x) / (frame.mist.y - frame.mist.x), 0.0, 1.0);
  let behind = valley_fog(mist_sky(view_ray(frame, uv)), uv, 1e30);
  return local_fog(mix(c, behind, t * t * (3.0 - 2.0 * t)), uv, dist_m);
}

// THE FOG IN THE AIR NEAREST THE EYE, so it veils the haze, the mist, the sky and the cloud behind
// it alike: a colour at `dist_m` (1e30 for the sky) through the flat fog (`flat_fog`) and then the
// fog in an area (render/fog.hpp): the froxel volume's column at screen `uv` (`area_fog`). With
// neither (`frame.flat_fog[0].w` and `frame.fog.x` 0) the colour is returned as it came.
fn local_fog(colour: vec3f, uv: vec2f, dist_m: f32) -> vec3f {
  return area_fog(flat_fog_at(colour, uv, dist_m), uv, dist_m);
}

fn area_fog(colour: vec3f, uv: vec2f, dist_m: f32) -> vec3f {
  if (frame.fog.x <= 0.0) {
    return colour;
  }
  let v = fog_column(uv, dist_m);
  return colour * v.a + v.rgb;
}

// THE FLAT FOG (render/view.hpp's `FlatFog`): a colour at `dist_m` (1e30 and more: the sky, which
// takes the fog's share over the sky) mixed toward the fog's colour by alpha x (1 - e^-(t^2)),
// t = max(density x d - bias, 0).
fn flat_fog_at(colour: vec3f, uv: vec2f, dist_m: f32) -> vec3f {
  if (frame.flat_fog[0].w <= 0.0) {
    return colour;
  }
  let f = flat_fog_seen(uv, dist_m);
  return mix(colour, f.rgb, f.a);
}

// The same where there is no place on the screen to read a living fog at: a vertex's.
fn flat_fog(colour: vec3f, dist_m: f32) -> vec3f {
  return mix(colour, frame.flat_fog[0].rgb * white_luminance(), flat_fog_share(dist_m, 1.0));
}

// The fog's share of what is seen `dist_m` off, in fog `thick` times as thick as its mean.
fn flat_fog_share(dist_m: f32, thick: f32) -> f32 {
  let t = max(frame.flat_fog[0].w * min(dist_m, 1e6) - frame.flat_fog[1].z, 0.0);
  return frame.flat_fog[1].y * (1.0 - exp(-t * t * thick));
}

// The fog out to `dist_m`: its colour, and its share of what is seen (a). The colour is the scene's
// white times its own; on the sky (1e29 and more) divided by the lift its sky faces put on it after
// (`sky_lift`), so the fog over a lifted night sky comes out as the fog's colour and not lifted with
// the sky behind it (a purple fog clipped to flat pink). A living fog (render/living_fog.hpp) has
// both along the pixel's ray in its slices of the volume, the sky's in the last: its light, and how
// much thicker than its mean it is.
fn flat_fog_seen(uv: vec2f, dist_m: f32) -> vec4f {
  let far = dist_m >= 1e29;
  var v = vec4f(frame.flat_fog[0].rgb * white_luminance(), 1.0);
  if (far) {
    v = vec4f(v.rgb / sky_lift(), frame.flat_fog[1].x);
  }
  if (frame.fog.w > 0.0) {
    let n = 1.0 / frame.fog.z;  // the volume's slices
    let s = max(sqrt(dist_m * frame.fog.w), 1.0) + frame.fog.y - 0.5;
    v = fog_slice(uv, min(s, select(n - 1.5, n, far)));
  }
  if (!far) {
    v.a = flat_fog_share(dist_m, v.a);
  }
  return v;
}

// The same over a premultiplied colour (a cloud's light and cover blended over the sky): the
// cover takes its share of the fog's in-scatter, the sky behind it the rest.
fn local_fog_over(c: vec4f, uv: vec2f, dist_m: f32) -> vec4f {
  var g = c;
  if (frame.flat_fog[0].w > 0.0) {
    let f = flat_fog_seen(uv, dist_m);
    g = vec4f(mix(c.rgb, f.rgb * c.a, f.a), c.a);
  }
  if (frame.fog.x <= 0.0) {
    return g;
  }
  let v = fog_column(uv, dist_m);
  return vec4f(g.rgb * v.a + v.rgb * g.a, g.a);
}

// The volume's column at `uv` out to `dist_m`: the in-scatter (rgb) and the transmittance (a).
// Nearer than the first slice's far edge, from no fog to the first slice's.
fn fog_column(uv: vec2f, dist_m: f32) -> vec4f {
  let s = sqrt(clamp(dist_m / frame.fog.x, 0.0, 1.0)) * frame.fog.y;
  let v = fog_slice(uv, max(s - 0.5, 0.5));
  let k = min(s, 1.0);
  return vec4f(v.rgb * k, mix(1.0, v.a, k));
}

// The volume at screen `uv`, `slice` slices in.
fn fog_slice(uv: vec2f, slice: f32) -> vec4f {
  return textureSampleLevel(fog_volume, linear_clamp, vec3f(uv, slice * frame.fog.z), 0.0);
}

// The haze without the reach's mist: the air and the weather alone (the cloud's, which is the
// sky's own and never misted).
fn haze_air(colour: vec3f, uv: vec2f, dist_m: f32) -> vec3f {
  let s = sqrt(clamp(dist_m * 1e-3 / kAerialRangeKm, 0.0, 1.0));
  let w = max(s - 0.5 / kAerialSize.z, 0.5 / kAerialSize.z);
  let v = textureSampleLevel(aerial_volume, linear_clamp, vec3f(uv, w), 0.0);
  // Nearer than the first slice: fade from no air to the first slice's.
  let k = clamp(s * kAerialSize.z, 0.0, 1.0);
  // The volume is the light of the haze's sky (the sun's, or the moon's once its sky outshines
  // the twilight's); the other sky's is the air's veil over the sky behind it.
  var air = v.rgb * select(frame.night_sun.w, frame.moon.w, frame.world.w > 0.5);
  if (frame.moon.w > 0.0) {
    var b = view_ray(frame, uv);
    b = normalize(vec3f(b.x, max(b.y, 0.01), b.z));
    air += (1.0 - v.a) * select(moon_sky(b), sun_sky(b), frame.world.w > 0.5);
  }
  let lit = shafts(uv, dist_m);
  air *= mix(1.0, lit, kShaftShare * (1.0 - frame.weather.y));
  let inscatter = mix(air, (1.0 - v.a) * deck_horizon(), frame.weather.y);
  var c = colour * mix(1.0, v.a, k) + inscatter * k;
  if (frame.weather.z > 0.0) {
    c = mix(veil_luminance(), c, exp(-frame.weather.z * dist_m));
  }
  return c;
}

// What a white surface lit by the sun and the sky maps to before the tone curve; under a deck,
// lower: a grey day's snow is a light grey, not the sunlit white, or the flat light reads as a
// white-out where there is none.
const kWhiteKey = 0.78;
const kDeckKey = 0.6;

// One unit of light is the sun's illuminance outside the air, lx (render/night.hpp's kSunLux);
// the frame stores light at the pre-exposure's scale (`frame.world.y`), so an absolute reading
// divides it out.
const kSunLux = 128000.0;
// THE EYE AT NIGHT: under this light on white, lx, it no longer adapts all the way but makes up
// kAdaptGain decades of gain a decade darker; and the light on white no night is darker than
// (an overcast night with no moon), lx.
const kAdaptLux = 14.0;
const kAdaptGain = 0.6;
const kDarkestLux = 1e-4;

// What the sky's bright side weighs beside a level white face.
const kBrightSide = 3.2;

// THE WHITE the picture is keyed to, the sun's units: a level white Lambertian face's luminance
// under the key light and the sky, or, once the light is so low that its side of the sky outshines
// it many times over, that side's: a sunset's ground is dark under a burning sky, not grey under
// a white one. As the sun goes down past the end of twilight the eye opens to what is left, so its
// side counts less and less; the moon's never by more than half.
fn white_luminance() -> f32 {
  let sun = key_at_eye() * frame.sun.w * frame.weather.x * max(frame.sun.y, 0.0);
  let sky = sky_irradiance(vec3f(0.0, 1.0, 0.0));
  // The scene's own lights (a lava lake at night) key it when they outshine the sky and lamps.
  let level = dot((sun + sky) / PI, kLuma);
  let side = kBrightSide * (1.0 - frame.weather.y) *
             (sky_light.irradiance_up.w * frame.night_sun.w * smoothstep(-0.22, -0.01, frame.night_sun.y) +
              0.5 * sky_light.moon_up.w * frame.moon.w);
  let a = level * level;
  let b = side * side;
  return max(max(sqrt(sqrt(a * a + b * b)) + frame.time.z, frame.time.w),
             kDarkestLux * frame.world.y / (PI * kSunLux));
}

// THE EXPOSURE at `white`, a white Lambertian surface's luminance the eye is adapted to: the
// scale that maps it to kWhiteKey; under kAdaptLux on white, the eye's partial adaptation leaves
// the night darker than the day.
fn exposure_at(white: f32) -> f32 {
  var e = mix(kWhiteKey, kDeckKey, frame.weather.y) / white;
  let lux = white * PI * kSunLux / frame.world.y;
  if (lux < kAdaptLux) {
    e *= pow(lux / kAdaptLux, 1.0 - kAdaptGain);
  }
  return e;
}

// THE SKY'S EXPOSURE: the eye adapted to a white surface under this sun and sky, read off the
// sky's light (never a histogram, so it never pumps). What the eye's meter exposes at.
fn sky_exposure() -> f32 {
  return exposure_at(white_luminance());
}

// THE EXPOSURE the picture is shown at: the sky's, with the eye opened `sky_light.eye.x` stops
// past it where render/eye.hpp's pass metered a darker world than the sky lights (a hall, a
// cave); the white the eye adapts to is that much dimmer, so the night's partial adaptation still
// holds in the dark. The post pass applies it; TAA-U weighs its samples in the light it gives.
fn exposure() -> f32 {
  let open = sky_light.eye.x;
  if (open == 0.0) {
    return sky_exposure();
  }
  return exposure_at(white_luminance() * exp2(-open));
}

// THE MOON AS SEEN (sky.wgsl's disc, and the clouds' glow round it): its lit surface is hundreds
// to tens of thousands of times as bright as the snow the eye has adapted to (the more so in the
// twilight and in the dark of an eclipse), which no display holds; the eye sees it as a bright
// thing whatever its light. A brightness is drawn as it is while it is a small share of what the
// picture shows as white (a moon by day, pale in the blue), and eased toward kMoonTop of that
// white above it, so a full moon at midnight, a crescent in the twilight and the sliver left in
// an eclipse all read bright, their seas and shading multiplied on as they are.
const kMoonTop = 0.45;

// The lift a map's sky faces put on the sky after it is drawn (FrameView::sky_lift, kept in the
// flat fog's last lane), 1 none: what a disc already worked out as seen is divided by.
fn sky_lift() -> f32 {
  return max(frame.flat_fog[1].w, 1e-6);
}

fn as_seen(l: f32) -> f32 {
  let top = kMoonTop / exposure();
  let x = l / top;
  return top * select(x * (1.0 - 0.5 * x), 1.0 - exp(-x), x > 1e-3);
}

// THE RODS' SHARE of the eye's seeing at `luminance` (a radiance in white_luminance's units, so
// the light on a white face is white_luminance()): 0 over 3 lx on white (the cones), 1 under
// 0.01 lx.
fn rods_at(luminance: f32) -> f32 {
  let lux = max(luminance, 1e-30) * PI * kSunLux / frame.world.y;
  return clamp((0.5 - log2(lux) * 0.30103) / 2.5, 0.0, 1.0);
}

fn rod_share() -> f32 {
  // Under a painted sky (render/sky_paint.hpp) there is no hour, and so no night.
  if (frame.style[11].y > 0.0) {
    return 0.0;
  }
  return rods_at(white_luminance());
}

// The share of the pixel looking along `d` that the moon's disc covers, seen through the
// weather's deck and fog: 1 inside, 0 outside, over the soft edge render/sky.wgsl draws it with.
// It reads no depth, so a ridge or a cloud layer in front of the disc counts as the disc: a
// ridge there is a dark silhouette, and the cloud pass gives a cloud's own light there to the
// rods itself (render/clouds.wgsl), so neither shows it.
// Other worlds' moons (render/moons.hpp) count by the circle that bounds each.
fn on_moon(d: vec3f) -> f32 {
  var on = 0.0;
  let rad = frame.moon_light.z;
  let c = dot(d, frame.moon.xyz);
  if (rad > 0.0 && c > 0.0) {
    on = 1.0 - smoothstep(0.95, 1.0, sqrt(max(1.0 - c * c, 0.0)) / sin(rad));
  }
  for (var k = 0; k < 4; k++) {
    let o = frame.moons[k * 6];
    let ck = dot(d, o.xyz);
    if (o.w > 0.0 && ck > 0.0) {
      on = max(on, 1.0 - smoothstep(0.95, 1.0, sqrt(max(1.0 - ck * ck, 0.0)) / sin(o.w)));
    }
  }
  if (on <= 0.0) {
    return 0.0;
  }
  let clear = (1.0 - frame.weather.y) * exp(-frame.weather.z * 10000.0);
  return on * clear;
}

// NIGHT VISION: a colour as the rods see it, its luminance in a blue grey, by their share. A part
// of the picture bright enough for the cones keeps its colour however dark the scene round it:
// the share is the scene's or the pixel's own, whichever is less, so a bright star keeps its
// tint over a blue-grey night. The moon's disc (`d` the pixel's view ray) is drawn far dimmer
// than it is, as the eye sees it against the scene, but its true brightness is always the
// cones' (even an eclipse's umbra is near 1 cd/m2), so it keeps its colour: a full moon its warm
// white, an eclipse its copper red.
const kRodTint = vec3f(0.78, 0.93, 1.32);

fn rods(c: vec3f) -> vec3f {
  let s = rod_share();
  if (s <= 0.0) {
    return c;
  }
  let l = dot(c, kLuma);
  return mix(c, kRodTint * l, 0.6 * min(s, rods_at(l)));
}

// The post pass's: over the moon's disc the sky pass has already given the sky in front of it
// to the rods (render/sky.wgsl), so the disc's pixels are left as they are.
fn night_vision(c: vec3f, d: vec3f) -> vec3f {
  return mix(rods(c), c, on_moon(d));
}

