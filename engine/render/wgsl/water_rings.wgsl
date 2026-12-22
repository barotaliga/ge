// THE WAKES' RINGS SUMMED (water/wake.hpp's `wake_at` on the GPU): the far field of every ring of
// the body's wake, its crater and jet, at a point and a moment, the waves shorter than asked for
// faded out and their slope variance handed back. Read by the vertex of the surface
// (render/wgsl/water_surface.wgsl) and by the wakes' bake (render/water_wakes.wgsl), which sums
// them once a frame into the map every pixel reads. The includer declares `body` (its `wake`:
// rings, their life, the shortest wave kept, the viscosity) and `rings` (array<Ring>), and PI.
//
// ge:summary The wakes' rings summed on the GPU: far field, crater, jet, faded by the shortest
// ge:keywords water wake rings kelvin crater jet far-field wake_at shared
// ge:skill render water

// A wake's ring (water/wake.hpp): x, z, the moment it was set off, its volume; its source's
// size, its own shortest wave, a body's crater (m across, 0: none) and its depth; its lean (the
// water pushed forward: x, z) and the crater drawn out along it (m), its own life (s; 0: the
// body's); its edge (0 soft, 1 sharp: water/wake.hpp's spectra) and the steepest its waves stand
// (0: no bound), the moment its crater is over (s after it was set off), and in the first ring how
// many of them, from the first, still churn (render/water.wgsl's `churn_at`).
struct Ring {
  at: vec4f,
  more: vec4f,
  lean: vec4f,
  shape: vec4f,
}

const kGravity = 9.80665;

// Where `e` (m from a ring's point) lies against its lean: along it from the drawn-out crater's
// centre and across it (water/wake.cpp's `frame_of`).
fn lean_frame(r: Ring, e: vec2f) -> vec2f {
  let share = length(r.lean.xy);
  if (share <= 0.0) {
    return vec2f(length(e), 0.0);
  }
  let u = r.lean.xy / share;
  return vec2f(dot(e, u) - 0.5 * r.lean.z, e.y * u.x - e.x * u.y);
}

// A ring's crater and the jet after it at `e` (water/wake.cpp's `near_field`): the height.
fn crater_at(r: Ring, e: vec2f, tau: f32) -> f32 {
  let crater = r.more.z;
  let open = 2.0 * sqrt(crater / kGravity);
  let height = 0.6 * r.more.w;
  let jet = 2.0 * sqrt(2.0 * height / kGravity);
  let f = lean_frame(r, e);
  if (tau < open) {
    let q = vec2f(f.x / (crater + 0.5 * r.lean.z), f.y / crater);
    let rho2 = dot(q, q);
    let share = length(r.lean.xy);
    let ahead = 1.0 + share * q.x / sqrt(rho2 + 0.0625);
    return -r.more.w * sin(PI * tau / open) * (1.0 - rho2) * exp(-rho2) * ahead;
  }
  if (tau < open + jet) {
    let wide = crater / 3.0;
    return height * sin(PI * (tau - open) / jet) * exp(-dot(f, f) / (wide * wide));
  }
  return 0.0;
}

// THE WAKES: every ring's far field (water/wake.cpp's `wake_at`: its source's spectrum, its
// front faded in), its waves shorter than
// `shortest` m faded out (and their slopes' variance handed back in `lost`); the height and its
// slope.
fn wake_at(xz: vec2f, t: f32, shortest: f32) -> vec4f {
  var out = vec4f(0.0);  // height, d/dx, d/dz, the slope variance dropped
  let n = u32(body.wake.x);
  let life = body.wake.y;
  for (var i = 0u; i < n; i++) {
    let r = rings[i];
    let tau = t - r.at.z;
    let own_life = select(life, r.lean.w, r.lean.w > 0.0);
    // Done (its far field faded out at its own life, its crater and jet over at shape.z:
    // set_water_wakes leaves those out, but one may end between its hand-ins): nothing to sum.
    if (tau <= 0.0 || (tau >= own_life && tau >= r.shape.z)) {
      continue;
    }
    var e = xz - r.at.xy;
    if (r.more.z > 0.0 && tau < r.shape.z) {
      // The crater's slope by central differences a thousandth of it apart.
      let s = 1e-3 * r.more.z;
      out.x += crater_at(r, e, tau);
      out.y += (crater_at(r, e + vec2f(s, 0.0), tau) - crater_at(r, e - vec2f(s, 0.0), tau)) /
               (2.0 * s);
      out.z += (crater_at(r, e + vec2f(0.0, s), tau) - crater_at(r, e - vec2f(0.0, s), tau)) /
               (2.0 * s);
    }
    let share = length(r.lean.xy);
    if (share > 0.0) {
      e -= 0.5 * r.lean.z * r.lean.xy / share;  // set off from the drawn-out crater's centre
    }
    // The far field past its life or beyond its front (rs >= |e|, so the phase there is under the
    // quarter turn its front fades in from): none.
    let front = kGravity * tau * tau / PI;
    if (tau >= own_life || dot(e, e) > front * front) {
      continue;
    }
    let rs = sqrt(dot(e, e) + r.more.x * r.more.x);
    let phase = kGravity * tau * tau / (4.0 * rs);
    let k = phase / rs;
    let lambda = 6.2831853 / k;
    let lowest = max(body.wake.z, r.more.y);
    // Inside its shortest kept wave (every wave there damped) or before its front: no far field.
    if (lambda <= lowest || phase <= 0.25 * PI) {
      continue;
    }
    let ks = k * r.more.x;
    let spectrum = select(exp(-0.25 * ks * ks), pow(1.0 + 0.5 * ks * ks, -0.75), r.shape.x > 0.0);
    var a = r.at.w * k / (1.4142136 * PI * rs) * spectrum *
            smoothstep(lowest, 2.0 * lowest, lambda) * smoothstep(0.25 * PI, 1.25 * PI, phase) *
            (1.0 - smoothstep(own_life * 0.6666667, own_life, tau)) *
            exp(-2.0 * body.wake.w * k * k * tau);
    if (r.shape.y > 0.0) {
      a = min(a, r.shape.y / k);
    }
    let keep = smoothstep(shortest, 2.0 * shortest, lambda);
    out.w += (1.0 - keep) * 0.5 * (k * a) * (k * a);
    if (keep <= 0.0) {
      continue;
    }
    // The phase taken round in f32 from where it is still exact enough.
    let p = phase - 6.2831853 * floor(phase / 6.2831853);
    // Tipped forward by 1 + lean . e / rs (1 without a lean), its own slope carried by the height.
    let d = dot(e, r.lean.xy);
    let m = 1.0 + d / rs;
    let dm = r.lean.xy / rs - d * e / (rs * rs * rs);
    let h = keep * a * cos(p);
    out.x += h * m;
    out.y += keep * a * k * sin(p) * e.x / rs * m + h * dm.x;
    out.z += keep * a * k * sin(p) * e.y / rs * m + h * dm.y;
  }
  return out;
}
