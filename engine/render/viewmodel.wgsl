// THE VIEW-MODEL PASS (render/viewmodel.hpp): the held weapon, its vertices pulled by index from
// the shared buffers, its two frames blended, placed into the view's frame by its placement and
// projected by its own lens into its own depth range; lit per pixel as viewmodel::shade_held
// lights it (the ambient from above a little more than below, a wrapped Lambert and a Blinn
// highlight from the probe's direct light and each light the game kept, the floor), with the
// frame's sun through its shadow maps and its sky by the draw's outdoor share, and the frame's
// clustered lamps, all in the held unit (1: a white surface lit white), then put on the HDR target
// at the held white. `fs_resolved` writes the same resolved as viewmodel::resolve does. A draw
// short of whole (its warp, render/wgsl/warp.wgsl) dissolves along the held frame's axis.
// A draw that dips into a liquid (flag 8) goes through `vs_wet` and `fs_wet`: what is under the
// liquid's level is lifted and wavered as the surface bends the sight of it, lit as seen through
// the water, and every pixel whose ray crosses the surface takes a depth in front of the surface.
// A cloaked draw (`fs_cloak`, `fs_cloak_wet`) is clear, rippling glass over the finished world.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/folded_normal.wgsl"
#include "render/wgsl/warp.wgsl"
#include "render/wgsl/flakes.wgsl"
#include "render/wgsl/sun_shadow.wgsl"
#include "render/wgsl/skin_material.wgsl"
// THE MATERIAL LOOK: a model whose skin has a normal or a surface picture, lit by its fine normals,
// roughness, metalness and occlusion, reflecting the room (viewmodel::shade_material's twin).
#feature material
#set material = material

struct HeldModel {
  at: vec4u,    // the model's frame 0, vertex 0; its vertex count; its first
                // index; its first attribute
  rect: vec4u,  // its skin in the atlas: x, y, w, h (texels); w 0: no skin, a colour a vertex
  more: vec4u,  // its first triangle's flag; a material's own light's strength (three floats' bits)
  picks: vec4u,  // x: its first flake's landing triangle, in `indices` (render/assemble.hpp)
}

struct HeldDraw {
  now: array<vec4f, 3>,   // the placement's rows: the held frame into the view's
  last: array<vec4f, 3>,  // a frame ago
  lens: vec4f,            // 1 / tan(x / 2), 1 / tan(y / 2), the gun's near plane, the depth floor
  // frame a, frame b, model, flags (1: lamps, 2: hide the flame, 4: the hands, 8: a liquid)
  info: vec4u,
  mix: vec4f,             // the frames' share, outdoor, white (lx; 0: the eye's), floor
  ambient: vec4f,         // rgb; gloss
  direct: vec4f,          // rgb; shininess
  toward: vec4f,          // view, unit; the held lights' count
  right: vec4f,           // the view's right (camera-relative world); the lens ratio
  up: vec4f,              // and its up; the lift, in NDC (the gun raised over a status bar)
  forward: vec4f,         // and its forward; 1 - the opacity (a ghost's dither)
  // the light's roll-off: knee, most (viewmodel::tone_held); the cloak's share, its falter
  tone: vec4f,
  lights: array<vec4f, 16>,  // a light: at (view), range; rgb, radius
  warp: Warp,                // the held frame's: its axis in the held frame
  // The liquid the gun dips into (render/viewmodel.hpp's HeldLiquid): its level over the eye (m;
  // the eye over it: below 0), its waves' rise, the ripples' reach, the view's near plane (m)
  liquid: vec4f,
  liquid_c: vec4f,     // the beam's attenuation, /m; the share of the surface's picture kept
  liquid_kd: vec4f,    // daylight's by depth, /m; the waterline's brightness
  liquid_veil: vec4f,  // the water's own light (the held unit); the bend
  liquid_through: vec4f,  // the share of each colour the surface lets through; the shimmer
  liquid_at: vec4f,       // the eye's x and z within a metre; the model's reach, held z, m
  moved: vec4f,       // the game's set move of the gun (view, m), which an anchored vertex stays out of
  last_moved: vec4f,  // a frame ago
}

@group(1) @binding(0) var<storage, read> models: array<HeldModel>;
@group(1) @binding(1) var<storage, read> vertices: array<vec4u>;  // the position's bits, the folded normal
@group(1) @binding(2) var<storage, read> attrs: array<vec4f>;
@group(1) @binding(3) var<storage, read> indices: array<u32>;
@group(1) @binding(4) var<storage, read> flags: array<u32>;
@group(1) @binding(5) var<storage, read> draws: array<HeldDraw>;
@group(1) @binding(6) var atlas: texture_2d<f32>;
@group(1) @binding(7) var behind: texture_2d<f32>;  // the finished world (the cloak's alone)
@group(2) @binding(0) var<uniform> shadow: SunShadow;
@group(2) @binding(1) var shadow_maps: texture_depth_2d_array;
@group(2) @binding(2) var shadow_cmp: sampler_comparison;
#if material
// The model's pictures (render/material_maps.hpp), and the room round the eye (or a blank).
@group(3) @binding(0) var maps: texture_2d_array<f32>;
@group(3) @binding(1) var maps_sampler: sampler;
@group(3) @binding(2) var room: texture_cube<f32>;
#endif

const kWrap = 0.25;  // viewmodel/light.cpp's
const kKnee = 0.8;   // viewmodel/raster.cpp's resolve
const kGhostGlow = vec3f(0.05, 0.065, 0.085);  // a ghost's own light, the held unit (a white's 1)

