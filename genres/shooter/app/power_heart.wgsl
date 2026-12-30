// THE HEART (power_skins.wgsl's kMend, included by it): one who heals has a life in him that cannot
// be put out. His body has gone clear as dark glass; in it a heart beats behind the ribs, seen
// right through him, and each beat runs out along his veins to the last finger.
//
// - `heart_at`, `heart_beat`: where it is, and how hard it beats now.
// - `heart_shape`, `ribs`: what the eye's line meets in him.
// - `clear_body`: the body's colour, the heart behind it and the veins on it.
//
// ge:summary Regeneration's look: a clear body with a beating heart in it, its veins pulsing
// ge:keywords powerup regeneration heal beating-heart veins pulse translucent x-ray
// ge:skill render shooter
// ge:test tests/shooter_power_skins_test.cpp

fn heart_at(b: Body) -> vec3f {
  if (has_head(b)) {
    let chest = vec3f(mix(b.head.x, b.centre.x, 0.35), b.head.y - b.radius * 0.40, mix(b.head.z, b.centre.z, 0.35));
    return chest + side_of(b) * (b.radius * 0.035);
  }
  return b.centre;
}

// Two strokes close together and a rest, `ago` s back.
fn heart_beat(ago: f32) -> f32 {
  let f = fract((powers.time - ago) * 1.15);
  return exp(-f * 8.0) * smoothstep(0.0, 0.03, f) + 0.65 * exp(-max(f - 0.24, 0.0) * 9.0) * smoothstep(0.24, 0.27, f);
}

// How far `p` is out of an egg at `c` of half sizes `r` leaning by `lean` (below 0: in it).
fn egg(p: vec2f, c: vec2f, r: vec2f, lean: f32) -> f32 {
  let d = p - c;
  let q = vec2f(d.x * cos(lean) + d.y * sin(lean), d.y * cos(lean) - d.x * sin(lean));
  return (length(q / r) - 1.0) * min(r.x, r.y);
}

fn joined(a: f32, b: f32, soft: f32) -> f32 {
  let h = clamp(0.5 + 0.5 * (b - a) / soft, 0.0, 1.0);
  return mix(b, a, h) - soft * h * (1.0 - h);
}

// A true heart, no card's: a leaning fist of muscle, its two chambers over it and the great vessels
// bent out of its top. `p` in its own sizes off its middle; how far out of it.
fn heart_shape(p: vec2f) -> f32 {
  var d = egg(p, vec2f(0.05, -0.18), vec2f(0.62, 0.86), 0.45);
  d = joined(d, egg(p, vec2f(-0.40, 0.34), vec2f(0.34, 0.32), 0.0), 0.12);
  d = joined(d, egg(p, vec2f(0.34, 0.42), vec2f(0.27, 0.24), 0.3), 0.10);
  let arch = max(abs(length(p - vec2f(0.12, 0.72)) - 0.30) - 0.12, 0.62 - p.y);
  let vein = max(abs(p.x + 0.42) - 0.10, max(0.4 - p.y, p.y - 1.12));
  return joined(d, min(arch, vein), 0.08);
}

// The cage of ribs round it, by the eye's line past the chest: bright bones, a spine behind them.
fn ribs(p: vec2f) -> f32 {
  let wide = 1.55 - 0.16 * (p.y + 0.4) * (p.y + 0.4);
  let x = abs(p.x) / wide;
  let y = p.y + 0.95 * x * x - 0.25 * x;
  let row = abs(fract(y * 1.9) - 0.5) * 2.0;
  let bone = smoothstep(0.40, 0.16, row) * smoothstep(1.0, 0.86, x) * smoothstep(-1.75, -1.35, y) * smoothstep(1.55, 1.25, y);
  let spine = smoothstep(0.17, 0.09, abs(p.x)) * (0.6 + 0.4 * smoothstep(0.2, 0.5, abs(fract(p.y * 2.6) - 0.5) * 2.0)) *
              smoothstep(-3.0, -2.4, p.y) * smoothstep(1.9, 1.5, p.y);
  return max(bone, spine * 0.7);
}

fn clear_body(b: Body, in: SkinOut, paint: vec3f, lit: f32, to_eye: vec3f) -> vec3f {
  let n = normalize(in.normal);
  let facing = clamp(dot(n, to_eye), 0.0, 1.0);
  let edge = pow(1.0 - facing, 2.5);
  let heart = heart_at(b);
  // The eye's line through this point, and how it passes the heart.
  let ray = -to_eye;
  let deep = dot(heart, ray);
  let miss = ray * deep - heart;
  let right = normalize(cross(ray, vec3f(0.0, 1.0, 0.001)));
  let up = cross(right, ray);
  let beat = heart_beat(0.0);
  let size = b.radius * select(0.24, 0.150, has_head(b));
  let p = vec2f(dot(miss, right), dot(miss, up)) / size;
  let out = heart_shape(p / (1.0 + 0.15 * beat));
  let whole = smoothstep(0.03, -0.03, out);
  // Rounder toward its middle, cords of muscle and vessels over it.
  let round_ = smoothstep(0.0, -0.45, out);
  let cord = abs(air_noise(vec3f(p.x * 0.5 + p.y * 0.25, p.y * 0.28 - p.x * 0.1, 0.4)).r - 0.5);
  let muscle = (0.25 + 0.75 * round_) * (0.45 + 0.55 * smoothstep(0.01, 0.07, cord));
  let cage = select(0.0, ribs(p), has_head(b));
  let halo = exp(-dot(p, p) * 0.45);
  // Clear, dark, its own paint only a stain in it; bones of light where it is thick.
  let glass = paint * mix(vec3f(0.06), b.rgb * 0.14, 0.5) + room_along(in.at, reflect(-to_eye, n)) * (0.03 + 0.35 * edge);
  let far = distance(in.home, heart) / b.radius;
  let q = in.rest / b.radius * 1.25;
  let bent = q + (air_noise(q * 0.8).r - 0.5) * 0.5;
  let v0 = abs(air_noise(bent * 0.55).r - 0.5);
  let v1 = abs(air_noise(bent * 1.35 + 0.31).r - 0.5);
  let vein = max(exp(-v0 * v0 * 2600.0), 0.7 * exp(-v1 * v1 * 1500.0));
  let pulse = heart_beat(far * 0.42);
  return glass * (1.0 - 0.85 * whole) + (b.rgb * (edge * (0.12 + 0.45 * pulse) + vein * (0.05 + 1.2 * pulse) + halo * (0.05 + 0.32 * beat)) +
                  mix(b.rgb, b.hot, 0.05 + 0.45 * beat * round_) * (whole * (0.7 + 2.6 * beat) * muscle) +
                  mix(b.rgb, b.hot, 0.45) * (cage * (1.0 - 0.8 * whole) * (0.30 + 0.45 * beat)) +
                  b.hot * (vein * pulse * pulse * 0.8)) * lit;
}
