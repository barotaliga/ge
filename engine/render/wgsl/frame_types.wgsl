// The per-frame block every pass reads: render/frame.hpp's `FrameUniforms`, field for field.
// Positions are CAMERA-RELATIVE (world minus `eye.xyz`) in every matrix; depth is reversed-z
// with an infinite far plane (1 at the near plane, 0 at infinity).

struct Frame {
  // camera-relative world -> clip, jittered
  view_proj: mat4x4f,
  // clip -> camera-relative world, jittered
  inv_view_proj: mat4x4f,
  // the last frame's camera-relative world -> clip, unjittered
  prev_view_proj: mat4x4f,
  // world xyz (m); w: the eye's altitude over the sea, km
  eye: vec4f,
  // unit direction toward the key light; w: its illuminance, pre-exposed
  sun: vec4f,
  // render width, height, 1/width, 1/height
  size: vec4f,
  // seconds, frame number, the lamps' light the eye adapted to (a white
  time: vec4f,
                           // face's luminance, the frame's units: render/view.hpp's lamp_lux), the
                           // scene's own light the eye adapts to (pre-exposed: FrameView::adapt_cd)
  // y = 0's altitude over the sea (km), the pre-exposure (light's stored
  world: vec4f,
                           // scale), the moon's direct light while the sun keys, 1: the haze is the moon's
  // the frustum: left, right, bottom, top, near (and one zero)
  planes: array<vec4f, 6>,
  // this eye minus the last frame's, m
  eye_delta: vec4f,
  // the sub-pixel offset: render pixels (x right, y down), then uv
  jitter: vec4f,
  // the sun's pass, the deck's cover, the fog's extinction (1/m), the hidden
  weather: vec4f,
  // rgb: the deck's tint times its light; w: its grey overhead over the horizon's
  deck: vec4f,
  // unit direction toward the moon; w: its illuminance, pre-exposed
  moon: vec4f,
  // the lit surface's luminance, the earthlit part's, the angular radius, 1 if the key
  moon_light: vec4f,
  // unit direction toward the real sun; w: its illuminance, pre-exposed
  night_sun: vec4f,
  // the dark sky's zenith luminance, its light, the sidereal angle, latitude
  night: vec4f,
  // the cloud's layers drawn, the share of the march's steps, 1 if spread, the stamp
  cloud_info: vec4f,
  // six a layer (render/clouds.hpp's `cloud_rows`)
  clouds: array<vec4f, 24>,
  // the moon's north pole (world); w: the umbra's angular radius
  moon_pole: vec4f,
  // toward its 0 N 0 E; w: the penumbra's angular radius
  moon_prime: vec4f,
  // toward its 0 N 90 E; w: the disc's brightest light under the shadow
  moon_east: vec4f,
  // toward the Earth's shadow's axis; w: the albedo map's scale
  moon_shadow: vec4f,
  // x, y: the reach's mist: where it begins and where it closes, m (0: none);
  mist: vec4f,
                           // z: the rain's drops of 2 mm and more landing a m^2 a
                           // second; w: their mean size, mm
  // the wet ground: the film's share, the puddles' share; the snow's
  wet: vec4f,
                           // cover on what faces up; a lightning flash's light over the open sky
  // The sky's style (render/sky_style.hpp's `style_rows`): 0 the Rayleigh scales, the dust's;
  // 1 the dust's absorption scales, the ozone's; 2 the sun's disc's tint, its size; 3 toward the
  // second sun, its brightness; 4 its tint, its size; 5 toward the planet, its angular radius;
  // 6 its tint, the ring's outer radius; 7 the nebula's first tint, its strength; 8 its second
  // tint, its size; 9 the glow's colour, its height; 10 the ring's tilt, the stars by day, the
  // dust's asymmetry, its scale height (km); 11 x: no horizon (`floating`), y: a painted sky (sky_paint.wgsl).
  style: array<vec4f, 12>,
  // Other worlds' moons (render/moons.hpp's kMaxMoons, kMoonRows a moon): 0 toward it, its drawn
  // angular radius (0: none); 1 its north pole, its kind; 2 its 0 N 0 E, its surface's luminance
  // at its phase, pre-exposed; 3 its tint, Lambert's share; 4 its semi-axes against the longest,
  // its dents; 5 its haze.
  moons: array<vec4f, 24>,
  // the fog in areas (render/fog.hpp): its range (m; 0: none), its slices, one over
  // all the texture's; the living fog's behind them (render/living_fog.hpp): its slices squared
  // over its range (1/m; 0: none)
  fog: vec4f,
  // The sea of fog in the valleys (render/valley_fog.hpp): 0 its top over the eye (m), its
  // extinction (1/m; 0 none), its edge (m), its wave (m); 1 one over the noise's tile (1/m), the
  // noise's offset at the eye (x, z), its albedo.
  valley: array<vec4f, 2>,
  // THE LIGHTNING (render/view.hpp's `flash_rows`, read by render/wgsl/flash.wgsl): x the lamps
  // lit; two rows a lamp: where (world m) and its reach (m); its light (4 pi candela over the
  // sun's lux, pre-exposed) and the optical depth out of its cloud.
  flash_info: vec4f,
  flashes: array<vec4f, 8>,
  // THE FLAT FOG (render/view.hpp's `FlatFog`): 0 its colour (linear, a white face's share), its
  // density (1/m; 0 none); 1 its share over the sky, its alpha, its bias.
  flat_fog: array<vec4f, 2>,
}

// THE MOTION a surface at camera-relative `rel` (w = 1; w = 0 for a direction at infinity) made
// since the last frame, in uv (this frame's unjittered uv minus the last frame's), from the pixel
// it lands on (`frag`, a fragment's position.xy).
fn screen_motion(f: Frame, rel: vec4f, frag: vec2f) -> vec2f {
  let prev = f.prev_view_proj * (rel + vec4f(f.eye_delta.xyz * rel.w, 0.0));
  let prev_uv = vec2f(prev.x / prev.w * 0.5 + 0.5, 0.5 - prev.y / prev.w * 0.5);
  let uv = frag * f.size.zw - f.jitter.zw;
  return uv - prev_uv;
}

const PI = 3.14159265358979;

// The camera-relative direction through a pixel's uv (0,0 top left .. 1,1 bottom right).
fn view_ray(f: Frame, uv: vec2f) -> vec3f {
  let ndc = vec2f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
  let p = f.inv_view_proj * vec4f(ndc, 1.0, 1.0);
  return normalize(p.xyz / p.w);
}