fn place(m: array<vec4f, 3>, p: vec3f, w: f32) -> vec3f {
  let h = vec4f(p, w);
  return vec3f(dot(m[0], h), dot(m[1], h), dot(m[2], h));
}

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) view: vec3f,       // the point in the view's frame, m
  @location(1) last_view: vec3f,  // the same a frame ago
  @location(2) normal: vec3f,     // view
  @location(3) attr: vec3f,       // uv, or the colour
  @location(4) @interpolate(flat) draw: u32,
  @location(5) held: vec3f,  // the point in the held frame, m (the warp's)
}

fn held_vertex(vid: u32, k: u32) -> VertexOut {
  let d = draws[k];
  let m = models[d.info.z];
  // A mirrored gun (lens.x below 0) takes each triangle's corners the other way round, so the
  // faces the flip turned keep their front for the culling.
  let corner = vid % 3u;
  let turned = select(vid, vid - corner + (3u - corner) % 3u, d.lens.x < 0.0);
  let idx = indices[m.at.z + turned];
  let va = vertices[m.at.x + d.info.x * m.at.y + idx];
  let vb = vertices[m.at.x + d.info.y * m.at.y + idx];
  let pa = bitcast<vec3f>(va.xyz);
  let pb = bitcast<vec3f>(vb.xyz);
  // A vertex of the model's own flash (flag 1) behind the eye in one frame and in front in the
  // other is frame b's, never slid out of the gun (viewmodel/held.hpp's pose_frames, the CPU's same
  // rule); between two frames that both show it, it blends with the barrel.
  let tri = flags[m.more.x + vid / 3u];
  let crosses = (pa.z < 0.0) != (pb.z < 0.0);
  let share = select(d.mix.x, 1.0, (tri & 1u) != 0u && crosses && d.mix.x > 0.0);
  let pos = mix(pa, pb, share);
  let nb = mix(unfold_normal(va.w), unfold_normal(vb.w), share);
  var out: VertexOut;
  let attr = attrs[m.at.w + idx];  // w: the anchor (viewmodel::HeldModel::anchor)
  out.view = place(d.now, pos, 1.0) - d.moved.xyz * attr.w;
  out.last_view = place(d.last, pos, 1.0) - d.last_moved.xyz * attr.w;
  out.normal = place(d.now, nb / max(length(nb), 1e-6), 0.0);
  out.attr = attr.xyz;
  out.draw = k;
  out.held = pos;
  // The gun's own lens and the frame's jitter; depth near / z (reversed, infinite far), which the
  // viewport squeezes into the gun's range.
  let p = out.view;
  let jitter = vec2f(2.0 * frame.jitter.z, -2.0 * frame.jitter.w);
  // The view's shift (FrameView::shift_y) raises the gun with the world it is drawn over.
  let lift = vec2f(0.0, d.up.w);
  out.position = vec4f(p.xy * d.lens.xy + (jitter + lift) * p.z, d.lens.z, p.z);
  // The model's own flash (flag 1) and the hands holding it (flag 2), each clipped away when the
  // draw hides it (info.w 2 and 4).
  if (((d.info.w >> 1u) & 3u & tri) != 0u) {
    out.position = vec4f(0.0, 0.0, -1.0, 1.0);
  }
  return out;
}

@vertex
fn vs_main(@builtin(vertex_index) vid: u32, @builtin(instance_index) k: u32) -> VertexOut {
  return held_vertex(vid, k);
}

fn to_view(d: HeldDraw, w: vec3f) -> vec3f {
  return vec3f(dot(w, d.right.xyz), dot(w, d.up.xyz), dot(w, d.forward.xyz));
}

fn to_world(d: HeldDraw, v: vec3f) -> vec3f {
  return d.right.xyz * v.x + d.up.xyz * v.y + d.forward.xyz * v.z;
}

// Where a point of the gun is seen in the world, from the eye: moved across onto its screen ray
// (the gun's lens is not the view's).
fn seen_at(d: HeldDraw, p: vec3f) -> vec3f {
  return to_world(d, vec3f(p.xy * d.right.w, p.z));
}

// ── Through a liquid's surface ──

const kRippleFull = 0.03;  // m under the level by which the ripples waver a point in full
const kRippleRate = 5.0;   // rad/s
const kRippleDown = 90.0;  // rad a metre of depth
const kRippleAlong = 40.0; // rad a metre along the gun

struct WetOut {
  @builtin(position) position: vec4f,
  @location(0) view: vec3f,
  @location(1) last_view: vec3f,
  @location(2) normal: vec3f,
  @location(3) attr: vec3f,
  @location(4) @interpolate(flat) draw: u32,
  @location(5) held: vec3f,
  @location(6) under: f32,  // m under the liquid's level where the point truly is (over it: < 0)
}

