// MORPH MESHES DRAWN (render/morph.hpp): one draw a model instance, its vertices pulled by index
// from the shared buffers, its two frames blended (and the last frame's two, for its motion),
// its skin read from the atlas texel by texel with each texel's mark resolved: a tinted texel's
// colour comes off the instance's ramp at the texel's step, a glowing one lights itself, a hole
// (mark 2) is not drawn: the texel the point falls in decides, sharp or smooth. Sharp
// (the texel the point falls in) or smooth (the four nearest, each resolved, blended).
// A WARPED draw (MorphWarp: shown under 1) dissolves by render/wgsl/warp.wgsl's field, the band at
// its cut turned to ash, pinched and shimmering as its knobs say. A SEE-THROUGH draw (MorphDraw's
// alpha under 1) is one of two: DITHERED (`shade_dir.w` over 0, the share left out) drops that
// share of its pixels by a 4x4 ordered pattern shifted every frame (`see_through_gone`), which
// the temporal resolve blends (a pane's mirror, which has none, takes the share: `mirror_share`);
// BLENDED (`shade_dir.w` under 0, its alpha negated) writes its alpha for the blend pipeline,
// which lays it over what is behind it (MorphSeeThrough).
// A SHELL (MorphDraw::shell_push, `skin.z` set) is the model pushed out along its normals and one
// flat colour, no skin and no light. A SHADOW (MorphDraw::flat, `flat.w` 1) is a shell squashed
// onto a level floor, each point moved across by the lean for its height above the floor. A CUT
// draw (MorphDraw::cut, `cut.w` 1) leaves out every fragment that stood above its level. ITS OWN
// SHADOW (MorphDraw::self_shadow, `self_tile.x` a tile) darkens the shade where its own parts stand
// between a point and the shade's way: `vs_self` draws the tile, `self_lit` reads it.
// UNDER THE LIVING LIGHT (`living`, render/morph_living.hpp): a draw with a figure's number
// (`self_tile.z`, one past it) takes its light from group 3 by `relight_body` in place of `ambient`
// and `shade`, and `vs_shade` draws it into its lamps' shade tiles.
// THE MATERIAL LOOK (`material`): a skin with a normal or a surface picture
// (MorphSkin::has_material). The two go together.
#feature living
#feature material
#set plain =
#set living = living
#set material = material
#set living_material = living material
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/folded_normal.wgsl"
#include "render/wgsl/warp.wgsl"
#include "render/wgsl/flakes.wgsl"
#include "render/wgsl/relight.wgsl"
#include "render/wgsl/relight_body.wgsl"
#include "render/wgsl/skin_material.wgsl"

struct Model {
  first_vertex: u32,  // the model's frame 0, vertex 0, in vertices (a vec4u each)
  vertex_count: u32,
  first_index: u32,
  first_uv: u32,
  rect: vec4u,  // its skin in the atlas: x, y, w, h (texels)
  glow: vec4f,  // its emissive picture's strength, rgb; how much of the room it reflects
  more: vec4u,  // x: its first flake's landing triangle, in `indices` (render/assemble.hpp)
}

struct Draw {
  now_place: vec4f,  // camera-relative position, m; scale
  now_rotation: vec4f,
  last_place: vec4f,  // the last frame's, relative to this frame's eye; its scale
  last_rotation: vec4f,
  frames: vec4u,  // now a, now b, last a, last b
  blends: vec4f,  // now's share, last's share, glow, outdoor
  info: vec4u,    // model, tint row A, tint row B, 1 if smooth
  ambient: vec4f,
  shade: vec4f,  // w: the share a face turned away loses
  shade_dir: vec4f,  // w: over 0 the share the dither leaves out, under 0 the alpha negated
  warp: Warp,  // render/wgsl/warp.wgsl (MorphWarp)
  burn: vec4f,  // charred, burning, etched, seed (MorphBurn)
  // x: the model whose skin it wears (MorphDraw::skin); y: its slot + 1 (0: none); z: a shell's
  // colour, a byte a channel from bit 0, bit 24 set (0: not a shell); w: its push's bits, m
  skin: vec4u,
  // A SHADOW (MorphDraw::flat, w 1): x the floor's height from the eye, m; yz the lean (x, z) a
  // m above it
  flat: vec4f,
  // A LEVEL CUT (MorphDraw::cut, w 1): x the height from the eye above which nothing is drawn, m
  cut: vec4f,
  // ITS OWN SHADOW (MorphDraw::self_shadow): the sphere round it (its centre from the eye, its
  // radius, m); x the tile (-1: none), y the share of the shade's lit side a hidden part loses;
  // z the figure it is under the living light, plus one (0: none)
  self_box: vec4f,
  self_tile: vec4f,
  blood: array<vec4f, 12>,  // MorphBlood: a wound two: at (rest frame, m), size; run, wet, seed
}

// The alpha a blended draw is laid over at (1: a solid or dithered draw).
fn blend_alpha(d: Draw) -> f32 {
  return select(1.0, -d.shade_dir.w, d.shade_dir.w < 0.0);
}

