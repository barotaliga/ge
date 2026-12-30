// CRYSTAL (power_skins.wgsl's kGuard, included by it): one who is guarded has grown stone. His skin
// is cut into facets that each take the room another way, and long six-sided crystals stand out of
// him, clear to their hearts; what strikes him strikes those.
//
// - `vs_crystal`: one crystal, for vs_spikes; `cut_stone`: the stone's colour.
// - `faceted`: his skin's.
//
// ge:summary A guarding power's look: a faceted skin and long six-sided crystals grown out of it
// ge:keywords powerup guard shield resistance crystal facets gem emerald refraction armour
// ge:skill render shooter
// ge:test tests/shooter_power_skins_test.cpp

const kCrystals = 84u;  // of vs_spikes' kSpikes

// Crystal `own` of him at `p`: its side `tri` and that side's `row`, the corner of it `side_` round
// and `end` up.
fn vs_crystal(b: Body, p: Point, own: u32, tri: u32, side_: u32, row: u32, end: u32,
             luck: vec3f) -> SkinOut {
  var o: SkinOut;
  let size = clamp(b.radius, 0.12, 0.9) * fine(b) * b.amount;
  // Few are long; each leans up, as if it had grown to the light.
  let tall = size * (0.07 + 0.25 * luck.x * luck.x * luck.x + 0.05 * luck.y);
  let wide = size * (0.017 + 0.016 * luck.y + 0.022 * luck.x * luck.x);
  let up = normalize(p.normal + (luck - 0.5) * 0.7 + vec3f(0.0, 0.35, 0.0));
  let side = normalize(cross(up, vec3f(0.31, 0.2, 0.93)));
  let across = cross(up, side);
  let s = array<f32, 6>(-0.12, 0.35, 0.74, 1.0, 1.0, 1.0)[min(row + end, 5u)];
  let w = array<f32, 6>(0.86, 1.0, 0.94, 0.0, 0.0, 0.0)[min(row + end, 5u)];
  let a = (f32(min(tri + side_, 6u)) + luck.z) * 1.0471976;
  let mid = (f32(min(tri, 5u)) + 0.5 + luck.z) * 1.0471976;
  let out = side * cos(a) + across * sin(a);
  let flat_ = side * cos(mid) + across * sin(mid);
  // The point is cut off its middle, so no two sides of it are alike.
  let lean = side * ((luck.y - 0.5) * wide) * step(0.99, s);
  o.at = p.at + up * (tall * s) + out * (wide * w) + lean;
  o.home = p.at;
  o.rest = p.rest;
  o.normal = normalize(flat_ + up * select(0.0, wide / (tall * 0.26), row >= 2u));
  o.lift = clamp(s, 0.0, 1.0);
  o.piece = own;
  o.position = on_screen(o.at, b);
  if (own >= kCrystals || tri > 5u) {
    o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  }
  return o;
}

// `deep`: how clear it is there, 0 at the foot to 1.
fn cut_stone(b: Body, at: vec3f, n: vec3f, to_eye: vec3f, luck: f32, deep: f32) -> vec3f {
  let facing = clamp(dot(n, to_eye), 0.0, 1.0);
  let fresnel = 0.06 + 0.94 * pow(1.0 - facing, 4.0);
  let through_ = room_along(at, refract(-to_eye, n, 0.62));
  let back = room_along(at, reflect(-to_eye, n));
  let stain = mix(b.rgb * b.rgb * 0.8 + 0.015, b.rgb * 0.8 + 0.12, 0.15 + 0.65 * deep);
  let glint = pow(max(dot(n, normalize(to_eye + vec3f(0.35, 0.8, 0.2))), 0.0), 60.0);
  // A slow light passes from stone to stone.
  let wake_ = pow(0.5 + 0.5 * sin(powers.time * 1.3 + luck * 6.2831853), 10.0);
  return through_ * stain * 1.3 + back * fresnel * 0.9 +
         (b.rgb * (0.015 + 0.10 * (1.0 - facing) + 0.40 * wake_ * (0.2 + 0.8 * deep) + 0.10 * deep * deep) + b.hot * (glint * 1.1 + 0.05 * deep * deep * deep)) *
             (white_luminance() * b.keys);
}

fn faceted(b: Body, in: SkinOut, paint: vec3f, to_eye: vec3f) -> vec3f {
  let p = piece_at(in.rest / b.cell * 1.7, b.seed);
  let n = normalize(normalize(in.normal) + (p.luck - 0.5) * 0.95);
  let stone = cut_stone(b, in.at, n, to_eye, p.luck.x, 0.15);
  let ridge = exp(-p.edge * p.edge * 700.0);
  return paint * (0.35 + 0.35 * b.rgb) + stone * 0.8 + (b.rgb * 0.09 + b.hot * 0.02) * (ridge * white_luminance() * b.keys);
}