// The dry vertex, then what is under the level seen from over it moved as the surface bends the
// sight of it: lifted by a share of its depth (the kink of a stick stood in a pool) and wavered
// sideways by the ripples, by nothing at the waterline so the gun stays whole across it.
@vertex
fn vs_wet(@builtin(vertex_index) vid: u32, @builtin(instance_index) k: u32) -> WetOut {
  let base = held_vertex(vid, k);
  let d = draws[k];
  var out: WetOut;
  out.position = base.position;
  out.view = base.view;
  out.last_view = base.last_view;
  out.normal = base.normal;
  out.attr = base.attr;
  out.draw = base.draw;
  out.held = base.held;
  let under = d.liquid.x - seen_at(d, base.view).y;
  out.under = under;
  let tri = flags[models[d.info.z].more.x + vid / 3u];
  let hidden = ((d.info.w >> 1u) & 3u & tri) != 0u;
  if (d.liquid.x < 0.0 && under > 0.0 && !hidden) {
    let wave = sin(kRippleRate * frame.time.x + kRippleDown * under + kRippleAlong * base.held.z);
    let side = d.liquid.z * min(under / kRippleFull, 1.0) * wave;
    // The world's up in the view's frame, and the view's own right.
    let shift = to_view(d, vec3f(0.0, 1.0, 0.0)) * (d.liquid_veil.w * under) + vec3f(side, 0.0, 0.0);
    let bent = vec3f(shift.xy / d.right.w, shift.z);
    out.view = base.view + bent;
    out.last_view = base.last_view + bent;
    let p = out.view;
    let jitter = vec2f(2.0 * frame.jitter.z, -2.0 * frame.jitter.w);
    let lift = vec2f(0.0, d.up.w);
    out.position = vec4f(p.xy * d.lens.xy + (jitter + lift) * p.z, d.lens.z, p.z);
  }
  return out;
}

fn srgb_decode(c: vec3f) -> vec3f {
  let lo = c / 12.92;
  let hi = pow((c + 0.055) / 1.055, vec3f(2.4));
  return select(hi, lo, c <= vec3f(0.04045));
}

fn power(x: f32, n: i32) -> f32 {
  var r = 1.0;
  var b = x;
  var e = n;
  loop {
    if (e <= 0) {
      break;
    }
    if ((e & 1) != 0) {
      r *= b;
    }
    b *= b;
    e = e >> 1u;
  }
  return r;
}

// viewmodel::light_falloff.
fn falloff(dist: f32, range_m: f32, radius_m: f32) -> f32 {
  if (range_m <= 0.0 || dist >= range_m) {
    return 0.0;
  }
  let q = dist / range_m;
  let q4 = q * q * q * q;
  let w = (1.0 - q4) * (1.0 - q4);
  return w / (dist * dist + radius_m * radius_m);
}

struct Shade {
  diffuse: vec3f,
  specular: vec3f,
#if material
  surface: Surface,
  face: vec3f,  // the smooth surface's normal, under the fine one
#endif
}

fn add_light(s: ptr<function, Shade>, dir: vec3f, rgb: vec3f, n: vec3f, v: vec3f, d: HeldDraw) {
  let nl = dot(n, dir);
  let wrap = (nl + kWrap) / (1.0 + kWrap);
  if (wrap <= 0.0) {
    return;
  }
  (*s).diffuse += rgb * wrap;
#if material
  // The held unit's 1 is a white face lit white: PI of irradiance.
  let over = clamp(1.0 + 4.0 * dot((*s).face, dir), 0.0, 1.0);
  (*s).specular += rgb * (PI * over) * surface_specular((*s).surface, n, v, dir);
#else
  let h = normalize(dir + v);
  let nh = dot(n, h);
  var spec = 0.0;
  if (nl > 0.0 && nh > 0.0) {
    spec = d.ambient.w * power(nh, i32(d.direct.w)) * nl;
  }
  (*s).specular += rgb * spec;
#endif
}

// The radiance (frame units) of a white surface the held unit's 1 lights.
fn held_white(d: HeldDraw) -> f32 {
  if (d.mix.z > 0.0) {
    return d.mix.z * frame.world.y / (kSunLux * PI);
  }
  return white_luminance();
}

// The pixel in the held unit: the surface's colour times its light, or a glowing texel's own.
// viewmodel::tone_held: past the knee the brightest channel eases toward `most` and every channel
// (the highlight's too) is scaled with it, so a lamp beside the gun never washes it out to white.
// Returns that scale.
fn tone(s: ptr<function, Shade>, knee: f32, most: f32) -> f32 {
  let m = max((*s).diffuse.r, max((*s).diffuse.g, (*s).diffuse.b));
  if (!(most > knee) || !(m > knee)) {
    return 1.0;
  }
  let e = m - knee;
  let k = (knee + e / (1.0 + e / (most - knee))) / m;
  (*s).diffuse *= k;
  (*s).specular *= k;
  return k;
}

// The skin at `uv` (0..1, wrapped) in its atlas rectangle `rect`: the texel it falls in, or
// (`filtered`) between the four nearest texels' centres, wrapping round the skin's edges.
fn skin_texel(rect: vec4u, uv: vec2f, filtered: bool) -> vec4f {
  let size = vec2i(rect.zw);
  let at = uv * vec2f(rect.zw);
  if (!filtered) {
    let t = clamp(vec2i(at), vec2i(0), size - 1);
    return textureLoad(atlas, vec2i(rect.xy) + t, 0);
  }
  let f = at - 0.5;
  let base = vec2i(floor(f));
  let w = f - floor(f);
  let p0 = (base % size + size) % size;
  let p1 = (p0 + 1) % size;
  let o = vec2i(rect.xy);
  let a = textureLoad(atlas, o + p0, 0);
  let b = textureLoad(atlas, o + vec2i(p1.x, p0.y), 0);
  let c = textureLoad(atlas, o + vec2i(p0.x, p1.y), 0);
  let e = textureLoad(atlas, o + p1, 0);
  return mix(mix(a, b, w.x), mix(c, e, w.x), w.y);
}

// Beside it `held_spark`: of that light, the lamps' highlights and the glow, which a cloaked gun
// keeps; the room a metal mirrors all over is not among them.
var<private> held_spark: vec3f;