fn is_shell(d: Draw) -> bool {
  return d.skin.z != 0u;
}

fn shell_colour(d: Draw) -> vec3f {
  return vec3f(f32(d.skin.z & 255u), f32((d.skin.z >> 8u) & 255u), f32((d.skin.z >> 16u) & 255u)) /
         255.0;
}

const kTintSteps = 16u;

@group(1) @binding(0) var<storage, read> models: array<Model>;
// A vertex: the position's float bits, then the normal folded (render/morph.hpp's fold_normal).
@group(1) @binding(1) var<storage, read> vertices: array<vec4u>;
@group(1) @binding(2) var<storage, read> uvs: array<vec2f>;
@group(1) @binding(3) var<storage, read> indices: array<u32>;
@group(1) @binding(4) var<storage, read> draws: array<Draw>;
@group(1) @binding(5) var<storage, read> ramps: array<vec4f>;
@group(1) @binding(6) var atlas: texture_2d<f32>;
@group(1) @binding(7) var slots: texture_2d_array<f32>;  // the skins worn by slot (MorphDraw::slot)
// The self-shadow tiles (render/morph.hpp's kSelfShadowTile, kSelfShadowAcross): from each
// figure's light, the depth of its parts' far sides, 0 at the lit end of its sphere.
@group(1) @binding(8) var self_atlas: texture_depth_2d;
const kSelfTile = 128u;
const kSelfAcross = 8u;

#if material
// The worn skin's pictures (render/material_maps.hpp), and the room round the eye (or a blank).
@group(2) @binding(0) var maps: texture_2d_array<f32>;
@group(2) @binding(1) var maps_sampler: sampler;
@group(2) @binding(2) var room: texture_cube<f32>;
#endif

const kSlotSize = 512u;  // render/morph.hpp's kMorphSlotSize

// The rectangle the draw's skin is read from: its worn model's in the atlas, or a whole slot.
fn skin_rect(m: Model, d: Draw) -> vec4u {
  return select(m.rect, vec4u(0u, 0u, kSlotSize, kSlotSize), d.skin.y != 0u);
}

fn skin_load(p: vec2i, d: Draw) -> vec4f {
  if (d.skin.y != 0u) {
    return textureLoad(slots, p, i32(d.skin.y - 1u), 0);
  }
  return textureLoad(atlas, p, 0);
}

fn rotate(q: vec4f, v: vec3f) -> vec3f {
  let t = 2.0 * cross(q.xyz, v);
  return v + q.w * t + cross(q.xyz, t);
}

struct Posed {
  position: vec3f,
  normal: vec3f,
}

fn posed(m: Model, a: u32, b: u32, t: f32, idx: u32) -> Posed {
  let va = vertices[m.first_vertex + a * m.vertex_count + idx];
  let vb = vertices[m.first_vertex + b * m.vertex_count + idx];
  var p: Posed;
  p.position = mix(bitcast<vec3f>(va.xyz), bitcast<vec3f>(vb.xyz), t);
  let n = mix(unfold_normal(va.w), unfold_normal(vb.w), t);
  p.normal = n / max(length(n), 1e-6);
  return p;
}

// A point (relative to the eye) laid on the shadow's floor, moved across by its height above it.
fn flatten(f: vec4f, p: vec3f) -> vec3f {
  let h = max(p.y - f.x, 0.0);
  return vec3f(p.x + f.y * h, f.x, p.z + f.z * h);
}

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) last_rel: vec3f,
  @location(2) normal: vec3f,
  @location(3) uv: vec2f,
  @location(4) @interpolate(flat) draw: u32,
  @location(5) local: vec4f,  // the point in the model's frame times its scale; along the axis, m
  @location(6) rest: vec3f,   // the point in the model's frame 0 times its scale (the blood's), m
  @location(7) stood: f32,    // its height from the eye before a shadow laid it flat (the cut's), m
}

@vertex
fn vs_main(@builtin(vertex_index) vid: u32, @builtin(instance_index) k: u32) -> VertexOut {
  let d = draws[k];
  let m = models[d.info.x];
  let idx = indices[m.first_index + vid];
  let now = posed(m, d.frames.x, d.frames.y, d.blends.x, idx);
  let last = posed(m, d.frames.z, d.frames.w, d.blends.y, idx);
  var out: VertexOut;
  var off = rotate(d.now_rotation, now.position * d.now_place.w);
  var last_off = rotate(d.last_rotation, last.position * d.last_place.w);
  if (is_shell(d)) {  // pushed out along its normals
    let push = bitcast<f32>(d.skin.w);
    off += rotate(d.now_rotation, now.normal) * push;
    last_off += rotate(d.last_rotation, last.normal) * push;
  }
  out.rel = d.now_place.xyz + warp_vertex(d.warp, frame.time.x, off);
  out.last_rel = d.last_place.xyz + warp_vertex(d.warp, frame.time.x, last_off);
  out.local = vec4f(now.position * d.now_place.w, dot(off, d.warp.b.xyz));
  out.rest = bitcast<vec3f>(vertices[m.first_vertex + idx].xyz) * d.now_place.w;
  out.stood = out.rel.y;
  if (d.flat.w > 0.0) {  // squashed onto the floor, leaning
    out.rel = flatten(d.flat, out.rel);
    out.last_rel = flatten(d.flat, out.last_rel);
  }
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  out.normal = rotate(d.now_rotation, now.normal);
  out.uv = uvs[m.first_uv + idx];
  out.draw = k;
  return out;
}

