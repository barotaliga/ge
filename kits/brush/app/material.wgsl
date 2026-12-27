// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in WGSL in this engine's structure, names and number rules.
//
// ONE STAGE OF A MATERIAL (kits/brush/app/material_draw.hpp): a 46 map's surfaces drawn the
// way the classic renderer drew them, in display space, a stage a draw. The vertex stage works
// out what that renderer worked out a vertex on the CPU (the stage's colour as bytes, each
// layer's texture coordinates and their moves); the fragment stage is its fixed-function
// combine: the colour times the first layer, the second layer multiplied or added in, the alpha
// test. Blending, depth and culling are the pipeline's. A material's deforms move the vertex
// first; a fog volume's cover is a layer's coordinates (the fog's own pass) or a fade of the
// stage's colour.
//
// A draw's record is its instance number: `records[instance]` (material_scene.hpp's
// StageRecord, the same bytes).
//
// ge:summary One stage of a 46 map's material: colour rule, coordinate moves, two-layer combine
// ge:keywords material stage wgsl quality-0 classic-picture tcmod turbulence environment
// ge:keywords alpha-test combine modulate add stage-record deform wave bulge fog fog-pass
// ge:keywords moving-light light-blob
// ge:skill brush render

// A stage's colour is a display value, 1 its white: what the warp's edge is measured in.
fn white_luminance() -> f32 {
  return 1.0;
}

// A mesh's first stage lit as what it is made of (material_surface.wgsl), over a frame that keeps
// light: only in the draw of a scene that has such a material.
#feature surface
// The stages a mesh's light falls on, under the living light in place of the light grid's
// (material_living.wgsl): in the draws of a mesh that stands in it, group 3 its tables.
#feature living
#set plain =
#set surface = surface
#set living = living
#set living_surface = living surface

const PI = 3.14159265358979;

#include "render/wgsl/warp.wgsl"
#include "render/wgsl/surface.wgsl"
#include "render/wgsl/relight.wgsl"
#include "render/wgsl/relight_body.wgsl"
#include "render/wgsl/figure_skin.wgsl"
#include "brush/app/material_surface.wgsl"
#include "brush/app/material_living.wgsl"

struct DistanceFog {
  colour: vec4f,  // rgb the fog's, w its density a map unit (exponential)
  span: vec4f,    // x its form (0 none, 1 linear, 2 exponential), y its start, z 1 over its length,
                  // w the measure: 0 from the eye, 1 straight ahead
};
struct Frame {
  clip: mat4x4f,  // map units to clip space
  eye: vec4f,     // the eye, map units
  keep: vec4f,    // drawn where dot(place, keep.xyz) - keep.w is not negative
  // Played over a frame that keeps light (material_over.hpp): x 1 (0: the classic picture, the
  // rest unread), y what the display multiplies the finished classic frame by, z the share of
  // that frame's white a display value of 1 stands for, w the lift's gain (what is there under
  // added light); its depth is 1 at the near plane.
  over: vec4f,
  // Over such a frame, its flat fog (material_draw.hpp's `MaterialView::flat_fog`): rgb its
  // colour as a share of the frame's white, w its density a map unit (0: none); and x its share
  // over the sky, y its alpha, z its bias.
  flat_fog: vec4f,
  flat_more: vec4f,
  // And its fog in areas (render/fog.hpp's froxel volume, `fog_volume`): x the last slice's far
  // edge in metres (0: none), y the slices, z metres a map unit, w their share of the volume's
  // depth; `screen` 1 over the frame's width and height, the volume's column read at the pixel's
  // place on it.
  area: vec4f,
  screen: vec4f,
  // And its flat fog where it is a living one (render/living_fog.hpp), whose slices lie behind the
  // areas' in that volume: x theirs, y 1 over all the volume's, z the living ones' squared over
  // how far they reach in map units (0: the one colour), w the lift its sky's slice is divided by.
  living: vec4f,
  // The classic picture's distance fog (distance_fog.hpp): the air's, then the sky's own (over a
  // frame that keeps light the second's colour alone is read).
  distance: array<DistanceFog, 2>,
};
@group(0) @binding(0) var<uniform> frame: Frame;