fn held_colour(in: VertexOut) -> vec3f {
  let d = draws[in.draw];
  let m = models[d.info.z];
  let p = in.view;
  let v = normalize(-p);
  var s: Shade;
#if material
  // The pictures, and the fine normal's frame from the neighbouring pixels.
  let px = dpdx(p);
  let py = dpdy(p);
  let ux = dpdx(in.attr.xy);
  let uy = dpdy(in.attr.xy);
  let face = normalize(in.normal);
  let nx = dpdx(face);
  let ny = dpdy(face);
  let look = textureSampleGrad(maps, maps_sampler, in.attr.xy, 0, ux, uy);
  let feel = textureSampleGrad(maps, maps_sampler, in.attr.xy, 1, ux, uy);
  let base = srgb_decode(look.rgb);
  let occ = look.a;
  let n = skin_normal(skin_unpack(feel.rg), face, px, py, ux, uy);
  let rough = skin_rough(feel.b, nx, ny);
  s.surface = Surface(base, rough, feel.a, 0.5, 0.0, 0.0);
  s.face = face;
  s.diffuse = d.ambient.rgb * ((0.8 + 0.2 * n.y) * occ);
#else
  var base = in.attr;
  var shine = 1.0;
  if (m.rect.z > 0u) {
    let c = skin_texel(m.rect, fract(in.attr.xy), (d.info.w & 16u) != 0u);
    base = srgb_decode(c.rgb);
    if (c.a > 0.75) {
      held_spark = base;
      return base;
    }
    shine = clamp(c.a * (255.0 / 127.0), 0.0, 1.0);  // metal shines, wood only takes the light
  }
  let n = normalize(in.normal);
  s.diffuse = d.ambient.rgb * (0.8 + 0.2 * n.y);
#endif
  s.specular = vec3f(0.0);
  add_light(&s, d.toward.xyz, d.direct.rgb, n, v, d);
  let count = u32(d.toward.w);
  for (var i = 0u; i < count; i++) {
    let at = d.lights[2u * i];
    let rgb = d.lights[2u * i + 1u];
    let to = at.xyz - p;
    let a = falloff(length(to), at.w, rgb.w);
    if (a > 0.0) {
      add_light(&s, normalize(to), rgb.rgb * a, n, v, d);
    }
  }
  // The frame's light, from irradiance (frame units) into the held unit.
  let per = 1.0 / (PI * held_white(d));
  let rel = to_world(d, p);
  let nw = to_world(d, n);
  let outdoor = d.mix.y;
  if (outdoor > 0.0) {
    // The sun's shadow where the gun is seen: the point moved across onto its screen ray.
    let seen = to_world(d, vec3f(p.xy * d.right.w, p.z));
    let lit = sun_shadow(shadow, shadow_maps, shadow_cmp, seen, nw, in.position.xy, frame.time.y);
    let sun = sun_light_open(rel.y + frame.eye.y) * (lit * outdoor * per);
    add_light(&s, to_view(d, frame.sun.xyz), sun, n, v, d);
#if material
    s.diffuse += sky_irradiance(nw) * (outdoor * per * occ);
#else
    s.diffuse += sky_irradiance(nw) * (outdoor * per);
#endif
  }
  if ((d.info.w & 1u) != 0u && light_grid.info.x > 0u) {
    // The cluster the gun's pixel looks into, at the gun's depth along the view.
    let cell = light_grid.cells[cluster_index(vec3f(in.position.xy, light_grid.grid.z / p.z))];
    for (var k = 0u; k < cell.y; k++) {
      var l: vec3f;
      let e = lamp_irradiance(light_grid.refs[cell.x + k], rel, &l);
      add_light(&s, to_view(d, l), e * per, n, v, d);
    }
  }
#if material
  s.diffuse = max(s.diffuse, vec3f(d.mix.w * occ));
  // What it reflects: the room where the game drew one round the eye, else the light round the gun
  // and outdoors the sky's.
  let white = held_white(d);
  let ray = reflect(-v, n);
  let way = to_world(d, ray);
  var other = max(d.ambient.rgb * room_shape(ray.y, rough), vec3f(d.mix.w)) * white;
  if (outdoor > 0.0) {
    let up = normalize(vec3f(way.x, max(way.y, 0.02), way.z));
    let blur = smoothstep(0.2, 0.75, rough);
    other += mix(sky_luminance(up), sky_irradiance(up) / PI, blur) * outdoor;
  }
  let lit = room_along(room, linear_clamp, to_world(d, vec3f(p.xy * d.right.w, p.z)), way, rough,
                       other, 16.0 * white);
  let nv = max(dot(n, v), 1e-4);
  let seen = skin_seen(occ, rough, nv, ray, face);
  let lamps = s.specular;
  s.specular += lit / white * env_brdf(surface_f0(s.surface), rough, nv) * seen;
  let toned = tone(&s, d.tone.x, d.tone.y);
  var own = vec3f(0.0);
  if (textureNumLayers(maps) > 2u) {
    let glow = textureSampleGrad(maps, maps_sampler, in.attr.xy, 2, ux, uy).rgb;
    own = srgb_decode(glow) * bitcast<vec3f>(m.more.yzw);
  }
  held_spark = lamps * toned + own;
  return base * (1.0 - feel.a) * s.diffuse + s.specular + own;
#else
  s.diffuse = max(s.diffuse, vec3f(d.mix.w));
  tone(&s, d.tone.x, d.tone.y);
  held_spark = s.specular * shine;
  return base * s.diffuse + s.specular * shine;
#endif
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,  // rg: the screen motion (uv), b: reactive (0: a solid surface)
}