// A point (relative to the eye) in the draw's self-shadow view: across its sphere -1..1 on two
// axes square to the light, and its depth 0..1 from the sphere's lit end.
fn self_view(d: Draw, rel: vec3f) -> vec3f {
  let l = normalize(d.shade_dir.xyz);
  let up = select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(l.y) > 0.99);
  let u = normalize(cross(up, l));
  let v = cross(l, u);
  let q = (rel - d.self_box.xyz) / d.self_box.w;
  return vec3f(dot(q, u), dot(q, v), 0.5 - 0.5 * dot(q, l));
}

// ITS OWN SHADOW's tile: the posed figure seen from its light (MorphDraw::self_shadow), into the
// tile the pass's viewport sets.
@vertex
fn vs_self(@builtin(vertex_index) vid: u32, @builtin(instance_index) k: u32) ->
    @builtin(position) vec4f {
  let d = draws[k];
  let m = models[d.info.x];
  let idx = indices[m.first_index + vid];
  let now = posed(m, d.frames.x, d.frames.y, d.blends.x, idx);
  let off = rotate(d.now_rotation, now.position * d.now_place.w);
  let s = self_view(d, d.now_place.xyz + warp_vertex(d.warp, frame.time.x, off));
  return vec4f(s.xy, clamp(s.z, 0.0, 1.0), 1.0);
}

#if living
// A FIGURE SEEN FROM A LAMP (render/relight.hpp's RelightPair): one a draw of the figure a pair.
struct Cast {
  view: mat4x4f,  // a world point to the pair's tile
  who: vec4u,     // x the draw
}
@group(2) @binding(0) var<storage, read> casts: array<Cast>;

@vertex
fn vs_shade(@builtin(vertex_index) vid: u32, @builtin(instance_index) k: u32) ->
    @builtin(position) vec4f {
  let d = draws[casts[k].who.x];
  let m = models[d.info.x];
  let now = posed(m, d.frames.x, d.frames.y, d.blends.x, indices[m.first_index + vid]);
  let off = rotate(d.now_rotation, now.position * d.now_place.w);
  let rel = d.now_place.xyz + warp_vertex(d.warp, frame.time.x, off);
  return casts[k].view * vec4f(rel + frame.eye.xyz, 1.0);
}
#endif

// How lit a point is by its own figure's shade (1 open to it, down to 1 - self_tile.y behind
// another part): its depth against the tile's at the four nearest texels, blended.
fn self_lit(d: Draw, rel: vec3f, n: vec3f) -> f32 {
  if (d.self_tile.x < 0.0) {
    return 1.0;
  }
  let s = self_view(d, rel);
  let tile = u32(d.self_tile.x);
  let corner = vec2i(i32((tile % kSelfAcross) * kSelfTile), i32((tile / kSelfAcross) * kSelfTile));
  let t = (vec2f(s.x, -s.y) * 0.5 + 0.5) * f32(kSelfTile) - 0.5;
  let base = floor(t);
  let f = t - base;
  // A whisker of the sphere's depth, more where the face turns from the light (its far side
  // meets its own depth along a grazing line).
  let bias = 0.006 + 0.01 * (1.0 - clamp(dot(n, normalize(d.shade_dir.xyz)), 0.0, 1.0));
  let top = corner + vec2i(i32(kSelfTile) - 1);
  var lit = vec4f(0.0);
  for (var i = 0; i < 4; i++) {
    let p = clamp(corner + vec2i(base) + vec2i(i & 1, i >> 1), corner, top);
    lit[i] = select(0.0, 1.0, s.z <= textureLoad(self_atlas, p, 0) + bias);
  }
  let open = mix(mix(lit.x, lit.y, f.x), mix(lit.z, lit.w, f.x), f.y);
  return 1.0 - d.self_tile.y * (1.0 - open);
}

fn srgb_decode(c: vec3f) -> vec3f {
  let lo = c / 12.92;
  let hi = pow((c + 0.055) / 1.055, vec3f(2.4));
  return select(hi, lo, c <= vec3f(0.04045));
}

