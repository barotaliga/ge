// THE FRAME BETWEEN TWO DRAWN ONES (render/frame_interp.hpp): made from the last frame, this one,
// both frames' depths and this one's motion, in four compute entries:
//
// 1. `clear_field`: the motion field's cells emptied. A cell is 2 x 2 pixels.
// 2. `throw_depth`: each cell of this frame thrown to where its nearest pixel stood halfway back;
//    the nearest thrown into a cell keeps it (an atomic max over the reversed-z depth).
// 3. `throw_motion`: the same throw, the winner's motion written beside its depth.
// 4. `make_frame`: a pixel takes the motion of a cell near it, looks half of it forward into this
//    frame and half back into the last, and blends what the two depths say was visible there. A
//    cell nothing was thrown into is ground being covered or uncovered: it moves as the farthest
//    cell near it, and one of the two frames alone shows it. A pixel both frames hold unchanged
//    amid motion belongs to the picture's overlay (the HUD) and stays where it is.
//
// ge:summary The frame halfway between two drawn frames, from their colour, depths and motion
// ge:keywords render frame-generation frame_interp motion-field forward-warp disocclusion hud
// ge:skill render
// ge:test tests/render_frame_interp_test.cpp

struct Params {
  size: vec2u,   // the frame, pixels
  cells: vec2u,  // the motion field, cells of kCell pixels a side
}

const kCell = 2u;
// A sampled surface this much nearer (a ratio of reversed-z depths) than the one looked for hides
// it; the same ratio the other way says it is gone.
const kNearer = 1.12;
const kDepthFloor = 1e-6;
// Channels this close (of 1) are the same colour in both frames.
const kSame = 1.5 / 255.0;
// Unchanged pixels of the 3 x 3 for a pixel to be the overlay's.
const kOverlayVotes = 3;
const kEmpty = 0u;

@group(0) @binding(0) var<uniform> params: Params;
@group(0) @binding(1) var last_frame: texture_2d<f32>;
@group(0) @binding(2) var this_frame: texture_2d<f32>;
@group(0) @binding(3) var last_depth: texture_2d<f32>;  // the depth's four bytes, low byte in red
@group(0) @binding(4) var this_depth: texture_2d<f32>;
@group(0) @binding(5) var motion: texture_2d<f32>;  // uv this frame minus uv last frame
@group(0) @binding(6) var<storage, read_write> field_depth: array<atomic<u32>>;
@group(0) @binding(7) var<storage, read_write> field_motion: array<atomic<u32>>;
@group(0) @binding(8) var made: texture_storage_2d<rgba8unorm, write>;
@group(0) @binding(9) var linear_clamp: sampler;

fn depth_at(t: texture_2d<f32>, p: vec2i) -> f32 {
  return bitcast<f32>(pack4x8unorm(textureLoad(t, p, 0)));
}

fn cell_index(c: vec2u) -> u32 {
  return c.y * params.cells.x + c.x;
}

@compute @workgroup_size(8, 8)
fn clear_field(@builtin(global_invocation_id) id: vec3u) {
  if (any(id.xy >= params.cells)) {
    return;
  }
  atomicStore(&field_depth[cell_index(id.xy)], kEmpty);
  atomicStore(&field_motion[cell_index(id.xy)], 0u);
}

struct Thrown {
  cell: vec2i,
  key: u32,  // the depth's bits plus one, which order as the depths do; kEmpty: off the screen
  motion: vec2f,  // pixels from the last frame to this one
}

// This frame's cell `c`: its nearest pixel's motion and depth, and the cell it stood in halfway.
fn thrown(c: vec2u) -> Thrown {
  var nearest = -1.0;
  var at = vec2i(0);
  for (var i = 0u; i < 4u; i++) {
    let p = vec2i(min(c * kCell + vec2u(i & 1u, i >> 1u), params.size - 1u));
    let z = depth_at(this_depth, p);
    if (z > nearest) {
      nearest = z;
      at = p;
    }
  }
  var t: Thrown;
  t.motion = textureLoad(motion, at, 0).xy * vec2f(params.size);
  t.cell = vec2i(floor((vec2f(at) + 0.5 - 0.5 * t.motion) / f32(kCell)));
  t.key = select(kEmpty, bitcast<u32>(max(nearest, 0.0)) + 1u,
                 all(t.cell >= vec2i(0)) && all(t.cell < vec2i(params.cells)));
  return t;
}

@compute @workgroup_size(8, 8)
fn throw_depth(@builtin(global_invocation_id) id: vec3u) {
  if (any(id.xy >= params.cells)) {
    return;
  }
  let t = thrown(id.xy);
  if (t.key != kEmpty) {
    atomicMax(&field_depth[cell_index(vec2u(t.cell))], t.key);
  }
}

@compute @workgroup_size(8, 8)
fn throw_motion(@builtin(global_invocation_id) id: vec3u) {
  if (any(id.xy >= params.cells)) {
    return;
  }
  let t = thrown(id.xy);
  if (t.key == kEmpty) {
    return;
  }
  let i = cell_index(vec2u(t.cell));
  // Two cells at one depth: the larger bits, so the field is the same however the GPU orders them.
  if (atomicLoad(&field_depth[i]) == t.key) {
    atomicMax(&field_motion[i], pack2x16float(t.motion));
  }
}

struct Way {
  z: f32,  // -1: nothing was thrown here
  motion: vec2f,
}

fn way_at(cell: vec2i) -> Way {
  if (any(cell < vec2i(0)) || any(cell >= vec2i(params.cells))) {
    return Way(-1.0, vec2f(0.0));
  }
  let i = cell_index(vec2u(cell));
  let key = atomicLoad(&field_depth[i]);
  if (key == kEmpty) {
    return Way(-1.0, vec2f(0.0));
  }
  return Way(bitcast<f32>(key - 1u), unpack2x16float(atomicLoad(&field_motion[i])));
}