// A ghost's own light, in step with how see-through it is (full from half see-through), so a
// ghost fading to solid loses it smoothly.
fn ghost_glow(d: HeldDraw) -> vec3f {
  return kGhostGlow * clamp(d.forward.w * 2.0, 0.0, 1.0);
}

// A ghost's screen door: interleaved gradient noise, moved each frame so the history averages it.
fn ghost_cut(d: HeldDraw, pixel: vec2f) -> bool {
  if (d.forward.w <= 0.0) {
    return false;
  }
  let p = pixel + 5.588238 * (frame.time.y % 64.0);
  let n = fract(52.9829189 * fract(dot(p, vec2f(0.06711056, 0.00583715))));
  return n < d.forward.w;
}

// Where the point was a frame ago through the gun's lens, unjittered; `fresh`: the mask at rest.
fn held_motion(d: HeldDraw, q: vec3f, pixel: vec2f, fresh: f32) -> vec4f {
  let was = vec2f(q.x * d.lens.x / q.z * 0.5 + 0.5, 0.5 - (q.y * d.lens.y / q.z + d.up.w) * 0.5);
  let reactive = select(fresh, 1.0, d.warp.a.x < 1.0);
  return vec4f(pixel * frame.size.zw - frame.jitter.zw - was, reactive, 0.0);
}

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  let d = draws[in.draw];
  if (ghost_cut(d, in.position.xy)) {
    discard;
  }
  let burn = warp_burn(d.warp, in.held, dot(in.held, d.warp.b.xyz));
  if (burn < 0.0) {
    discard;
  }
  var out: FragmentOut;
  var colour = held_colour(in);
  colour += ghost_glow(d);  // a ghost reads in the dark: a cool light of its own
  out.colour = vec4f(warp_shade(d.warp, colour * held_white(d), burn), 1.0);
  out.motion = held_motion(d, in.last_view, in.position.xy, 0.0);
  return out;
}

// ── Cloaked: a gun turned to clear glass (render/viewmodel.hpp's HeldDraw::cloak) ──

const kCloakOwn = 0.24;     // the share of the gun's own colours kept
const kCloakMost = 0.35;    // but at most this share of the brightness of the world behind it
const kCloakBright = 0.8;   // and of its highlights and glowing parts
const kCloakBend = 0.04;    // how far its edges bend the sight of the world, of the picture's height
const kCloakSpread = 0.12;  // the bend's difference from red to green and from green to blue
const kCloakRipple = 0.09;  // the ripples' tilt of the surface
const kCloakFront = 0.2;    // the sweep's soft front, of its whole way
// The least share of each new frame the history takes: the gun stands still on the screen while the
// world behind it moves.
const kCloakFresh = 0.35;

// How far the pixel at `held` has turned to glass: the sweep up the gun from the arms to the
// muzzle, its front uneven; and, faltering, patches of the gun that show for a moment (x). y: how
// near the sweep's front it is.
fn cloak_share(d: HeldDraw, held: vec3f) -> vec2f {
  let along = clamp((held.z - d.liquid_at.z) / max(d.liquid_at.w - d.liquid_at.z, 1e-3), 0.0, 1.0);
  let at = 0.75 * along + 0.25 * warp_noise(held * 24.0);
  let turned = smoothstep(0.0, kCloakFront, d.tone.z * (1.0 + kCloakFront) - at);
  let t = frame.time.x;
  let patches = warp_noise(held * 13.0 + vec3f(0.0, 0.7 * t, -2.3 * t));
  let beat = warp_noise(vec3f(6.5 * t, 3.7, 1.9));
  let lost = smoothstep(0.5, 0.75, 0.5 * patches + 0.5 * beat);
  let near = 4.0 * turned * (1.0 - turned);
  return vec2f(turned * (1.0 - 0.7 * d.tone.w * lost), near * near * near);
}

// The surface's normal the glass bends by (view, unit): the fine one where there is a picture.
fn cloak_normal(in: VertexOut) -> vec3f {
  let face = normalize(in.normal);
#if material
  let ux = dpdx(in.attr.xy);
  let uy = dpdy(in.attr.xy);
  let feel = textureSampleGrad(maps, maps_sampler, in.attr.xy, 1, ux, uy);
  return skin_normal(skin_unpack(feel.rg), face, dpdx(in.view), dpdy(in.view), ux, uy);
#else
  return face;
#endif
}

// The world behind at `uv`; past the picture's edge the sight turns back into it.
fn cloak_behind(uv: vec2f) -> vec3f {
  return textureSampleLevel(behind, linear_clamp, 1.0 - abs(1.0 - abs(uv)), 0.0).rgb;
}