// A texel resolved: linear rgb, and a 1 in w when it lights itself.
fn texel(p: vec2i, d: Draw) -> vec4f {
  let c = skin_load(p, d);
  let mark = u32(round(c.a * 255.0));
  let region = mark >> 6u;
  if (region != 0u) {
    let row = select(d.info.y, d.info.z, region == 2u);
    return vec4f(ramps[row * kTintSteps + (mark & 15u)].rgb, 0.0);
  }
  return vec4f(srgb_decode(c.rgb), select(0.0, 1.0, mark == 1u));
}

fn skin_at(uv: vec2f, m: Model, d: Draw) -> vec4f {
  let r = skin_rect(m, d);
  let lo = vec2i(r.xy);
  let hi = vec2i(r.xy + r.zw) - 1;
  let at = uv * vec2f(r.zw);
  if (d.info.w == 0u) {
    return texel(clamp(lo + vec2i(floor(at)), lo, hi), d);
  }
  // Bilinear between the four nearest texels' centres, each resolved first.
  let f = at - 0.5;
  let base = vec2i(floor(f));
  let w = f - floor(f);
  let p00 = clamp(lo + base, lo, hi);
  let p11 = clamp(lo + base + 1, lo, hi);
  let a = texel(p00, d);
  let b = texel(vec2i(p11.x, p00.y), d);
  let c = texel(vec2i(p00.x, p11.y), d);
  let e = texel(p11, d);
  return mix(mix(a, b, w.x), mix(c, e, w.x), w.y);
}