struct Move {
  m: vec4f,
  shift: vec2f,
  kind: u32,
  pad: u32,
};
struct Layer {
  moves: array<Move, 4>,
  s_axis: vec4f,
  t_axis: vec4f,
  coords: u32,
  pad0: u32,
  pad1: u32,
  pad2: u32,
};
struct Fog {
  distance: vec4f,
  depth: vec4f,
  eye_depth: f32,
  fade: u32,
  outside: u32,
  // How the draw gives way to the frame's flat fog (`flat_fogged`); in the classic picture 5 and
  // 6 the distance fog it takes, the air's or the sky's own (`distance_fogged`).
  flat: u32,
};
struct Deform {
  v: vec4f,
  turn: f32,
  kind: u32,
  cycle: u32,
  down: u32,
};
// A mesh played on the GPU (material_morph.hpp's StageMorph): the grid's light on it, and its
// two frames' rows less the surface's first vertex, the older frame's share, and how (0 its own
// vertices, 1 the newer frame alone, 2 the two blended).
struct Morph {
  toward: vec4f,
  ambient: vec4f,
  directed: vec4f,
  ambient_bytes: vec4f,
  offsets: vec4u,
};
struct Record {
  add: vec4f,
  sign: vec4f,
  scale: vec4f,
  alpha_mode: u32,
  alpha_test: u32,
  combine: u32,
  range: f32,
  at_far: u32,
  unfloored: u32,
  over: u32,  // what the colour is to a frame that keeps light (OverColour's number)
  light: u32,  // 1: a moving light's draw, layer 0's s_axis its place and radius
  place: array<vec4f, 3>,  // the model's place: a row a map axis
  eye: vec4f,              // the eye in the model's own space
  fog: Fog,
  deforms: array<Deform, 3>,
  layers: array<Layer, 2>,
  morph: Morph,
  // Coming into being (material_scene.hpp's `warp`): the warp in the map's axes;
  // `warp_from` the point its sweep is measured from, its `w` the metres a map unit.
  warp: Warp,
  warp_from: vec4f,
  // A figure's burns (material_scene.hpp's `burn`): charred, embers, etched, seed; all 0 none.
  burn: vec4f,
  rise: vec4f,  // alpha modes 3 and 4, deform 5: the way up in the map, w the modes' upper bound
};
@group(0) @binding(1) var<storage, read> records: array<Record>;
// 1 x 1: red is the white of the frame played over (its luminance for a display value of 1).
@group(0) @binding(2) var frame_white: texture_2d<f32>;
// The frame under a draw over it, as it stood before the first stage that reads it (1 x 1: none
// read, so such a stage gives its colour as light).
@group(0) @binding(3) var frame_under: texture_2d<f32>;
// The models played on the GPU: a vertex a frame, its place then its direction.
@group(0) @binding(4) var<storage, read> morph_frames: array<f32>;
// The fog in areas of the frame played over: in-scatter (rgb) and transmittance (a) from the eye
// out to each slice (1 x 1 x 1 and unread when there is none).
@group(0) @binding(5) var fog_volume: texture_3d<f32>;
@group(0) @binding(6) var fog_sampler: sampler;
// The noise's tables (lattice_noise.hpp's LatticeNoise), four numbers a row.
struct Noise {
  value: array<vec4f, 64>,
  order: array<vec4u, 64>,
};
@group(0) @binding(7) var<uniform> noise: Noise;

@group(1) @binding(0) var first_picture: texture_2d<f32>;
@group(1) @binding(1) var first_sampler: sampler;
@group(1) @binding(2) var second_picture: texture_2d<f32>;
@group(1) @binding(3) var second_sampler: sampler;

struct VertexIn {
  @location(0) pos: vec3f,
  @location(1) st: vec2f,
  @location(2) lm: vec2f,
  @location(3) nrm: vec3f,
  @location(4) rgba: vec4f,
  @builtin(instance_index) record: u32,
  @builtin(vertex_index) vertex: u32,
};
struct VertexOut {
  @builtin(position) clip: vec4f,
  @location(0) colour: vec4f,
  @location(1) uv0: vec2f,
  @location(2) uv1: vec2f,
  @location(3) @interpolate(flat) record: u32,
  @location(4) kept: f32,
  // Map units from the eye (1e30: the sky, at the far plane); in a distance fog, by its measure.
  @location(5) far: f32,
  // The warp's place: the point in the mesh's own frame (m), and how far along the sweep (m).
  @location(6) warp_at: vec4f,
#if surface
  @location(7) nrm: vec3f,  // the mesh's own frame
#endif
#if living
  @location(8) at: vec3f,   // the point and its normal in the engine's axes, m
  @location(9) way: vec3f,
#endif
};

// The sine table read at `place` turns of a wave: 1024 steps, the fraction of a step dropped
// toward zero, the last step closing the circle.
fn table_sine(place: f32) -> f32 {
  let step = i32(place * 1024.0) & 1023;
  return sin(f32(step) * (6.283185307179586 / 1023.0));
}

// A wave table read at `place` turns: Cycle's numbers (1 sine, 2 square, 3 triangle, 4 saw,
// 5 the saw falling).
fn table_value(cycle: u32, place: f32) -> f32 {
  let step = i32(place * 1024.0) & 1023;
  if (cycle == 1u) {
    return sin(f32(step) * (6.283185307179586 / 1023.0));
  }
  if (cycle == 2u) {
    return select(-1.0, 1.0, step < 512);
  }
  if (cycle == 3u) {
    let in_half = step % 512;
    let up = select(1.0 - f32(in_half - 256) / 256.0, f32(in_half) / 256.0, in_half < 256);
    return select(-up, up, step < 512);
  }
  if (cycle == 4u) {
    return f32(step) / 1024.0;
  }
  if (cycle == 5u) {
    return 1.0 - f32(step) / 1024.0;
  }
  return 0.0;
}