// The pixel turned to glass by `share` (`cloak_share`), frame units; `own`: the gun's own light
// there, the same. What is behind it, bent toward the edges and by ripples that climb the gun, a colour a little apart
// from the next; over that a share of the gun itself, most of its highlights; and along its edges
// what they mirror: the room.
fn cloak_over(d: HeldDraw, in: VertexOut, normal: vec3f, own: vec3f, share: vec2f) -> vec3f {
  let white = held_white(d);
  let v = normalize(-in.view);
  let t = frame.time.x;
  let h = in.held;
  let wave = vec3f(sin(61.0 * h.z - 2.3 * t + 17.0 * h.y) + sin(37.0 * h.y + 1.7 * t),
                   sin(53.0 * h.z - 1.9 * t - 23.0 * h.x) + sin(41.0 * h.x - 1.3 * t), 0.0);
  let n = normalize(normal + kCloakRipple * wave);
  let edge = 1.0 - clamp(dot(n, v), 0.0, 1.0);
  // The gun's side to side on the screen (a mirrored one's is the other way), down the picture.
  let across = vec2f(n.x * sign(d.lens.x) * frame.size.y * frame.size.z, -n.y);
  let uv = in.position.xy * frame.size.zw;
  // Outward, so a round part squeezes the world into it. Inward it would be a magnifier: a narrow
  // tube would stretch one patch of wall over all of itself, and look like painted metal.
  let bend = across * (kCloakBend * (0.3 + 0.7 * edge));
  let through = vec3f(cloak_behind(uv + bend * (1.0 - kCloakSpread)).r, cloak_behind(uv + bend).g,
                      cloak_behind(uv + bend * (1.0 + kCloakSpread)).b);
  // What the surface mirrors: the world on that side of it, and the light round the gun.
  let ray = reflect(-v, n);
  var round = max(d.ambient.rgb * room_shape(ray.y, 0.2), vec3f(d.mix.w)) * white;
  round += sky_irradiance(to_world(d, ray)) * (d.mix.y / PI);
#if material
  round = room_along(room, linear_clamp, seen_at(d, in.view), to_world(d, ray), 0.2, round,
                     16.0 * white);
#endif
  var beside = cloak_behind(uv + 0.25 * across);
  // Held back near white: a lamp mirrored in small coils would be a scatter of sparks.
  round /= 1.0 + dot(round, kLuma) / white;
  beside /= 1.0 + 2.0 * dot(beside, kLuma) / white;
  // A thin line of light where the surface turns quickly from one pixel to the next: its outline
  // and its bevels, never a broad face that happens to be seen along itself.
  let face = normalize(in.normal);
  let turn = length(vec2f(length(dpdx(face)), length(dpdy(face))));
  let facing = abs(dot(face, v));
  let outline = 1.0 - smoothstep(0.5, 2.5, facing / max(fwidth(facing), 1e-4));
  let line = 0.8 * smoothstep(0.03, 0.55, turn) + 0.6 * outline * smoothstep(0.004, 0.05, turn);
  // Brightest where it mirrors the light the gun stands in, and never still along its length.
  let lit = 0.35 + 0.65 * pow(clamp(0.5 + 0.5 * dot(ray, d.toward.xyz), 0.0, 1.0), 3.0);
  let play = 0.75 + 0.25 * sin(34.0 * h.z + 19.0 * h.y - 2.6 * t);
  // Its colours part as they do in a soap film, slowly along the gun.
  let phase = 1.6 * edge + 0.12 * (wave.x + wave.y) + 2.2 * h.z;
  let film = 0.5 + 0.5 * cos(2.0 * PI * (phase + vec3f(0.0, 0.33, 0.67)));
  let tint = mix(vec3f(0.8, 1.0, 1.15), 1.7 * film, 0.35);
  let spark = min(held_spark * white, own);
  let bright = smoothstep(0.5, 2.0, dot(spark, kLuma) / white);
  // The rest of its light, the brightest held back: polished brass in a lit room would stay solid.
  let body = (own - spark) / (1.0 + dot(own - spark, kLuma) / white);
  // And, with the room's broad sheen, never so strong that it hides what is behind it: before a dim
  // wall a quarter of lit brass is brighter than the wall, and the part would look solid.
  var kept = kCloakOwn * (body + spark) + tint * round * (0.05 * pow(edge, 3.0));
  let over = dot(kept, kLuma) / (kCloakMost * dot(through, kLuma) + 0.001 * white);
  kept /= sqrt(1.0 + over * over);
  var glass = (1.0 - kCloakOwn) * through * (1.0 - 0.35 * edge * edge) + kept;
  glass += spark * ((kCloakBright - kCloakOwn) * bright);
  glass += tint * (beside * (0.2 * pow(edge, 4.0)) +
                   (0.7 * round + 0.6 * beside) * (line * lit * play));
  let mirrored = max(round, beside);
  // The front of the sweep, a line of the room's light.
  return mix(own, glass, share.x) + share.y * 0.4 * (mirrored + 0.04 * white);
}

@fragment
fn fs_cloak(in: VertexOut) -> FragmentOut {
  let d = draws[in.draw];
  let normal = cloak_normal(in);
  if (ghost_cut(d, in.position.xy)) {
    discard;
  }
  let burn = warp_burn(d.warp, in.held, dot(in.held, d.warp.b.xyz));
  if (burn < 0.0) {
    discard;
  }
  let share = cloak_share(d, in.held);
  let own = (held_colour(in) + ghost_glow(d)) * held_white(d);
  var out: FragmentOut;
  out.colour = vec4f(warp_shade(d.warp, cloak_over(d, in, normal, own, share), burn), 1.0);
  out.motion = held_motion(d, in.last_view, in.position.xy, kCloakFresh * share.x);
  return out;
}