// Whether the texel the point falls in is a hole (kMarkHole).
// Whether this pixel is one of the share `gone` (0..1) a see-through draw leaves out this frame: a
// 4x4 ordered threshold, the pattern shifted by the frame number so each pixel takes its turn.
fn see_through_gone(gone: f32, pixel: vec2f, frame_number: f32) -> bool {
  if (gone <= 0.0) {
    return false;
  }
  let k = u32(frame_number) % 16u;
  let p = (vec2u(pixel) + vec2u(k % 4u, k / 4u)) % 4u;
  let bayer = array<f32, 16>(0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0,
                             3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
  return (bayer[p.y * 4u + p.x] + 0.5) / 16.0 < gone;
}

fn hole_at(uv: vec2f, m: Model, d: Draw) -> bool {
  let r = skin_rect(m, d);
  let lo = vec2i(r.xy);
  let hi = vec2i(r.xy + r.zw) - 1;
  let p = clamp(lo + vec2i(floor(uv * vec2f(r.zw))), lo, hi);
  return u32(round(skin_load(p, d).a * 255.0)) == 2u;
}

// THE BURN (MorphBurn) on a texel's albedo `a` at the model-frame point `p` (m): the char's soot
// in patches spreading as it grows, its cracks glowing while it is hot; the acid's patches, eaten
// down to raw pits, their edges alight and seething with the slime still on them.
struct Burnt {
  albedo: vec3f,
  light: vec3f,  // its own, whites
};
const kCharSoot = 0.05;  // the albedo the char leaves of the skin's
fn morph_burn(b: vec4f, a: vec3f, p: vec3f, t: f32) -> Burnt {
  let q = p * 9.0 + b.w * 37.0;
  let n = warp_noise(q) * 0.65 + warp_noise(q * 2.7 + 5.3) * 0.35;
  var c = a;
  var light = vec3f(0.0);
  if (b.z > 0.0) {
    // How far inside a patch: 0 at its edge, which creeps on over the skin as the etch grows.
    let reach = 1.0 - 0.8 * b.z;
    let e = smoothstep(reach - 0.08, reach + 0.1, n);
    // Eaten: bleached at the edge, raw and dark in the pits.
    let pits = smoothstep(0.42, 0.72, warp_noise(q * 4.1 + 1.7)) * smoothstep(0.35, 1.0, e);
    // The skin's own light goes with its colour, and what is left is the acid's green.
    let grey = dot(c, vec3f(0.3, 0.6, 0.1));
    let bleach = mix(c * 0.4, vec3f(0.30, 0.42, 0.07) * (0.35 + 0.65 * grey), 0.75);
    c = mix(c, mix(bleach, vec3f(0.045, 0.030, 0.008), pits), e);
    // THE SLIME STILL ON IT (`b.y` with no char: how wet it is) runs down it in streaks and
    // seethes: cells of gas that swell and go, each on its own beat.
    if (b.x <= 0.0 && b.y > 0.0) {
      let run = warp_noise(vec3f(q.x * 2.2, q.y * 0.45 + t * 0.5, q.z * 2.2));
      let film = b.y * smoothstep(0.75 - 0.6 * b.y, 1.0 - 0.5 * b.y, 0.5 * run + 0.6 * n);
      let beat = warp_noise(q * 6.5 + vec3f(0.0, t * 1.7, t * 2.3));
      let foam = smoothstep(0.62, 0.8, beat) * film;
      let front = e * (1.0 - e) * 4.0 * b.y;  // the edge it is eating along
      c = mix(c, vec3f(0.20, 0.42, 0.04), 0.75 * film);
      c = mix(c, vec3f(0.62, 0.78, 0.30), 0.7 * foam);
      light = vec3f(0.30, 0.85, 0.06) * (0.10 * film + (0.35 + 0.5 * beat) * front);
    }
  }
  if (b.x > 0.0) {
    // The char: soot over the patches its level reaches, edged by a brown scorch.
    let reach = 1.15 - 1.1 * b.x;
    let soot = smoothstep(reach - 0.05, reach + 0.08, n);
    let scorch = smoothstep(reach - 0.2, reach, n) * (1.0 - soot);
    c = mix(c, c * vec3f(0.45, 0.32, 0.22), scorch * 0.8);
    c = mix(c, c * kCharSoot, soot);
    // The embers: the cracks of the char glowing while it is hot, flickering: a deep orange-red, a
    // few times the picture's white at their brightest.
    if (b.y > 0.0) {
      let crack = 1.0 - abs(warp_noise(q * 3.3 + vec3f(0.0, t * 0.7, 0.0)) * 2.0 - 1.0);
      let flicker = 0.6 + 0.4 * warp_noise(q * 0.8 + vec3f(t * 3.0));
      light += vec3f(1.0, 0.32, 0.06) *
               (3.0 * soot * smoothstep(0.82, 0.97, crack) * b.y * flicker);
    }
  }
  return Burnt(c, light);
}

// THE BLOOD (MorphBlood; render/morph.cpp's `wound_cover` is the CPU twin): how much of the skin at
// the rest-frame point `p` wound `k` covers: its soaked patch and the runs down from it.
fn wound_cover(d: Draw, k: u32, p: vec3f) -> f32 {
  let a = d.blood[2u * k];
  let b = d.blood[2u * k + 1u];
  let size = a.w;
  let run = b.x;
  let seed = b.z;
  let dv = p - a.xyz;
  let n = warp_noise(vec3f(p.x * 14.0 + seed * 41.0, p.y * 14.0, p.z * 14.0));
  let r = length(dv) / size;
  var cover = 1.0 - smoothstep(0.7, 1.0, r + (n - 0.5) * 0.5);
  let below = -dv.y;
  if (run > 0.0 && below > 0.0 && below < run + size * 0.3) {
    for (var j = 0; j < 2; j++) {
      let fj = f32(j);
      let share = select(0.55, 1.0, j == 0);
      let reach = run * select(0.7, 1.0, j == 0);
      let side = select(size * 0.55, 0.0, j == 0) * select(-1.0, 1.0, seed - 0.5 > 0.0);
      let wx = (warp_noise(vec3f(below * 7.0, seed * 13.0 + fj * 5.0, 1.0)) - 0.5) * size * 0.7 + side;
      let wz = (warp_noise(vec3f(below * 7.0, seed * 13.0 + fj * 5.0, 7.0)) - 0.5) * size * 0.7;
      let lat = length(vec2f(dv.x - wx, dv.z - wz));
      let width = size * 0.5 * share * (1.0 - 0.5 * clamp(below / reach, 0.0, 1.0)) + 0.004;
      var stream = 1.0 - smoothstep(width * 0.6, width, lat);
      let past = below - reach;
      let bead = width * 1.3;
      if (past > 0.0) {
        stream = 1.0 - smoothstep(bead * 0.6, bead, length(vec2f(lat, past)));
      }
      cover = max(cover, stream);
    }
  }
  return cover;
}

// The blood over a texel's albedo `a`: fresh a deep wet red, dried a near black brown.
const kWoundWet = vec3f(0.04, 0.0016, 0.0013);
const kWoundDry = vec3f(0.013, 0.0035, 0.0025);
fn morph_blood(d: Draw, a: vec3f, p: vec3f) -> vec3f {
  var c = a;
  for (var k = 0u; k < 6u; k++) {
    if (d.blood[2u * k].w <= 0.0) {
      continue;
    }
    let cover = wound_cover(d, k, p);
    if (cover > 0.0) {
      c = mix(c, mix(kWoundDry, kWoundWet, d.blood[2u * k + 1u].y), cover * 0.94);
    }
  }
  return c;
}

#if living
// Cloth, leather and worn metal, painted into one skin. Any smoother, and the room's light on a
// surface seen at a glance covers a dark skin's picture.
const kFigureRough = 0.75;
const kFigureSpec = 0.4;  // where the paint is bright; a black part gleams little
#endif

// How much of a painted skin's highlight its paint takes, 0..1: a dark part gleams little.
fn paint_gleam(paint: vec3f) -> f32 {
  return clamp(dot(paint, vec3f(0.2126, 0.7152, 0.0722)) * 6.0, 0.0, 1.0);
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,  // rg: the screen motion (uv), b: reactive (0: a solid surface)
}

#if material
// A point of the figure as its material: what it is made of there, and how it is turned.
struct Skinned {
  s: Surface,
  face: vec3f,  // the smooth surface's normal; the fine one is `n`
  n: vec3f,
  occ: f32,
  own: vec3f,  // its own light, the scene's white
  reflects: f32,  // of the room, 0..1
}

// The worn skin's pictures at a point; read before anything is left out, for the derivatives.
fn skinned(in: VertexOut, face: vec3f, m: Model) -> Skinned {
  let px = dpdx(in.rel);
  let py = dpdy(in.rel);
  let ux = dpdx(in.uv);
  let uy = dpdy(in.uv);
  let look = textureSampleGrad(maps, maps_sampler, in.uv, 0, ux, uy);
  let feel = textureSampleGrad(maps, maps_sampler, in.uv, 1, ux, uy);
  var k: Skinned;
  k.face = face;
  k.n = skin_normal(skin_unpack(feel.rg), face, px, py, ux, uy);
  k.s = Surface(srgb_decode(look.rgb), skin_rough(feel.b, dpdx(face), dpdy(face)), feel.a, 0.5,
                0.0, 0.0);
  k.occ = look.a;
  k.reflects = m.glow.w;
  if (textureNumLayers(maps) > 2u) {
    k.own = srgb_decode(textureSampleGrad(maps, maps_sampler, in.uv, 2, ux, uy).rgb) * m.glow.rgb;
  }
  return k;
}

// The light (an irradiance square to `l`) off it toward `v`: none of the highlight from behind the
// smooth surface, whatever the fine normal says.
fn skinned_lit(k: Skinned, v: vec3f, l: vec3f, e: vec3f) -> vec3f {
  let over = clamp(1.0 + 4.0 * dot(k.face, l), 0.0, 1.0);
  return e * over * surface_brdf(k.s, k.n, v, l);
}
#endif

// A PANE'S MIRROR OF THE FIGURES (render/glass.hpp's GlassMirror): places are from the frame's own
// eye as ever, while the viewer is that eye's image behind the pane, whose plane is the block's
// sixth. It shows a player's own figure whole, which their own eye sees cut, and no one behind it.
fn in_mirror() -> bool { return frame.eye_delta.w > 0.0; }

// How much of a dithered draw a pane's mirror shows: nothing blends its dots there, so the picture
// carries the share itself, multiplied into its colour (1: any other draw, or the frame's own eye).
fn mirror_share(d: Draw) -> f32 {
  return select(1.0, 1.0 - d.shade_dir.w, in_mirror() && d.shade_dir.w > 0.0);
}

// A place (from the eye) as seen from whoever looks: the eye, or its image.
fn from_viewer(rel: vec3f) -> vec3f {
  let pane = frame.planes[5];
  return select(rel, rel + pane.xyz * (2.0 * pane.w), in_mirror());
}

@fragment
fn fs_main(in: VertexOut, @builtin(front_facing) front: bool) -> FragmentOut {
  let d = draws[in.draw];
  let m = models[d.skin.x];  // only its skin's rectangle is read here
  var n = normalize(in.normal);
  if (!front) {
    n = -n;
  }
#if material
  var k = skinned(in, n, m);
#endif
  if (!in_mirror() && see_through_gone(d.shade_dir.w, in.position.xy, frame.time.y)) {
    discard;
  }
  if (d.cut.w > 0.0 && in.stood > d.cut.x && !in_mirror()) {  // above the draw's level cut
    discard;
  }
  if (in_mirror() && dot(frame.planes[5].xyz, in.rel) + frame.planes[5].w < 0.0) {
    discard;
  }
  let seen = from_viewer(in.rel);
#if !material
  if (is_shell(d)) {  // one flat colour in the scene's white, whatever the light
    var shell: FragmentOut;
    let c = shell_colour(d) * white_luminance();
    shell.colour = vec4f(haze(c, in.position.xy * frame.size.zw, length(seen)), blend_alpha(d)) *
                   mirror_share(d);
    shell.motion = vec4f(screen_motion(frame, vec4f(in.last_rel, 1.0), in.position.xy), 0.0, 0.0);
    return shell;
  }
#endif
  if (hole_at(in.uv, m, d)) {
    discard;
  }
  let burn = warp_burn(d.warp, in.local.xyz, in.local.w);
  if (burn < 0.0) {
    discard;
  }
#if material
  var s = vec4f(k.s.albedo, 0.0);
#else
  var s = skin_at(in.uv, m, d);
#endif
  var ember = vec3f(0.0);
  if (any(d.burn.xyz > vec3f(0.0))) {
    let burnt = morph_burn(d.burn, s.rgb, in.local.xyz, frame.time.x);
    s = vec4f(burnt.albedo, s.w);
    ember = burnt.light;
  }
  if (d.blood[0].w > 0.0) {
    s = vec4f(morph_blood(d, s.rgb, in.rest), s.w);
  }
  let y = in.rel.y + frame.eye.y;
  let outdoor = d.blends.w;
#if material
  k.s.albedo = s.rgb;
  k.s.spec *= mix(paint_gleam(s.rgb), 1.0, k.reflects);
  let v = -normalize(seen);
  // What it reflects (`other`): the room where the game drew one round the eye, else the light it
  // stands in and outdoors the sky's.
  let ray = reflect(-v, k.n);
  var c: vec3f;
  var other: vec3f;
#if living
  let figure = d.self_tile.z > 0.0;
#else
  let figure = false;
#endif
  if (figure) {
#if living
    let who = u32(d.self_tile.z) - 1u;
    let turn = relight_turn(in.position.xy);
    var sum = relight_body_lamps(who, k.s, in.rel + frame.eye.xyz, k.face, k.n, v, turn);
    sum.diffuse += relight_room(relight.bodies[who], k.n) * ((1.0 - k.s.metal) * k.occ);
    sum = relight_eye_to(sum, 1.0);
    let shown = relight.sizes_c.z * white_luminance();
    c = (s.rgb * sum.diffuse + sum.specular) * shown;
    other = relight_room(relight.bodies[who], ray) * shown;
#endif
  } else {
    let l = normalize(d.shade_dir.xyz + vec3f(0.0, 1e-6, 0.0));
    let open = self_lit(d, in.rel, k.face);
    let unit = select(1.0, PI * white_luminance(), d.ambient.w > 0.5);
    // Light from everywhere (the draw's ambient less what a face turned away loses, the sky's) and
    // light from one way (the shade, the sun).
    let turned = d.shade.rgb * (d.shade.w * min(dot(k.n, l), 0.0));
    let even = max(d.ambient.rgb + turned, vec3f(0.0)) * unit;
    c = s.rgb / PI * (1.0 - k.s.metal) * (even + outdoor * sky_irradiance(k.n)) * k.occ;
    c += skinned_lit(k, v, l, d.shade.rgb * (unit * open));
    if (outdoor > 0.0) {
      c += skinned_lit(k, v, frame.sun.xyz, sun_light_open(y) * outdoor);
    }
    other = d.ambient.rgb * (unit / PI * room_shape(ray.y, k.s.rough));
    if (outdoor > 0.0) {
      let up = normalize(vec3f(ray.x, max(ray.y, 0.02), ray.z));
      let blur = smoothstep(0.2, 0.75, k.s.rough);
      other += mix(sky_luminance(up), sky_irradiance(up) / PI, blur) * outdoor;
    }
  }
  c += local_lights(k.s, in.rel, k.n, v, in.position.xyz);
  let nv = max(dot(k.n, v), 1e-4);
  c += room_along(room, linear_clamp, in.rel, ray, k.s.rough, other, 16.0 * white_luminance()) *
       env_brdf(surface_f0(k.s), k.s.rough, nv) *
       (skin_seen(k.occ, k.s.rough, nv, ray, k.face) * k.reflects);
  c += k.own * (d.blends.z * white_luminance());
#else
  let sun = sun_light_open(y) * max(dot(n, frame.sun.xyz), 0.0);
  // Toward the light it gains the shade; turned away it loses `shade.w` of it (MorphDraw::shade_back).
  let toward = dot(n, d.shade_dir.xyz);
  // Its lit side loses what its own parts hide of the light (MorphDraw::self_shadow); the room's
  // bounce (ambient) and the far side's loss stay.
  let open = self_lit(d, in.rel, n);
  var own = d.ambient.rgb + d.shade.rgb * (open * max(toward, 0.0) + d.shade.w * min(toward, 0.0));
  if (d.ambient.w > 0.5) {
    own = own * (PI * white_luminance());  // in the scene's white (MorphDraw::light_in_white)
  }
  let light = outdoor * (sun + sky_irradiance(n)) + own;
#if living
  var c: vec3f;
  if (d.self_tile.z > 0.0) {
    var skin = matte(s.rgb);
    skin.rough = kFigureRough;
    skin.spec = kFigureSpec * paint_gleam(s.rgb);
    let turn = relight_turn(in.position.xy);
    let sum = relight_body(u32(d.self_tile.z) - 1u, skin, in.rel + frame.eye.xyz, n,
                           -normalize(seen), turn);
    c = (s.rgb * (sum.diffuse * relight.sizes_c.z + s.w * d.blends.z) +
         sum.specular * relight.sizes_c.z) * white_luminance();
  } else {
    c = s.rgb / PI * light + s.rgb * (s.w * d.blends.z * white_luminance());
  }
#else
  var c = s.rgb / PI * light + s.rgb * (s.w * d.blends.z * white_luminance());
#endif
  // The lamps on its skin (a torch carried past, a muzzle's flash), on a matte face.
  c += local_lights(matte(s.rgb), in.rel, n, -normalize(seen), in.position.xyz);
#endif
  c += ember * white_luminance();  // the burn's own light
  c = warp_shade(d.warp, c, burn);
  let gone = 1.0 - clamp(d.warp.a.x, 0.0, 1.0);
  var out: FragmentOut;
  out.colour = vec4f(haze(c, in.position.xy * frame.size.zw, length(seen)), blend_alpha(d)) *
               mirror_share(d);
  let reactive = select(0.0, 1.0, gone > 0.0);
  out.motion = vec4f(screen_motion(frame, vec4f(in.last_rel, 1.0), in.position.xy), reactive, 0.0);
  return out;
}

// THE FLAKES of a draw built from pieces (MorphWarp::flakes, wgsl/flakes.wgsl): six vertices a
// flake, opaque, lit as the figure is where they fly.
struct FlakeOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) last_rel: vec3f,
  @location(2) @interpolate(flat) normal: vec3f,
  @location(3) @interpolate(flat) albedo: vec3f,
  @location(4) @interpolate(flat) glow: vec3f,
  @location(5) @interpolate(flat) draw: u32,
}