// The noise at a whole point of (x, y, z, t), -1 .. 1: lattice_noise.hpp's walk, the time first.
fn noise_order(at: i32) -> i32 {
  let i = u32(at) & 255u;
  return i32(noise.order[i >> 2u][i & 3u]);
}
fn noise_point(p: vec4i) -> f32 {
  let i = u32(noise_order(p.x + noise_order(p.y + noise_order(p.z + noise_order(p.w)))));
  return noise.value[i >> 2u][i & 3u];
}

// The same between the whole points: each of the sixteen round `at` by how near it is.
fn noise_at(at: vec4f) -> f32 {
  let low = floor(at);
  let part = at - low;
  var sum = 0.0;
  for (var corner = 0u; corner < 16u; corner++) {
    let step = vec4u(corner, corner >> 1u, corner >> 2u, corner >> 3u) & vec4u(1u);
    let near = mix(1.0 - part, part, vec4f(step));
    sum += noise_point(vec4i(low) + vec4i(step)) * near.x * near.y * near.z * near.w;
  }
  return sum;
}

// The length's inverse as the CPU blend takes it: a guess made on the bits, one Newton step.
fn quick_inverse_root(v: f32) -> f32 {
  let guess = bitcast<f32>(0x5f3759df - (bitcast<i32>(v) >> 1u));
  let half = v * 0.5;
  return guess * (1.5 - half * guess * guess);
}

fn morph_row(row: u32) -> array<vec3f, 2> {
  let at = row * 6u;
  return array<vec3f, 2>(
      vec3f(morph_frames[at], morph_frames[at + 1u], morph_frames[at + 2u]),
      vec3f(morph_frames[at + 3u], morph_frames[at + 4u], morph_frames[at + 5u]));
}

