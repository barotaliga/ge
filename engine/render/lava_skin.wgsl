// THE LAVA'S SKINS (render/lava.hpp): two textures that repeat every kSkinTile metres, worked out
// once when the pipelines are made, so a pixel of lava reads its fine relief with one filtered
// fetch and none of it is worked out per frame.
//
// `cs_crust` is a cooled raft's: ropes of folded skin in patches, lumps, a fine knobbly rind, and
// two nets of cracks. xy the slope (dh/dx, dh/dz), z the cracks (1 on a crack's line, falling off
// to its sides; the wide net above 0.5, the fine one under it), w the height (0..1).
// `cs_melt` is the film on open melt, drawn out in folds. xy the slope, z the film (0 bare melt,
// 1 a thick fold), w the splits between its folds.
// `cs_half` makes each mip from the one over it.

@group(0) @binding(0) var skin_out: texture_storage_2d<rgba16float, write>;
@group(0) @binding(1) var skin_over: texture_2d<f32>;

const kSkinTile = 2.4;  // m: render/lava.hpp's kLavaSkinTile

fn hash(p: vec2i, period: i32, salt: i32) -> vec2f {
  let q = ((p % vec2i(period)) + vec2i(period)) % vec2i(period);
  var h = vec2u(bitcast<u32>(q.x + salt * 131), bitcast<u32>(q.y + salt * 57));
  h = h * vec2u(1664525u, 1013904223u) + vec2u(1013904223u, 1664525u);
  h.x += h.y * 1664525u;
  h.y += h.x * 1664525u;
  h = h ^ (h >> vec2u(16u));
  h.x += h.y * 1664525u;
  h.y += h.x * 1664525u;
  h = h ^ (h >> vec2u(16u));
  return vec2f(h) * (1.0 / 4294967296.0);
}

