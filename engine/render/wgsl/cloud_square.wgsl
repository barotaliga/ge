// ── The dome: every direction a layer is seen in, on a square ──
// The horizon at the edges (a little under it, kDomeDip rad), overhead (or, from over the layer,
// straight down) in the middle, finer toward the horizon where cloud is far and small.
const kDomeDip = 0.02;
const kDomeBend = 0.7;

// `down`: -1 for a layer under the eye.
fn dome_uv(d: vec3f, down: f32) -> vec2f {
  let e = asin(clamp(d.y * down, -1.0, 1.0));
  let t = clamp((e + kDomeDip) / (0.5 * PI + kDomeDip), 0.0, 1.0);
  let r = 1.0 - pow(t, kDomeBend);
  return 0.5 + 0.5 * r * d.xz / max(max(abs(d.x), abs(d.z)), 1e-6);
}

fn dome_dir(uv: vec2f, down: f32) -> vec3f {
  let s = uv * 2.0 - 1.0;
  let r = clamp(max(abs(s.x), abs(s.y)), 1e-5, 1.0);
  let e = pow(1.0 - r, 1.0 / kDomeBend) * (0.5 * PI + kDomeDip) - kDomeDip;
  return vec3f(normalize(s) * cos(e), sin(e) * down).xzy;
}
