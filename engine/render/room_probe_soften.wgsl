// THE ROOM SOFTENED (render/room_probe.hpp): one level of the room's cube worked out from the level
// above it, all six faces at once. A texel is the tent-weighted mean of nine looks round its own
// direction, taken through the cube, so no face's edge shows. The first softened level turns the
// kept distance into a share: rgb is the light of what the cube shows and a how much of the
// texel shows anything (sky faces and gaps count nothing), already multiplied in.
@group(0) @binding(0) var above: texture_cube<f32>;  // the one level above
@group(0) @binding(1) var linear_clamp: sampler;
@group(0) @binding(2) var below: texture_storage_2d_array<rgba16float, write>;

// A room that stands still keeps in a how near its surface is, not how far (room_probe_keep.wgsl):
// its softened levels keep the nearest of what a texel covers, so a reader knows how near anything
// in a wide look can be.
override kStill: bool = false;

const kSpread = 0.75;  // how far apart the nine looks are, in texels of the level written

// The direction a cube texture shows at (s, t) (-1..1, t down) of `face`.
fn face_way(face: u32, s: f32, t: f32) -> vec3f {
  switch (face) {
    case 0u: { return vec3f(1.0, -t, -s); }
    case 1u: { return vec3f(-1.0, -t, s); }
    case 2u: { return vec3f(s, 1.0, t); }
    case 3u: { return vec3f(s, -1.0, -t); }
    case 4u: { return vec3f(s, -t, 1.0); }
    default: { return vec3f(-s, -t, -1.0); }
  }
}

fn soften(id: vec3u, first: bool) {
  let size = textureDimensions(below).x;
  if (id.x >= size || id.y >= size) {
    return;
  }
  let step = 2.0 / f32(size);
  let at = (vec2f(id.xy) + 0.5) * step - 1.0;
  var sum = vec4f(0.0);
  var nearest = 0.0;
  for (var j = -1; j <= 1; j++) {
    for (var i = -1; i <= 1; i++) {
      let p = at + vec2f(f32(i), f32(j)) * (kSpread * step);
      var c = textureSampleLevel(above, linear_clamp, face_way(id.z, p.x, p.y), 0.0);
      if (first && !kStill) {
        c = select(vec4f(0.0), vec4f(c.rgb, 1.0), c.a > 0.0);
      }
      sum += c * f32((2 - abs(i)) * (2 - abs(j)));
    }
  }
  if (kStill) {
    // Four looks at four texels each: the texel written and half of each one round it, every texel
    // above whole, so with what those hold it keeps the nearest of a texel and a half each way.
    for (var i = 0; i < 4; i++) {
      let p = at + (vec2f(f32(i & 1), f32(i >> 1u)) - 0.5) * step;
      let a = textureGather(3, above, linear_clamp, face_way(id.z, p.x, p.y));
      nearest = max(nearest, max(max(a.x, a.y), max(a.z, a.w)));
    }
  }
  textureStore(below, id.xy, id.z, vec4f(sum.rgb / 16.0, select(sum.a / 16.0, nearest, kStill)));
}

@compute @workgroup_size(8, 8)
fn first(@builtin(global_invocation_id) id: vec3u) {
  soften(id, true);
}

@compute @workgroup_size(8, 8)
fn next(@builtin(global_invocation_id) id: vec3u) {
  soften(id, false);
}
