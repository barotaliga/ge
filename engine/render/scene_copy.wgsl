// THE SCENE UNDER A LIQUID, KEPT ONLY WHEN ONE SHOWS (render/scene_copy.hpp's passes). `cs_copy`
// copies the frame's colour and depth before the water's (or the lava's) pass draws over them, so
// it can see what is behind it. It runs with the group count `cs_decide` left: the boxes round
// everything that reads the copies are drawn against the frame's depth, each counted by an occlusion
// query, and one box with a pixel past the test asks for the whole copy; with every box behind a
// wall the count stays 0. A box that shows also turns on what the caller draws for it alone
// (`draw_shown`).
#include "render/wgsl/frame_types.wgsl"

struct Box {
  lo: vec4f,  // world, m
  hi: vec4f,
}

@group(0) @binding(0) var<uniform> frame: Frame;
@group(1) @binding(0) var<storage, read> boxes: array<Box>;
@group(1) @binding(1) var scene_z: texture_depth_2d;

struct Corner {
  @builtin(position) position: vec4f,
  @location(0) @interpolate(flat) box: u32,
}

// The box's 36 corners, each face wound as render/liquid.wgsl's `vs_shimmer` winds its own.
@vertex
fn vs_shows(@builtin(vertex_index) vid: u32, @builtin(instance_index) i: u32) -> Corner {
  let quads = array<vec4u, 6>(vec4u(0u, 4u, 6u, 2u), vec4u(1u, 3u, 7u, 5u), vec4u(0u, 1u, 5u, 4u),
                              vec4u(2u, 6u, 7u, 3u), vec4u(0u, 2u, 3u, 1u), vec4u(4u, 5u, 7u, 6u));
  let q = quads[vid / 6u];
  let k = array<u32, 6>(q.x, q.y, q.z, q.x, q.z, q.w)[vid % 6u];
  let bit = vec3f(f32(k & 1u), f32((k >> 1u) & 1u), f32((k >> 2u) & 1u));
  let w = mix(boxes[i].lo.xyz, boxes[i].hi.xyz, bit);
  var out: Corner;
  out.position = frame.view_proj * vec4f(w - frame.eye.xyz, 1.0);
  out.box = i;
  return out;
}

// A box whose readers are the surfaces inside it: a pixel counts where the scene's own point lies in
// it, asked once by the box's far faces, which are there with the eye in it too. (Any other box has
// no fragment stage: its near faces pass the depth test or do not.) It writes nothing: a buffer
// written by every pixel of a large box costs milliseconds.
@fragment
fn fs_ground(in: Corner) {
  let z = textureLoad(scene_z, vec2i(in.position.xy), 0);
  let box = boxes[in.box];
  let uv = in.position.xy * frame.size.zw;
  let h = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, z, 1.0);
  let p = h.xyz / h.w + frame.eye.xyz;
  if (z <= 0.0 || any(p < box.lo.xyz) || any(p > box.hi.xyz)) {
    discard;
  }
}

// The copy's group counts, an indirect dispatch's three words; the x a copy wants; the boxes drawn.
struct Wanted {
  x: u32,
  y: u32,
  z: u32,
  full: u32,
  boxes: u32,
}

// A box's own indirect draw: no instance until the box shows.
struct Draw {
  vertices: u32,
  instances: u32,
  first_vertex: u32,
  first_instance: u32,
}

@group(0) @binding(0) var<storage, read> passed: array<vec2u>;  // each box's query, 64 bits
@group(0) @binding(1) var<storage, read_write> wanted: Wanted;
@group(0) @binding(2) var<storage, read_write> draws: array<Draw>;

@compute @workgroup_size(1)
fn cs_decide() {
  for (var i = 0u; i < wanted.boxes; i++) {
    if (any(passed[i] != vec2u(0u))) {
      wanted.x = wanted.full;
      draws[i].instances = 1u;
    }
  }
}

@group(0) @binding(0) var hdr: texture_2d<f32>;
@group(0) @binding(1) var depth: texture_depth_2d;
@group(0) @binding(2) var out_colour: texture_storage_2d<rgba16float, write>;
@group(0) @binding(3) var out_depth: texture_storage_2d<r32float, write>;

@compute @workgroup_size(8, 8)
fn cs_copy(@builtin(global_invocation_id) id: vec3u) {
  let p = vec2i(id.xy);
  if (any(id.xy >= textureDimensions(hdr))) {
    return;
  }
  textureStore(out_colour, p, textureLoad(hdr, p, 0));
  textureStore(out_depth, p, vec4f(textureLoad(depth, p, 0), 0.0, 0.0, 0.0));
}