// Value noise over the tile, `period` cells across it.
fn noise(uv: vec2f, period: i32, salt: i32) -> f32 {
  let p = uv * f32(period);
  let i = vec2i(floor(p));
  let f = fract(p);
  let u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  let a = hash(i, period, salt).x;
  let b = hash(i + vec2i(1, 0), period, salt).x;
  let c = hash(i + vec2i(0, 1), period, salt).x;
  let d = hash(i + vec2i(1, 1), period, salt).x;
  return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

fn fbm(uv: vec2f, period: i32, octaves: i32, salt: i32) -> f32 {
  var sum = 0.0;
  var amp = 0.5;
  var n = period;
  var total = 0.0;
  for (var k = 0; k < octaves; k++) {
    sum += amp * noise(uv, n, salt + k);
    total += amp;
    amp *= 0.5;
    n *= 2;
  }
  return sum / total;
}

// The distance (m) to the nearest edge between two cells of a net `period` cells across.
fn net(uv: vec2f, period: i32, salt: i32) -> f32 {
  let p = uv * f32(period);
  let i = vec2i(floor(p));
  let f = fract(p);
  var near = vec2f(0.0);
  var best = 9.0;
  for (var y = -1; y <= 1; y++) {
    for (var x = -1; x <= 1; x++) {
      let c = vec2i(x, y);
      let d = vec2f(c) + 0.1 + 0.8 * hash(i + c, period, salt) - f;
      let l = dot(d, d);
      if (l < best) {
        best = l;
        near = d;
      }
    }
  }
  var edge = 9.0;
  for (var y = -2; y <= 2; y++) {
    for (var x = -2; x <= 2; x++) {
      let c = vec2i(x, y);
      let d = vec2f(c) + 0.1 + 0.8 * hash(i + c, period, salt) - f;
      let to = d - near;
      let l = dot(to, to);
      if (l > 1e-5) {
        edge = min(edge, dot(0.5 * (d + near), to * inverseSqrt(l)));
      }
    }
  }
  return edge * kSkinTile / f32(period);
}

// The crust at `uv`: x its height (m), y the cracks.
fn crust_at(uv: vec2f) -> vec2f {
  let bend = vec2f(fbm(uv, 3, 4, 3), fbm(uv, 3, 4, 11)) - 0.5;
  // Ropes: folds pushed up across the way the skin was dragged, in patches of it.
  let ropy = smoothstep(0.42, 0.62, fbm(uv, 2, 3, 21));
  let along = uv.y * 9.0 + 5.0 * bend.x + 1.6 * fbm(uv, 7, 3, 31);
  let fold = pow(0.5 + 0.5 * sin(6.2831853 * along), 0.7);
  let lumps = fbm(uv, 7, 4, 41);
  let rind = fbm(uv, 48, 3, 51);
  // Clinker: knobs with sharp hollows between them.
  let pits = 1.0 - pow(abs(2.0 * fbm(uv, 14, 4, 91) - 1.0), 0.6);
  let wide = net(uv + 0.10 * bend, 4, 61);
  let fine = net(uv + 0.05 * bend.yx, 11, 71);
  let ragged = 0.012 * (fbm(uv, 40, 2, 81) - 0.5);
  let c1 = exp(-max(wide + ragged, 0.0) / 0.012);
  let c2 = exp(-max(fine + ragged, 0.0) / 0.007);
  var h = 0.030 * lumps + 0.020 * ropy * fold + 0.0055 * rind + 0.012 * pits;
  // The slabs between the wide cracks lie a little askew and dip at their edges.
  h -= 0.016 * c1 + 0.006 * c2;
  h += 0.010 * smoothstep(0.0, 0.05, wide);
  return vec2f(h, max(0.5 * c1 + 0.5 * step(0.02, c1) * c1, 0.5 * c2));
}

// The melt's film at `uv`: x its height (m), y the film (0 bare, 1 a thick fold), z its splits.
fn melt_at(uv: vec2f) -> vec3f {
  let a = vec2f(fbm(uv, 2, 4, 101), fbm(uv, 2, 4, 111)) - 0.5;
  let b = vec2f(fbm(uv + 0.35 * a, 4, 3, 121), fbm(uv + 0.35 * a, 4, 3, 131)) - 0.5;
  let q = uv + 0.26 * a + 0.16 * b;
  // Pleats: the skin drawn together across the way it was pulled, crowded where it is thick.
  let sheet = smoothstep(0.34, 0.68, fbm(q, 3, 4, 151));
  let along = q.x * 7.0 + 5.0 * a.y + 3.0 * b.x;
  let pleat = abs(fract(along) * 2.0 - 1.0);
  let fold = pow(1.0 - pleat, 1.6);
  let ridge = 1.0 - abs(2.0 * fbm(q, 6, 4, 141) - 1.0);
  let thread = pow(ridge, 7.0);
  let film = clamp(0.5 * thread + sheet * (0.70 + 0.30 * fold), 0.0, 1.0);
  let split = exp(-net(q, 7, 181) / 0.010) * sheet;
  return vec3f(0.020 * sheet * fold + 0.008 * thread + 0.004 * fbm(q, 16, 3, 161), film, split);
}

@compute @workgroup_size(8, 8)
fn cs_crust(@builtin(global_invocation_id) id: vec3u) {
  let side = f32(textureDimensions(skin_out).x);
  let uv = (vec2f(id.xy) + 0.5) / side;
  let e = 1.0 / side;
  let c = crust_at(uv);
  let hx = crust_at(uv + vec2f(e, 0.0)).x - crust_at(uv - vec2f(e, 0.0)).x;
  let hz = crust_at(uv + vec2f(0.0, e)).x - crust_at(uv - vec2f(0.0, e)).x;
  let slope = vec2f(hx, hz) / (2.0 * e * kSkinTile);
  textureStore(skin_out, id.xy, vec4f(slope, c.y, clamp(c.x / 0.055, 0.0, 1.0)));
}

@compute @workgroup_size(8, 8)
fn cs_melt(@builtin(global_invocation_id) id: vec3u) {
  let side = f32(textureDimensions(skin_out).x);
  let uv = (vec2f(id.xy) + 0.5) / side;
  let e = 1.0 / side;
  let c = melt_at(uv);
  let hx = melt_at(uv + vec2f(e, 0.0)).x - melt_at(uv - vec2f(e, 0.0)).x;
  let hz = melt_at(uv + vec2f(0.0, e)).x - melt_at(uv - vec2f(0.0, e)).x;
  let slope = vec2f(hx, hz) / (2.0 * e * kSkinTile);
  textureStore(skin_out, id.xy, vec4f(slope, c.y, c.z));
}

@compute @workgroup_size(8, 8)
fn cs_half(@builtin(global_invocation_id) id: vec3u) {
  let p = vec2i(id.xy) * 2;
  let sum = textureLoad(skin_over, p, 0) + textureLoad(skin_over, p + vec2i(1, 0), 0) +
            textureLoad(skin_over, p + vec2i(0, 1), 0) + textureLoad(skin_over, p + vec2i(1, 1), 0);
  textureStore(skin_out, id.xy, 0.25 * sum);
}