@vertex
fn vs_flake(@builtin(vertex_index) vid: u32, @builtin(instance_index) k: u32) -> FlakeOut {
  let d = draws[k];
  let m = models[d.info.x];
  let i = vid / 6u;
  var out: FlakeOut;
  out.position = vec4f(0.0, 0.0, -1.0, 1.0);  // none
  out.draw = k;
  let tri = indices[m.more.x + flake_pick(d.warp, i)];
  let share = flake_weights(d.warp, i);
  var now = vec3f(0.0);
  var last = vec3f(0.0);
  var n = vec3f(0.0);
  var uv = vec2f(0.0);
  for (var c = 0u; c < 3u; c++) {
    let idx = indices[m.first_index + 3u * tri + c];
    let p = posed(m, d.frames.x, d.frames.y, d.blends.x, idx);
    now += p.position * share[c];
    n += p.normal * share[c];
    last += posed(m, d.frames.z, d.frames.w, d.blends.y, idx).position * share[c];
    uv += uvs[m.first_uv + idx] * share[c];
  }
  let off = rotate(d.now_rotation, now * d.now_place.w);
  let field = warp_field(d.warp, now * d.now_place.w, dot(off, d.warp.b.xyz));
  let u = flake_left(d.warp, field);
  if (u <= 0.0 || u >= 1.0 || (d.cut.w > 0.0 && d.now_place.y + off.y > d.cut.x)) {
    return out;
  }
  n = rotate(d.now_rotation, normalize(n + vec3f(0.0, 1e-5, 0.0)));
  // One wind a figure, level and a little from above.
  let compass = 6.2832 * fract(d.warp.a.w * 0.618);
  let wind = normalize(vec3f(cos(compass), 0.35, sin(compass)));
  let middle = flake_path(d.warp, i, u, wind);
  let centre = d.now_place.xyz + off + middle;
  let lens = length(vec3f(frame.view_proj[0][1], frame.view_proj[1][1], frame.view_proj[2][1]));
  let far = (frame.view_proj * vec4f(centre, 1.0)).w;
  let chip = middle +
             flake_corner(d.warp, i, vid % 6u, u, n, flake_least(1.3, far, lens, frame.size.y));
  out.rel = d.now_place.xyz + off + chip;
  out.last_rel = d.last_place.xyz + rotate(d.last_rotation, last * d.last_place.w) + chip;
  out.normal = flake_normal(d.warp, i, u, n);
  out.albedo = flake_albedo(d.warp, u, skin_at(uv, models[d.skin.x], d).rgb);
  out.glow = flake_glow(d.warp, i, u);
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  return out;
}