// The gun's light (the held unit) where it is under the level and the eye over it, seen through
// the water: the daylight lost down to its depth, the beam's loss along the sight's way back up
// through the water with the water's own veil in its place, and the share the surface lets
// through. At the level, either side of it, the bright line of the water climbing the gun.
fn wet_colour(d: HeldDraw, dry: vec3f, under: f32, pixel: f32, p: vec3f, up: f32) -> vec3f {
  if (d.liquid.x >= 0.0) {
    return dry;  // the eye is under too: the view under water fogs the gun with the rest
  }
  var c = dry;
  let seen = seen_at(d, p);
  if (under > 0.0) {
    let down = max(-normalize(seen).y, 0.15);
    let path = min(under / down, 4.0);
    let beam = exp(-d.liquid_c.rgb * path);
    // The ripples' light: bright lines where three trains of them meet, whole cycles a metre so
    // the eye's place within one (liquid_at) keeps them still on the gun as the player walks;
    // on what faces up, and by nothing at the waterline.
    let w = (seen.xz + d.liquid_at.xy) * (2.0 * PI);
    let t = frame.time.x;
    let n = (sin(8.0 * w.x + 3.0 * w.y + 2.1 * t) + sin(7.0 * w.y - 5.0 * w.x - 1.7 * t) +
             sin(3.0 * w.x - 9.0 * w.y + 2.6 * t)) / 3.0;
    let lines = pow(1.0 - abs(n), 4.0) - 0.3;
    let play = 1.0 + 2.0 * d.liquid_through.w * lines * max(up, 0.0) * min(under / kRippleFull, 1.0);
    c = c * play * beam * exp(-d.liquid_kd.rgb * under) * d.liquid_through.rgb +
        d.liquid_veil.rgb * (1.0 - beam);
  }
  let wide = max(0.004, 1.5 * pixel);
  let band = 1.0 - smoothstep(0.0, wide, abs(under));
  let light = d.ambient.rgb + vec3f(d.mix.y);
  return c + band * d.liquid_kd.w * (c + 0.15 * light);
}

// The depth of a wet draw's pixel: where its ray crosses the liquid's surface (lifted toward the
// eye by its waves' rise), in front of the surface's own depth there, by the share of the range
// left over it, so the gun keeps its own order and the world nearer than the surface still
// covers it. A ray that never meets the surface keeps the dry depth.
fn wet_depth(d: HeldDraw, depth: f32, p: vec3f) -> f32 {
  let ray = seen_at(d, p);
  var level = d.liquid.x;
  if (level < 0.0) {
    level = min(level + d.liquid.y, -0.001);
  } else {
    level = max(level - d.liquid.y, 0.001);
  }
  if (ray.y * level <= 0.0) {
    return depth;
  }
  let at = p.z * level / ray.y;  // the crossing's depth along the view, m
  let surface = clamp(1.05 * d.liquid.w / max(at, 1e-5), 0.0, 0.98);
  return depth + surface * (1.0 - depth);
}

struct WetFragment {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
  @builtin(frag_depth) depth: f32,
}

fn dry_part(in: WetOut) -> VertexOut {
  var v: VertexOut;
  v.position = in.position;
  v.view = in.view;
  v.last_view = in.last_view;
  v.normal = in.normal;
  v.attr = in.attr;
  v.draw = in.draw;
  v.held = in.held;
  return v;
}

// Under the level, seen from over it, a share of the surface's own picture stays over the gun
// (the pipeline blends by 1 less this): its glitter and the sky in it.
fn surface_kept(d: HeldDraw, under: f32, pixel: f32) -> f32 {
  if (d.liquid.x >= 0.0) {
    return 0.0;
  }
  return d.liquid_c.w * smoothstep(0.0, max(0.004, 1.5 * pixel), under);
}

@fragment
fn fs_wet(in: WetOut) -> WetFragment {
  let pixel = fwidth(in.under);  // m of depth a pixel
  let d = draws[in.draw];
  if (ghost_cut(d, in.position.xy)) {
    discard;
  }
  let burn = warp_burn(d.warp, in.held, dot(in.held, d.warp.b.xyz));
  if (burn < 0.0) {
    discard;
  }
  let v = dry_part(in);
  var out: WetFragment;
  var colour = wet_colour(d, held_colour(v), in.under, pixel, in.view, to_world(d, normalize(in.normal)).y);
  colour += ghost_glow(d);
  out.colour = vec4f(warp_shade(d.warp, colour * held_white(d), burn), 1.0 - surface_kept(d, in.under, pixel));
  out.motion = held_motion(d, in.last_view, in.position.xy, 0.0);
  out.depth = wet_depth(d, in.position.z, in.view);
  return out;
}

// Both at once. The glass shows the surface itself, which is in the world behind it, so nothing of
// it is kept over the glass a second time.
@fragment
fn fs_cloak_wet(in: WetOut) -> WetFragment {
  let pixel = fwidth(in.under);
  let d = draws[in.draw];
  let v = dry_part(in);
  let normal = cloak_normal(v);
  if (ghost_cut(d, in.position.xy)) {
    discard;
  }
  let burn = warp_burn(d.warp, in.held, dot(in.held, d.warp.b.xyz));
  if (burn < 0.0) {
    discard;
  }
  let share = cloak_share(d, in.held);
  let lit = wet_colour(d, held_colour(v), in.under, pixel, in.view, to_world(d, normalize(in.normal)).y);
  let own = (lit + ghost_glow(d)) * held_white(d);
  var out: WetFragment;
  out.colour = vec4f(warp_shade(d.warp, cloak_over(d, v, normal, own, share), burn),
                     1.0 - surface_kept(d, in.under, pixel) * (1.0 - share.x));
  out.motion = held_motion(d, in.last_view, in.position.xy, kCloakFresh * share.x);
  out.depth = wet_depth(d, in.position.z, in.view);
  return out;
}