// A mesh played on the GPU: its place and direction between its two frames, and its colour by
// the grid's light, as the CPU would have made the vertex (morph/blend.hpp, `lit_colour`).
fn played(record: u32, v: VertexIn) -> VertexIn {
  var out = v;
  let m = records[record].morph;
  let newer = morph_row(v.vertex + m.offsets.y);
  out.pos = newer[0];
  out.nrm = newer[1];
  if (m.offsets.w == 2u) {
    let older = morph_row(v.vertex + m.offsets.x);
    let back = bitcast<f32>(m.offsets.z);
    let rest = 1.0 - back;
    out.pos = older[0] * back + newer[0] * rest;
    let dir = older[1] * back + newer[1] * rest;
    out.nrm = dir * quick_inverse_root(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
  }
  let facing = out.nrm.x * m.toward.x + out.nrm.y * m.toward.y + out.nrm.z * m.toward.z;
  var bytes = m.ambient_bytes.xyz;
  if (facing > 0.0) {
    bytes = min(trunc(m.ambient.xyz + facing * m.directed.xyz), vec3f(255.0));
  }
  out.rgba = vec4f(bytes / 255.0, 1.0);
  return out;
}

// The way the record's fire rises, in the model's own axes.
fn own_rise(record: u32) -> vec3f {
  let up = records[record].rise.xyz;
  let own = records[record].place[0].xyz * up.x + records[record].place[1].xyz * up.y +
            records[record].place[2].xyz * up.z;
  return own / max(length(own), 1e-6);
}

// A vertex and its normal where the record's deforms leave them.
struct Moved {
  pos: vec3f,
  nrm: vec3f,
}

fn deformed(record: u32, v: VertexIn) -> Moved {
  var pos = v.pos;
  var nrm = v.nrm;
  for (var k = 0u; k < 3u; k++) {
    let kind = records[record].deforms[k].kind;
    let d = records[record].deforms[k].v;
    if (kind == 1u) {
      let place = (d.z + (pos.x + pos.y + pos.z) * d.w) + records[record].deforms[k].turn;
      pos = pos + nrm * (d.x + table_value(records[record].deforms[k].cycle, place) * d.y);
    } else if (kind == 2u) {
      pos = pos + d.xyz;
    } else if (kind == 3u) {
      let step = i32((1024.0 / 6.283185307179586) * (v.st.x * d.x + d.z)) & 1023;
      pos = pos + nrm * (sin(f32(step) * (6.283185307179586 / 1023.0)) * d.y);
    } else if (kind == 4u) {
      // The normal alone, leaned by d.x a different way along each axis, drifting at d.y.
      let at = pos * 0.98;
      let lean = vec3f(noise_at(vec4f(at, d.y)), noise_at(vec4f(at.x + 100.0, at.yz, d.y)),
                       noise_at(vec4f(at.x + 200.0, at.yz, d.y)));
      let leant = nrm + lean * d.x;
      nrm = leant * quick_inverse_root(dot(leant, leant));
    } else if (kind == 5u) {
      // Flames licking up: the wave along the way the fire rises, never back against it. Fire
      // swept aside by a run reaches less far: 0.4 of it lying flat, squared since the shortened
      // way is both what the normal is measured against and what the vertex moves by.
      let place = (d.z + (pos.x + pos.y + pos.z) * d.w) + records[record].deforms[k].turn;
      let wave = d.x + table_value(records[record].deforms[k].cycle, place) * d.y;
      let reach = 0.4 + 0.6 * abs(records[record].rise.z);
      let way = own_rise(record) * reach;
      let by = max(wave * dot(nrm, way), 0.0);
      pos = pos + way * select(by, -by, records[record].deforms[k].down == 1u);
    }
  }
  return Moved(pos, nrm);
}

// A point's fog coordinates: across, how deep the eye looks into the fog toward it; down, how
// much of that sight line lies under the fog's surface.
fn fog_coords(record: u32, pos: vec3f) -> vec2f {
  let s = dot(pos, records[record].fog.distance.xyz) + records[record].fog.distance.w;
  let under = dot(pos, records[record].fog.depth.xyz) + records[record].fog.depth.w;
  let eye_under = records[record].fog.eye_depth;
  var t = 1.0 / 32.0;
  if (records[record].fog.outside == 1u) {
    if (under >= 1.0) {
      t = 1.0 / 32.0 + 30.0 / 32.0 * under / (under - eye_under);
    }
  } else if (under >= 0.0) {
    t = 31.0 / 32.0;
  }
  return vec2f(s, t);
}

// The fog's cover at fog coordinates, as the fog picture's texels hold it.
fn fog_cover(st: vec2f) -> f32 {
  let under = clamp((st.y - 1.0 / 32.0) / (30.0 / 32.0), 0.0, 1.0);
  let depth = max(st.x - 1.0 / 512.0, 0.0) * under;
  return sqrt(floor(min(depth * 8.0, 1.0) * 255.0) / 255.0);
}

fn layer_coords(record: u32, which: u32, v: VertexIn, pos: vec3f, nrm: vec3f) -> vec2f {
  let coords = records[record].layers[which].coords;
  var uv = vec2f(0.0);
  if (coords == 1u) {
    uv = v.st;
  } else if (coords == 2u) {
    uv = v.lm;
  } else if (coords == 3u) {
    // The eye's mirror image in the surface, read sideways and up.
    let viewer = normalize(records[record].eye.xyz - pos);
    let mirrored = nrm * (2.0 * dot(nrm, viewer)) - viewer;
    uv = vec2f(0.5 + mirrored.y * 0.5, 0.5 - mirrored.z * 0.5);
  } else if (coords == 4u) {
    uv = vec2f(dot(pos, records[record].layers[which].s_axis.xyz),
               dot(pos, records[record].layers[which].t_axis.xyz));
  } else if (coords == 5u) {
    uv = fog_coords(record, pos);
  } else if (coords == 6u) {
    // A moving light's blob, looked down on: the vertex's x and y from the light.
    let light = records[record].layers[which].s_axis;
    uv = vec2f(0.5) + (light.xy - pos.xy) * (1.0 / light.w);
  }
  for (var k = 0u; k < 4u; k++) {
    let kind = records[record].layers[which].moves[k].kind;
    let m = records[record].layers[which].moves[k].m;
    if (kind == 1u) {
      uv = vec2f(uv.x * m.x + uv.y * m.z, uv.x * m.y + uv.y * m.w) +
           records[record].layers[which].moves[k].shift;
    } else if (kind == 2u) {
      // Turbulence: each coordinate swings with the vertex's place in the map.
      let along = (pos.x + pos.z) * (1.0 / 128.0) * 0.125 + m.y;
      let up = pos.y * (1.0 / 128.0) * 0.125 + m.y;
      uv = uv + vec2f(table_sine(along), table_sine(up)) * m.x;
    }
  }
  return uv;
}

@vertex
fn vs_main(given: VertexIn) -> VertexOut {
  var v = given;
  if (records[given.record].morph.offsets.w != 0u) {
    v = played(given.record, given);
  }
  var o: VertexOut;
  let moved = deformed(v.record, v);
  let pos = moved.pos;
  let nrm = moved.nrm;
  let local = vec4f(pos, 1.0);
  let placed = vec3f(dot(records[v.record].place[0], local), dot(records[v.record].place[1], local),
                     dot(records[v.record].place[2], local));
  if (frame.over.x > 0.5) {
    // Over another frame: its rows take the place measured from the eye, as its own surfaces'.
    o.clip = frame.clip * vec4f(placed - frame.eye.xyz, 1.0);
  } else {
    o.clip = frame.clip * vec4f(placed, 1.0);
  }
  o.kept = dot(placed, frame.keep.xyz) - frame.keep.w;
  let w = records[v.record].warp;
  let foot = records[v.record].warp_from;
  o.warp_at = vec4f(pos * foot.w, dot((placed - foot.xyz) * foot.w, w.b.xyz));
  o.far = select(length(placed - frame.eye.xyz), 1e30, records[v.record].at_far == 1u);
  let mist = records[v.record].fog.flat;
  if (mist >= 5u) {
    o.far = select(length(placed - frame.eye.xyz), abs(o.clip.w),
                   frame.distance[mist - 5u].span.w > 0.5);
  }
  if (records[v.record].at_far == 1u) {
    // The sky: behind everything.
    o.clip.z = select(o.clip.w, 0.0, frame.over.x > 0.5);
  }
  o.record = v.record;
#if surface
  o.nrm = nrm;
#endif
#if living
  o.at = placed.xzy * kMapM;
  o.way = vec3f(dot(records[v.record].place[0].xyz, nrm), dot(records[v.record].place[2].xyz, nrm),
                dot(records[v.record].place[1].xyz, nrm));
  if (records[v.record].morph.toward.w > 0.5) {
    v.rgba = vec4f(1.0, 1.0, 1.0, v.rgba.a);  // its light is the pixel's
  }
#endif
  // The colour as bytes: a fraction is dropped, never rounded.
  let stored = round(v.rgba * 255.0);
  var bytes = (records[v.record].add + records[v.record].sign * stored) * records[v.record].scale;
  if (records[v.record].unfloored == 0u) {
    bytes = floor(bytes);
  }
  if (records[v.record].light == 1u) {
    // A moving light: whole within half its radius above or below, nothing at the radius.
    let light = records[v.record].layers[0].s_axis;
    let up = light.z - pos.z;
    var share = 0.0;
    if (up <= light.w && up >= -light.w) {
      share = select(2.0 * (light.w - abs(up)) * (1.0 / light.w), 1.0, abs(up) < light.w * 0.5);
    }
    let lit = floor(records[v.record].add.rgb * share);
    bytes = vec4f(lit - 256.0 * floor(lit / 256.0), 255.0);
  }
  let mode = records[v.record].alpha_mode;
  if (mode == 1u) {
    // A highlight: the map's one fixed light mirrored in the surface toward the eye.
    let to_light = normalize(vec3f(-960.0, 1980.0, 96.0) - pos);
    let mirrored = nrm * (2.0 * dot(nrm, to_light)) - to_light;
    let toward = dot(mirrored, normalize(records[v.record].eye.xyz - pos));
    var shine = 0.0;
    if (toward >= 0.0) {
      let squared = toward * toward;
      shine = min(floor(squared * squared * 255.0), 255.0);
    }
    bytes.a = shine;
  } else if (mode == 2u) {
    // Clear at the eye, whole at the material's range.
    let far = length(pos - records[v.record].eye.xyz) / records[v.record].range;
    bytes.a = floor(clamp(far, 0.0, 1.0) * 255.0);
  } else if (mode >= 3u) {
    // By how far the surface faces the way up: whole midway between its bounds and nothing at
    // them, or (4) half again a whole less half of that.
    let up = dot(vec3f(dot(records[v.record].place[0].xyz, nrm),
                       dot(records[v.record].place[1].xyz, nrm),
                       dot(records[v.record].place[2].xyz, nrm)), records[v.record].rise.xyz);
    var share = 1.5 - 0.5 * up;
    if (mode == 3u) {
      let low = records[v.record].range;
      let reach = max((records[v.record].rise.w - low) * 0.5, 1e-6);
      share = 1.0 - abs(up - low - reach) / reach;
    }
    bytes.a = floor(clamp(records[v.record].add.a * share, 0.0, 255.0));
  }
  // In fog a blended stage gives way as the fog covers what is under it.
  let fade = records[v.record].fog.fade;
  if (fade != 0u) {
    let left = 1.0 - fog_cover(fog_coords(v.record, pos));
    if (fade == 1u || fade == 2u) {
      bytes = vec4f(floor(bytes.rgb * left), bytes.a);
    }
    if (fade == 2u || fade == 3u) {
      bytes.a = floor(bytes.a * left);
    }
  }
  o.colour = bytes / 255.0;
  o.uv0 = layer_coords(v.record, 0u, v, pos, nrm);
  o.uv1 = layer_coords(v.record, 1u, v, pos, nrm);
  return o;
}

// A display value as the light it shows (the sRGB curve).
fn as_light(c: vec3f) -> vec3f {
  return select(pow((c + 0.055) / 1.055, vec3f(2.4)), c / 12.92, c <= vec3f(0.04045));
}

// Light as the display value it shows (the sRGB curve's other way), 0..1.
fn as_display(l: vec3f) -> vec3f {
  let c = clamp(l, vec3f(0.0), vec3f(1.0));
  return select(1.055 * pow(c, vec3f(1.0 / 2.4)) - 0.055, c * 12.92, c <= vec3f(0.0031308));
}

// A burning figure's skin at `at` (its own frame, m): blotches by noise fixed to the skin, as many
// as each burn's level reaches. The acid pales and yellows them with pits; the fire browns their
// rims and blackens their middles, whose cracks glow orange while the embers last.
fn burnt_skin(b: vec4f, colour: vec3f, at: vec3f) -> vec3f {
  let q = at * 9.0 + vec3f(b.w * 37.0);
  let blotch = 0.65 * warp_noise(q) + 0.35 * warp_noise(q * 2.7 + vec3f(5.3));
  var c = colour;
  if (b.z > 0.0) {
    let pale = vec3f(dot(c, vec3f(0.3, 0.6, 0.1))) * 0.5 + vec3f(0.27, 0.26, 0.11);
    let pitted = 1.0 - 0.6 * smoothstep(0.55, 0.75, warp_noise(q * 4.1 + vec3f(1.7)));
    let eaten = smoothstep(1.05 - b.z, 1.25 - b.z, blotch) * min(b.z * 1.3, 1.0);
    c = mix(c, pale * pitted, eaten);
  }
  if (b.x > 0.0) {
    let edge = 1.15 - 1.1 * b.x;
    let black = smoothstep(edge - 0.05, edge + 0.08, blotch);
    let rim = smoothstep(edge - 0.2, edge, blotch) * (1.0 - black);
    c = mix(c, c * vec3f(0.45, 0.32, 0.22), rim * 0.8);
    c = mix(c, c * 0.12, black);
    if (b.y > 0.0) {
      let crack = 1.0 - abs(warp_noise(q * 3.3) * 2.0 - 1.0);
      c = c + vec3f(1.0, 0.32, 0.06) * (black * smoothstep(0.82, 0.97, crack) * b.y * 0.7);
    }
  }
  return c;
}

@fragment
fn fs_main(in: VertexOut) -> @location(0) vec4f {
  // Coming into being: not there yet past the cut, the band at it turned to ash.
  let w = records[in.record].warp;
  var burn = 0.0;
  if (w.a.x < 1.0) {
    burn = warp_burn(w, in.warp_at.xyz, in.warp_at.w);
    if (burn < 0.0) {
      discard;
    }
  }
  var c = stage_colour(in);
  if (records[in.record].fog.flat >= 5u) {
    c = distance_fogged(in, c);
  }
  let b = records[in.record].burn;
#if living
  // Under the living light the skin itself is burnt, before it is lit (figure_light).
  let burnt = records[in.record].morph.toward.w > 0.0;
#else
  let burnt = false;
#endif
  if (!burnt && any(b.xyz > vec3f(0.0))) {
    c = vec4f(burnt_skin(b, c.rgb, in.warp_at.xyz), c.a);
  }
  if (burn > 0.0) {
    c = vec4f(warp_shade(w, c.rgb, burn), c.a);
  }
  return area_fogged(in, flat_fogged(in, c));
}

// The distance fog over a draw's own colour, whatever its blend: a share of the fog's colour by how
// far it lies, the alpha kept.
fn distance_fogged(in: VertexOut, c: vec4f) -> vec4f {
  let fog = frame.distance[records[in.record].fog.flat - 5u];
  var share = 1.0 - exp(-fog.colour.w * in.far);
  if (fog.span.x < 1.5) {
    share = clamp((in.far - fog.span.y) * fog.span.z, 0.0, 1.0);
  }
  return vec4f(mix(min(c.rgb, vec3f(1.0)), fog.colour.rgb, share), c.a);
}

// The frame's fog in areas over a draw's colour, as its blend takes it (`Fog::flat`), so a stage
// stands in the same fog as the surfaces the frame drew: the volume's column at the pixel out to
// the draw's distance (render/frame.wgsl's `fog_column`), its transmittance on the colour and,
// laid over, its in-scatter added (premultiplied: times the alpha); added or lifting, the
// transmittance alone; multiplying, toward 1. The sky's own draws are behind every volume.
fn area_fogged(in: VertexOut, c: vec4f) -> vec4f {
  let how = records[in.record].fog.flat;
  if (frame.over.x < 0.5 || frame.area.x <= 0.0 || how == 0u) {
    return c;
  }
  let n = frame.area.y;
  let s = sqrt(clamp(min(in.far, 1e8) * frame.area.z / frame.area.x, 0.0, 1.0));
  let w = max(s - 0.5 / n, 0.5 / n);
  let uv = in.clip.xy * frame.screen.xy;
  let v = textureSampleLevel(fog_volume, fog_sampler, vec3f(uv, w * frame.area.w), 0.0);
  let k = clamp(s * n, 0.0, 1.0);
  let scatter = v.rgb * k;
  let kept = mix(1.0, v.a, k);
  if (how == 1u) {
    return vec4f(c.rgb * kept + scatter, c.a);
  } else if (how == 2u) {
    return vec4f(c.rgb * kept + scatter * c.a, c.a);
  } else if (how == 3u) {
    return vec4f(c.rgb * kept, c.a);
  }
  return vec4f(mix(vec3f(1.0), c.rgb, kept), c.a);
}

// The frame's flat fog out to the draw, or over the sky: its light (rgb), and its share of what is
// seen (a), the surfaces' own (render/frame.wgsl's `flat_fog_seen`).
fn flat_seen(in: VertexOut) -> vec4f {
  let far = in.far >= 1e29;
  let white = textureLoad(frame_white, vec2i(0, 0), 0).r;
  var v = vec4f(frame.flat_fog.rgb * white, select(1.0, frame.flat_more.x, far));
  if (frame.living.z > 0.0) {
    let n = 1.0 / frame.living.y;  // the volume's slices
    let s = max(sqrt(in.far * frame.living.z), 1.0) + frame.living.x - 0.5;
    let at = vec3f(in.clip.xy * frame.screen.xy, min(s, select(n - 1.5, n, far)) * frame.living.y);
    v = textureSampleLevel(fog_volume, fog_sampler, at, 0.0);
    v = vec4f(v.rgb * select(1.0, frame.living.w, far), v.a);
  }
  if (!far) {
    let t = max(frame.flat_fog.w * min(in.far, 1e8) - frame.flat_more.z, 0.0);
    v.a = frame.flat_more.y * (1.0 - exp(-t * t * v.a));
  }
  return v;
}

// The same over a display value, as the classic picture lays its fog: the sky's own over the sky.
fn fog_shown(in: VertexOut, shown: vec3f) -> vec3f {
  if (frame.flat_fog.w <= 0.0 || records[in.record].fog.flat == 0u) {
    return shown;
  }
  let seen = flat_seen(in);
  var fog = as_display(frame.flat_fog.rgb / frame.over.z);
  if (frame.living.z > 0.0) {
    let white = textureLoad(frame_white, vec2i(0, 0), 0).r;
    fog = as_display(seen.rgb / max(white * frame.over.z, 1e-9));
  }
  if (in.far >= 1e29 && frame.distance[1].span.x > 0.5) {
    fog = min(frame.distance[1].colour.rgb * frame.over.y, vec3f(1.0));
  }
  return mix(shown, fog, seen.a);
}

// The frame's flat fog over a draw's colour, as its blend takes it (`Fog::flat`): laid over, it
// turns toward the fog's colour (premultiplied: that colour times its alpha); added or lifting
// what is there, toward nothing; multiplying it, toward 1. What is under it took the fog when it
// was drawn, so each comes out as the fogged surface would.
fn flat_fogged(in: VertexOut, c: vec4f) -> vec4f {
  let how = records[in.record].fog.flat;
  if (frame.flat_fog.w <= 0.0 || how == 0u) {
    return c;
  }
  if (records[in.record].over >= 14u) {
    return c;  // fogged already, in display values (`fog_shown`)
  }
  let seen = flat_seen(in);
  let share = seen.a;
  let fog = seen.rgb;
  if (how == 1u) {
    return vec4f(mix(c.rgb, fog, share), c.a);
  } else if (how == 2u) {
    return vec4f(mix(c.rgb, fog * c.a, share), c.a);
  } else if (how == 3u) {
    return vec4f(c.rgb * (1.0 - share), c.a);
  }
  return vec4f(mix(c.rgb, vec3f(1.0), share), c.a);
}

// A sky's two layers as the display shows them: `c` laid by its alpha over the layer below (its
// colour `below`, display values both), then the frame's flat fog by its share over the sky.
fn layers_shown(in: VertexOut, c: vec4f, below: vec3f) -> vec4f {
  let white = textureLoad(frame_white, vec2i(0, 0), 0).r * frame.over.z;
  let own = min(c.rgb * frame.over.y, vec3f(1.0));
  let under = min(below * frame.over.y, vec3f(1.0));
  let shown = fog_shown(in, mix(under, own, clamp(c.a, 0.0, 1.0)));
  return vec4f(as_light(shown) * white, 1.0);
}

// The draw's colour: its stage's combine, alpha test and what it is to the frame under it.
fn stage_colour(in: VertexOut) -> vec4f {
  let first = textureSample(first_picture, first_sampler, in.uv0);
  let second = textureSample(second_picture, second_sampler, in.uv1);
  var c = in.colour * first;
  let combine = records[in.record].combine;
#if living
  // A figure's number, one past it; 0: the mesh's own light.
  let figure = u32(records[in.record].morph.toward.w);
#else
  let figure = 0u;
#endif
  if (combine == 1u) {
    c = c * second;
  } else if (combine == 2u) {
    c = vec4f(c.rgb + second.rgb, c.a * second.a);
  }
#if surface
  if (combine == 3u && figure == 0u) {
    c = vec4f(surface_colour(in, first, second), 1.0);
  }
#endif
#if living
  var lit = vec3f(0.0);
  if (figure != 0u) {
    let paint = select(c.rgb, in.colour.rgb * first.rgb, combine >= 2u);
    lit = figure_light(in, figure - 1u, paint, first.a, second, combine == 3u);
    if (combine == 2u) {
      lit += as_light(second.rgb * frame.over.y) * frame.over.z;
    }
  }
#endif
  let test = records[in.record].alpha_test;
  if ((test == 1u && !(c.a > 0.0)) || (test == 2u && !(c.a < 0.5)) ||
      (test == 3u && !(c.a >= 0.5))) {
    discard;
  }
  // Behind a portal camera's plane: not part of its view.
  if (in.kept < 0.0) {
    discard;
  }
  let over = records[in.record].over;
#if living
  if (figure != 0u) {
    if (over == 1u || over == 11u) {
      return vec4f(lit * textureLoad(frame_white, vec2i(0, 0), 0).r, c.a);
    }
    c = vec4f(as_display(lit / frame.over.z) / frame.over.y, c.a);
  }
#endif
  if (over == 1u) {
    // Light of its own: the display value it comes to, as light at the frame's white.
    let white = textureLoad(frame_white, vec2i(0, 0), 0).r * frame.over.z;
    return vec4f(as_light(min(c.rgb * frame.over.y, vec3f(1.0))) * white, c.a);
  } else if (over == 11u) {
    // The same, a later stage multiplying it: not held to white before that.
    let white = textureLoad(frame_white, vec2i(0, 0), 0).r * frame.over.z;
    return vec4f(as_light(c.rgb * frame.over.y) * white, c.a);
  } else if (over == 12u) {
    return vec4f(vec3f(textureLoad(frame_white, vec2i(0, 0), 0).r * frame.over.z), 1.0);
  } else if (over == 14u) {
    return layers_shown(in, c, in.colour.rgb * second.rgb);
  } else if (over == 13u) {
    // A mist's cover in light: the share that lays it over a surface a quarter as bright as the
    // display would (kMistOver).
    let white = textureLoad(frame_white, vec2i(0, 0), 0).r * frame.over.z;
    let under = pow(0.25, 2.2);
    let share = (pow(0.25 + 0.75 * clamp(c.a, 0.0, 1.0), 2.2) - under) / (1.0 - under);
    return vec4f(as_light(min(c.rgb * frame.over.y, vec3f(1.0))) * white, share);
  } else if (over == 2u) {
    return vec4f(as_light(clamp(c.rgb, vec3f(0.0), vec3f(1.0))), c.a);
  } else if (over == 3u) {
    return vec4f(vec3f(1.0) - as_light(vec3f(1.0) - clamp(c.rgb, vec3f(0.0), vec3f(1.0))), c.a);
  } else if (over == 4u) {
    // A window: the first picture's texel at this pixel, as it is (a view's own frame).
    return vec4f(textureLoad(first_picture, vec2i(in.clip.xy), 0).rgb, 1.0);
  } else if (over == 5u) {
    return vec4f(0.0, 0.0, 0.0, 1.0);
  } else if (over == 6u || over == 7u) {
    // What is there, lifted under the light the next draw adds: display values added come to
    // more light than the two lights do.
    let added = min(c.rgb * frame.over.y, vec3f(1.0)) * select(1.0, c.a, over == 7u);
    return vec4f(added * frame.over.w, 1.0);
  } else if ((over >= 8u && over <= 10u) || over == 15u) {
    // Over what is there, as the classic picture makes it in display values: what was there
    // read under it (as far as white: past it, the rest stays as it is), the display blend
    // worked out, and the light that comes to it given.
    let white = textureLoad(frame_white, vec2i(0, 0), 0).r * frame.over.z;
    var own = min(c.rgb * frame.over.y, vec3f(1.0));
    if (over == 15u) {
      own = fog_shown(in, own);
    }
    if (textureDimensions(frame_under).x < 2u) {
      return vec4f(as_light(own) * white * select(1.0, c.a, over >= 10u), c.a);
    }
    let there = min(textureLoad(frame_under, vec2i(in.clip.xy), 0).rgb / white, vec3f(1.0));
    let shown = as_display(there);
    if (over == 8u) {
      // Laid over by its alpha: the light to blend by that alpha that comes to the display's.
      let a = clamp(c.a, 0.0, 1.0);
      if (a < 1.0 / 512.0) {
        return vec4f(0.0);
      }
      let want = as_light(shown * (1.0 - a) + own * a);
      // A dark mark takes more light away than its alpha says: its cover is raised until what it
      // gives itself is no light less than none, or a second mark over it would leave less than
      // black (each reads the frame under them all).
      let left = want / max(there, vec3f(1e-5));
      let cover = clamp(1.0 - min(left.x, min(left.y, left.z)), a, 1.0);
      return vec4f(max(want - there * (1.0 - cover), vec3f(0.0)) / cover * white, cover);
    }
    // Added: the light added that comes to the display's sum. Where that is past white, what it
    // comes to just under it: with nothing added there, an orange flame over a wall already
    // white in red would add its green alone, once for each flame that overlaps.
    let added = own * select(1.0, clamp(c.a, 0.0, 1.0), over >= 10u);
    let from_there = min(shown, vec3f(1.0) - added);
    return vec4f((as_light(from_there + added) - as_light(from_there)) * white, 1.0);
  }
  return c;
}