@fragment
fn fs_flake(in: FlakeOut) -> FragmentOut {
  let d = draws[in.draw];
  if (in_mirror() && dot(frame.planes[5].xyz, in.rel) + frame.planes[5].w < 0.0) {
    discard;
  }
  if (!in_mirror() && see_through_gone(d.shade_dir.w, in.position.xy, frame.time.y)) {
    discard;
  }
  let seen = from_viewer(in.rel);
  var n = in.normal;
  if (dot(n, seen) > 0.0) {
    n = -n;
  }
  var own = d.ambient.rgb + d.shade.rgb * max(dot(n, d.shade_dir.xyz), 0.0);
  if (d.ambient.w > 0.5) {
    own = own * (PI * white_luminance());
  }
  let sun = sun_light_open(in.rel.y + frame.eye.y) * max(dot(n, frame.sun.xyz), 0.0);
  var c = in.albedo / PI * (d.blends.w * (sun + sky_irradiance(n)) + own);
#if living
  if (d.self_tile.z > 0.0) {
    var sum: RelightSum;
    sum.diffuse = relight_room(relight.bodies[u32(d.self_tile.z) - 1u], n);
    c = in.albedo * relight_eye(sum).diffuse * (relight.sizes_c.z * white_luminance());
  }
#endif
  c += local_lights(matte(in.albedo), in.rel, n, -normalize(seen), in.position.xyz);
  c += in.glow * white_luminance();
  var out: FragmentOut;
  out.colour = vec4f(haze(c, in.position.xy * frame.size.zw, length(seen)), 1.0) * mirror_share(d);
  out.motion = vec4f(screen_motion(frame, vec4f(in.last_rel, 1.0), in.position.xy), 1.0, 0.0);
  return out;
}
