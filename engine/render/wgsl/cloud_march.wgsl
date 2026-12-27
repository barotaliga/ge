// A RAY THROUGH A CLOUD LAYER (render/cloud_dome.cpp): what the cloud on it does to light, with no
// light's colour in it, so a key's answer is lit by whatever the sun, the moon and the sky are at
// the frame it is drawn in. Needs wgsl/cloud_shape.wgsl and `march` set to the layer.

struct CloudRay {
  // the key light's radiance toward the eye per unit of its illuminance (its phases in it)
  key: f32,
  // the share of the sky's light over it the cloud on the ray sends on, 0 .. 1 - through
  sky: f32,
  through: f32,
  // the mean distance its light comes from (m)
  dist: f32,
}

// Henyey-Greenstein's phase function, per steradian.
fn hg(c: f32, g: f32) -> f32 {
  let g2 = g * g;
  return (1.0 - g2) / (4.0 * PI * pow(max(1.0 + g2 - 2.0 * g * c, 1e-4), 1.5));
}

// The steps a ray may take, and the farthest it marches within a layer (m).
const kRaySteps = 160;
const kRayReach = 45000.0;
// Cloud past this is lost in the haze (m).
const kRayFar = 110000.0;
// The noise's texels across its tile (cloud_shapes.wgsl).
const kShapeTexels = 128.0;

// How far a ray may step through clear air for each unit its form is under zero (m).
fn stride(l: CloudRows) -> f32 {
  let cell = 1.0 / l.shape.w;
  return min(0.3 * cell, mix(0.8, 0.45, l.look.y) * (l.shape.y - l.shape.x));
}

// Under this much let through, every other sample takes the light of the one before.
const kDeepIn = 0.5;

// The light's steps, as shares of its way out.
const kLightSteps = array<f32, 6>(0.02, 0.04, 0.08, 0.15, 0.26, 0.45);

// The optical depth from `p` (rel, and the share of the slab `h`) toward the light.
fn depth_toward(l: CloudRows, rel: vec3f, h: f32, to: vec3f, lod: f32) -> f32 {
  let thick = l.shape.y - l.shape.x;
  // Out of the slab the light meets no more of it: the steps, each longer than the last, fit what
  // is left inside.
  let out_at = select((1.0 - h) / max(to.y, 1e-3), h / max(-to.y, 1e-3), to.y < 0.0) * thick;
  let far = min(out_at, 2.2 * thick);
  var tau = 0.0;
  var at = 0.0;
  for (var s = 0; s < 6; s++) {
    let step = far * kLightSteps[s];
    let mid = at + step * 0.5;
    tau += cloud_shape(l, rel.xz + to.xz * mid, h + to.y * mid / thick, lod + 0.5 * f32(s), s < 2).sigma * step;
    at += step;
  }
  return tau;
}