// viewmodel::resolve at an exposure of 1: the roll-off past the knee, then the sRGB curve.
@fragment
fn fs_resolved(in: VertexOut) -> @location(0) vec4f {
  if (ghost_cut(draws[in.draw], in.position.xy)) {
    discard;
  }
  var c = held_colour(in);
  c += ghost_glow(draws[in.draw]);
  let e = max(c - kKnee, vec3f(0.0));
  c = select(c, kKnee + e / (1.0 + e / (1.0 - kKnee)), c > vec3f(kKnee));
  c = clamp(c, vec3f(0.0), vec3f(1.0));
  let lo = 12.92 * c;
  let hi = 1.055 * pow(c, vec3f(1.0 / 2.4)) - 0.055;
  return vec4f(select(hi, lo, c <= vec3f(0.0031308)), 1.0);
}

// THE FLAKES a gun is built from (MorphWarp::flakes, wgsl/flakes.wgsl): six vertices a flake. They
// come in from ahead of the eye, to its right and from below, never past it.
struct FlakeOut {
  @builtin(position) position: vec4f,
  @location(0) view: vec3f,
  @location(1) last_view: vec3f,
  @location(2) @interpolate(flat) normal: vec3f,
  @location(3) @interpolate(flat) albedo: vec3f,
  @location(4) @interpolate(flat) glow: vec3f,
  @location(5) @interpolate(flat) draw: u32,
}

@vertex
fn vs_flake(@builtin(vertex_index) vid: u32, @builtin(instance_index) k: u32) -> FlakeOut {
  let d = draws[k];
  let m = models[d.info.z];
  let i = vid / 6u;
  var out: FlakeOut;
  out.position = vec4f(0.0, 0.0, -1.0, 1.0);  // none
  out.draw = k;
  let tri = indices[m.picks.x + flake_pick(d.warp, i)];
  if ((flags[m.more.x + tri] & (1u | ((d.info.w >> 1u) & 3u))) != 0u) {
    return out;  // the flash is never built; the hands only where they are drawn
  }
  let share = flake_weights(d.warp, i);
  var held = vec3f(0.0);
  var n = vec3f(0.0);
  var attr = vec4f(0.0);
  for (var c = 0u; c < 3u; c++) {
    let idx = indices[m.at.z + 3u * tri + c];
    let va = vertices[m.at.x + d.info.x * m.at.y + idx];
    let vb = vertices[m.at.x + d.info.y * m.at.y + idx];
    held += mix(bitcast<vec3f>(va.xyz), bitcast<vec3f>(vb.xyz), d.mix.x) * share[c];
    n += mix(unfold_normal(va.w), unfold_normal(vb.w), d.mix.x) * share[c];
    attr += attrs[m.at.w + idx] * share[c];
  }
  let u = flake_left(d.warp, warp_field(d.warp, held, dot(held, d.warp.b.xyz)));
  if (u <= 0.0 || u >= 1.0) {
    return out;
  }
  n = normalize(place(d.now, n + vec3f(0.0, 1e-5, 0.0), 0.0));
  let middle = flake_path(d.warp, i, u, normalize(vec3f(0.35, -0.25, 0.9)));
  let landed = place(d.now, held, 1.0) - d.moved.xyz * attr.w;
  let far = max(landed.z + middle.z, d.lens.z);
  let chip = middle +
             flake_corner(d.warp, i, vid % 6u, u, n, flake_least(1.3, far, d.lens.y, frame.size.y));
  out.view = landed + chip;
  out.last_view = place(d.last, held, 1.0) - d.last_moved.xyz * attr.w + chip;
  out.normal = flake_normal(d.warp, i, u, n);
  var skin = attr.rgb;
  if (m.rect.z > 0u) {
    skin = srgb_decode(skin_texel(m.rect, fract(attr.xy), false).rgb);
  }
  out.albedo = flake_albedo(d.warp, u, skin);
  out.glow = flake_glow(d.warp, i, u);
  let p = out.view;
  let jitter = vec2f(2.0 * frame.jitter.z, -2.0 * frame.jitter.w);
  out.position = vec4f(p.xy * d.lens.xy + (jitter + vec2f(0.0, d.up.w)) * p.z, d.lens.z, p.z);
  return out;
}

@fragment
fn fs_flake(in: FlakeOut) -> FragmentOut {
  let d = draws[in.draw];
  if (ghost_cut(d, in.position.xy)) {
    discard;
  }
  var n = in.normal;
  if (dot(n, in.view) > 0.0) {
    n = -n;
  }
  var light = d.ambient.rgb * (0.8 + 0.2 * n.y) + d.direct.rgb * max(dot(n, d.toward.xyz), 0.0);
  let count = u32(d.toward.w);
  for (var i = 0u; i < count; i++) {
    let to = d.lights[2u * i].xyz - in.view;
    let rgb = d.lights[2u * i + 1u];
    light += rgb.rgb * (falloff(length(to), d.lights[2u * i].w, rgb.w) * max(dot(n, normalize(to)), 0.0));
  }
  light += sky_irradiance(to_world(d, n)) * (d.mix.y / (PI * held_white(d)));
  var out: FragmentOut;
  out.colour = vec4f(in.albedo * max(light, vec3f(d.mix.w)) * held_white(d) +
                     in.glow * white_luminance(), 1.0);
  let q = in.last_view;
  let was = vec2f(q.x * d.lens.x / q.z * 0.5 + 0.5, 0.5 - (q.y * d.lens.y / q.z + d.up.w) * 0.5);
  out.motion = vec4f(in.position.xy * frame.size.zw - frame.jitter.zw - was, 1.0, 0.0);
  return out;
}