fn inside(p: vec2f) -> bool {
  return all(p >= vec2f(0.0)) && all(p < vec2f(params.size));
}

fn unchanged(p: vec2i) -> bool {
  let q = clamp(p, vec2i(0), vec2i(params.size) - 1);
  let d = abs(textureLoad(last_frame, q, 0).rgb - textureLoad(this_frame, q, 0).rgb);
  return max(d.r, max(d.g, d.b)) < kSame;
}

// Whether `p` is the overlay's: unchanged, as most of the pixels round it are.
fn overlay(p: vec2i) -> bool {
  if (!unchanged(p)) {
    return false;
  }
  var votes = 0;
  for (var y = -1; y <= 1; y++) {
    for (var x = -1; x <= 1; x++) {
      votes += select(0, 1, unchanged(p + vec2i(x, y)));
    }
  }
  return votes >= kOverlayVotes;
}

// Whether a frame's depth `z`, where a way of depth `want` leads, is that surface's and not one
// standing before or behind it.
fn same_surface(z: f32, want: f32) -> bool {
  return z <= want * kNearer + kDepthFloor && z * kNearer + kDepthFloor >= want;
}

@compute @workgroup_size(8, 8)
fn make_frame(@builtin(global_invocation_id) id: vec3u) {
  if (any(id.xy >= params.size)) {
    return;
  }
  let here = vec2i(id.xy);
  let at = vec2f(id.xy) + 0.5;
  // The ways of the four cells whose centres are round this pixel: the nearest surface whose own
  // depth stands where its way leads, in either frame, so an edge is cut at a pixel, not a cell.
  let base = vec2i(floor(at / f32(kCell) - 0.5));
  var best = Way(-1.0, vec2f(0.0));
  var farthest = Way(1e9, vec2f(0.0));
  for (var i = 0; i < 4; i++) {
    let w = way_at(base + vec2i(i & 1, i >> 1));
    if (w.z < 0.0) {
      continue;
    }
    if (w.z < farthest.z) {
      farthest = w;
    }
    let ahead = at + 0.5 * w.motion;
    let behind = at - 0.5 * w.motion;
    let seen = (inside(ahead) && same_surface(depth_at(this_depth, vec2i(ahead)), w.z)) ||
               (inside(behind) && same_surface(depth_at(last_depth, vec2i(behind)), w.z));
    if (seen && w.z > best.z) {
      best = w;
    }
  }
  if (best.z < 0.0) {
    // Nothing stood here that either frame shows there: the ground round the hole. The ring round
    // it may hold only the figure that covers the ground, so the search goes on past the first
    // surface until one stands behind it.
    let cell = vec2i(id.xy / kCell);
    var first = farthest.z;
    for (var ring = 0; ring < 8; ring++) {
      let r = array<i32, 8>(1, 2, 3, 4, 6, 8, 12, 16)[ring];
      for (var i = 0; i < 8; i++) {
        let step = array<vec2i, 8>(vec2i(1, 0), vec2i(-1, 0), vec2i(0, 1), vec2i(0, -1),
                                   vec2i(1, 1), vec2i(-1, 1), vec2i(1, -1), vec2i(-1, -1))[i];
        let w = way_at(cell + step * r);
        if (w.z >= 0.0 && w.z < farthest.z) {
          farthest = w;
        }
      }
      if (first > 1e8) {
        first = farthest.z;
      }
      if (farthest.z * kNearer + kDepthFloor < first) {
        break;
      }
    }
    if (farthest.z > 1e8) {  // a wide hole (a fast turn's screen edge): as this frame moves here
      farthest = Way(depth_at(this_depth, here),
                     textureLoad(motion, here, 0).xy * vec2f(params.size));
    }
    best = farthest;
  }

  let ahead = at + 0.5 * best.motion;
  let behind = at - 0.5 * best.motion;
  let inv = 1.0 / vec2f(params.size);
  let moving = dot(best.motion, best.motion) > 1.0;
  if (moving && overlay(here)) {
    textureStore(made, id.xy, textureLoad(this_frame, here, 0));
    return;
  }
  var use_ahead = inside(ahead);
  var use_behind = inside(behind);
  if (use_ahead && use_behind) {
    // A surface hidden in one frame, or gone from where its way leads, is shown by the other alone.
    let known_ahead = same_surface(depth_at(this_depth, vec2i(ahead)), best.z);
    let known_behind = same_surface(depth_at(last_depth, vec2i(behind)), best.z);
    if (known_ahead != known_behind) {
      use_ahead = known_ahead;
      use_behind = known_behind;
    } else if (moving) {
      // The overlay does not move with the world: never carry a piece of it along.
      let over_ahead = overlay(vec2i(ahead));
      let over_behind = overlay(vec2i(behind));
      use_ahead = !over_ahead;
      use_behind = !over_behind;
    }
  }
  let a = textureSampleLevel(this_frame, linear_clamp, ahead * inv, 0.0).rgb;
  let b = textureSampleLevel(last_frame, linear_clamp, behind * inv, 0.0).rgb;
  var c = 0.5 * (a + b);
  if (use_ahead && !use_behind) {
    c = a;
  } else if (use_behind && !use_ahead) {
    c = b;
  } else if (!use_ahead && !use_behind) {
    // Neither frame shows it: the two frames as they stand here.
    c = 0.5 * (textureLoad(this_frame, here, 0).rgb + textureLoad(last_frame, here, 0).rgb);
  }
  textureStore(made, id.xy, vec4f(c, 1.0));
}