// The ray along `d` from `march.eye`, no farther than `limit`; `texel` the angle it stands for
// (rad), `jitter` 0..1.
fn march_ray(d: vec3f, limit: f32, texel: f32, jitter: f32) -> CloudRay {
  let l = march_rows();
  let thick = l.shape.y - l.shape.x;
  let y0 = march.eye.y;
  var out: CloudRay;
  out.key = 0.0;
  out.sky = 0.0;
  out.through = 1.0;
  let a = shell_distance(y0, d.y, l.shape.x);
  let b = shell_distance(y0, d.y, l.shape.y);
  var t0 = min(a, b);
  var t1 = max(a, b);
  if (y0 > l.shape.x && y0 < l.shape.y) {
    t0 = 0.0;
    t1 = select(max(a, b), min(a, b), min(a, b) > 0.0);
    if (t1 < 0.0) {
      t1 = kRayReach;
    }
  } else if (t0 < 0.0) {
    // Over the layer and level enough to leave it again without crossing its base.
    if (t1 < 0.0) {
      out.dist = kRayFar;
      return out;
    }
    t0 = t1;
    t1 = t0 + kRayReach;
  }
  t1 = min(min(t1, t0 + kRayReach), limit);
  out.dist = min(t0 + 0.3 * (t1 - t0), kRayFar);
  if (t0 > kRayFar || t1 <= t0) {
    return out;
  }
  let L = march.light.xyz;
  let c = dot(d, L);
  // A droplet's lobe: hard forward, a weak back one; the orders after the first spread rounder.
  let phase = 0.8 * hg(c, 0.75) + 0.2 * hg(c, -0.2);
  let phase2 = hg(c, 0.35);
  let phase3 = hg(c, 0.1);
  let toward = max(L.y, 0.05);
  let top_lit = mix(1.0, max(L.y, 0.05), l.glow.w);
  let reach = stride(l);
  // Near the disc even a millionth of what is behind shows.
  let gone = mix(1e-6, 0.004, smoothstep(0.002, 0.02, 1.0 - c));
  let fine = max(0.004 * thick, 3.0);
  var t = t0 + jitter * fine;
  var weight = 0.0;
  var wdist = 0.0;
  // The last sample's light, and whether the next may take it.
  var lit = 0.0;
  var open = 0.0;
  var again = false;
  for (var k = 0; k < kRaySteps && t < t1; k++) {
    let foot = t * texel;
    let h = (shell_height(y0, d.y, t) - l.shape.x) / thick;
    let rel = d * t;
    let lod = log2(max(foot * march.carry.z * kShapeTexels, 1.0));
    let sh = cloud_shape(l, rel.xz, h, lod, true);
    let least = max(fine, 0.6 * foot);
    if (sh.sigma <= 0.0) {
      var ahead = -sh.form * reach;
      if (l.form.x > 0.0) {
        // An anvil is as thin as a sheet, however deep the slab its tower stands in: no step
        // leaps into it from below, and those near it are as short as a sheet's.
        let under = (0.66 - h) * thick / max(d.y, 0.02);
        ahead = min(ahead, max(select(-0.12 * sh.form * thick, under, h < 0.66), 0.015 * thick + 0.004 * t));
      }
      again = false;  // the next cloud has a light of its own
      t += max(ahead, least);
      continue;
    }
    // Short enough for the light to change little over it, longer the less of it is still seen; short
    // in the skin, where one long step over the thin of it draws the steps' own rings.
    let deep = 0.35 + 0.5 * (1.0 - out.through);
    let dt = min(clamp(deep / sh.sigma, least, mix(0.015, 0.14, clamp(sh.form * 4.0, 0.0, 1.0)) * thick + foot), max(t1 - t, 1.0));
    if (!again) {
      let tau = depth_toward(l, rel, h, L, lod);
      let over = (1.0 - h) * thick;
      let lid = cloud_shape(l, rel.xz, mix(h, 1.0, 0.45), lod + 1.0, false).sigma;
      let tau_up = (0.4 * sh.sigma + 0.6 * lid) * over;
      // The light bent once; bent a few times, its loss and its lobe less each time; and what is
      // left after many, which leaves a sheet as a diffusion does, through its top.
      let slow = mix(1.0 / (1.0 + 0.12 * tau_up / toward) * top_lit, 1.0 / (1.0 + 0.3 * tau), l.look.y);
      // The creases between the lumps take less of the light that has been about a while.
      let hollow = mix(1.0, 0.5, smoothstep(-0.1, 0.6, sh.body) * l.form.y);
      lit = phase * exp(-tau) + 0.9 * phase2 * exp(-0.35 * tau) + 2.7 * phase3 * slow * mix(1.0, hollow, 0.6);
      // Under a storm's kilometres of cloud its base is near black.
      open = mix(0.45 - 0.33 * l.form.x, 1.0, h) * hollow / (1.0 + 0.16 * tau_up);
    }
    // DEEP IN IT, where most of what the eye gets has been gathered, the light is worked out at
    // every other sample: it changes little from one to the next there, and it is most of the work.
    again = !again && out.through < kDeepIn;
    let kept = exp(-sh.sigma * dt);
    let gain = out.through * (1.0 - kept);
    out.key += gain * lit;
    out.sky += gain * open;
    weight += gain;
    wdist += gain * t;
    out.through *= kept;
    if (out.through < gone) {
      out.through = 0.0;
      break;
    }
    t += dt;
  }
  if (weight > 1e-4) {
    out.dist = wdist / weight;
  }
  return out;
}
