// A LIQUID'S LIGHT AND AIR (render/liquid.hpp), shared by the liquids drawn: the scene mirrored in
// a surface, a gloss's highlight, an oily film's colours, and where the air stands over a body and
// how much of it a ray crosses. After frame.wgsl and liquid_body.wgsl.


// GGX's specular for a roughness `r` with Schlick's Fresnel from `f0`.
fn ggx(n: vec3f, v: vec3f, l: vec3f, r: f32, f0: f32) -> f32 {
  let h = normalize(v + l);
  let nh = max(dot(n, h), 0.0);
  let nv = max(dot(n, v), 1e-3);
  let nl = max(dot(n, l), 0.0);
  let a2 = max(r * r * r * r, 1e-5);
  let d = a2 / (PI * pow(nh * nh * (a2 - 1.0) + 1.0, 2.0));
  let k = r * r * 0.5;
  let g = nv / (nv * (1.0 - k) + k) * nl / (nl * (1.0 - k) + k);
  // Where the eye looks straight down the light the dot rounds to over 1, and a power of what is
  // then below zero is not a number: one pixel of it blooms into a white ball.
  let f = f0 + (1.0 - f0) * pow(1.0 - clamp(dot(v, h), 0.0, 1.0), 5.0);
  return d * g * f / (4.0 * nv);
}

// THE SCENE IN THE SURFACE: the camera-relative ray from `rel` along `r` marched through the
// scene's depth copy, 24 steps growing with the distance out to 80 m, then halved five times down
// onto where it meets the scene: rgb the colour copy there, a the share it counts for (faded
// toward the screen's edges and the march's end); none where it meets nothing, leaves the
// screen or meets the scene under the body's level (which the liquid hides). A point behind the
// scene by more than its own thickness (a metre, more far off) passes behind it.
fn scene_mirror(rel: vec3f, r: vec3f) -> vec4f {
  if (body.fx.x < 0.5) {
    return vec4f(0.0);
  }
  let reach = 80.0;
  // The ray in clip space: a straight line there too, so a step is one product.
  let from_clip = frame.view_proj * vec4f(rel, 1.0);
  let along_clip = frame.view_proj * vec4f(r, 0.0);
  var last = 0.0;
  for (var i = 1; i <= 24; i++) {
    let f = f32(i) / 24.0;
    let s = reach * f * f;
    let clip = from_clip + along_clip * s;
    if (clip.w <= 1e-4) {
      return vec4f(0.0);
    }
    let ndc = clip.xyz / clip.w;
    let uv = vec2f(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    if (any(uv < vec2f(0.0)) || any(uv > vec2f(1.0))) {
      return vec4f(0.0);
    }
    let px = vec2i(uv * frame.size.xy);
    let zs = textureLoad(scene_depth, px, 0).r;
    if (zs > 0.0 && ndc.z < zs) {
      let gap = length(rel + r * s) - behind_distance(px, uv);
      if (gap < max(1.0, 0.15 * s)) {
        // Halve down onto the surface between the last step in front and this one.
        var a = last;
        var b = s;
        for (var k = 0; k < 5; k++) {
          let m = 0.5 * (a + b);
          let cm = from_clip + along_clip * m;
          let um = vec2f(cm.x / cm.w * 0.5 + 0.5, 0.5 - cm.y / cm.w * 0.5);
          let zm = textureLoad(scene_depth, vec2i(clamp(um, vec2f(0.0), vec2f(0.9999)) *
                                                  frame.size.xy), 0).r;
          if (cm.z / cm.w < zm) {
            b = m;
          } else {
            a = m;
          }
        }
        let ch = from_clip + along_clip * b;
        let uh = clamp(vec2f(ch.x / ch.w * 0.5 + 0.5, 0.5 - ch.y / ch.w * 0.5), vec2f(0.0),
                       vec2f(0.9999));
        // What the copy shows under a liquid's level the liquid hides in the picture (the bed
        // under it): no reflection of it.
        let zh = textureLoad(scene_depth, vec2i(uh * frame.size.xy), 0).r;
        let wh = frame.inv_view_proj * vec4f(uh.x * 2.0 - 1.0, 1.0 - uh.y * 2.0, zh, 1.0);
        if (frame.eye.y + wh.y / wh.w < body.info.x - 0.05) {
          return vec4f(0.0);
        }
        let edge = min(min(uh.x, 1.0 - uh.x), min(uh.y, 1.0 - uh.y));
        let share = smoothstep(0.0, 0.08, edge) * (1.0 - smoothstep(0.6, 1.0, b / reach));
        return vec4f(textureLoad(scene_colour, vec2i(uh * frame.size.xy), 0).rgb, share);
      }
    }
    last = s;
  }
  return vec4f(0.0);
}

// A thin film's reflectance at three wavelengths (650, 550, 450 nm) for a thickness `d` nm of
// index 1.45 seen at `cos_v`: the two surfaces' reflections interfering, normalised to 1 mean.
fn film_tint(d: f32, cos_v: f32) -> vec3f {
  let cos_t = sqrt(max(1.0 - (1.0 - cos_v * cos_v) / (1.45 * 1.45), 0.0));
  let path = 4.0 * PI * 1.45 * d * cos_t;
  let r = 1.0 - cos(vec3f(path / 650.0, path / 550.0, path / 450.0));
  return r;
}

// The layer's weight along the camera-relative ray `dir` over [t0, t1] (m): the integral of
// exp(-h / scale), h the height over the level, which is exact for a straight ray.
fn air_layer(dir: vec3f, t0: f32, t1: f32, scale: f32) -> f32 {
  let h0 = max(frame.eye.y + dir.y * t0 - body.info.x, 0.0);
  let h1 = max(frame.eye.y + dir.y * t1 - body.info.x, 0.0);
  let e0 = exp(-h0 / scale);
  let e1 = exp(-h1 / scale);
  if (abs(dir.y) < 1e-3) {
    return 0.5 * (e0 + e1) * (t1 - t0);
  }
  return scale * abs(e0 - e1) / abs(dir.y);
}

// Whether the air stands over cell (i, j) of the body's cover (render/liquid.hpp's LiquidCover):
// 1 open, 0 a floor, a pillar or a bank between its tops; outside the grid, none.
fn cover_cell(i: i32, j: i32) -> f32 {
  let n = vec2i(body.cover_info.xy);
  if (i < 0 || j < 0 || i >= n.x || j >= n.y) {
    return 0.0;
  }
  let k = u32(j * n.x + i);
  let word = body.cover[k / 128u][(k / 32u) % 4u];
  return f32((word >> (k % 32u)) & 1u);
}

// The share of the air standing over a camera-relative plan point: the cover's cells round it
// blended (an edge fades over a cell); 1 where the body has no cover.
fn cover_at(rel_xz: vec2f) -> f32 {
  if (body.cover_info.z < 0.5) {
    return 1.0;
  }
  let w = rel_xz + frame.eye.xz;
  let size = vec2f(body.box.z - body.box.x, body.box.w - body.box.y);
  let c = (w - body.box.xy) / max(size, vec2f(1e-3)) * body.cover_info.xy - 0.5;
  let f = floor(c);
  let t = c - f;
  let i = i32(f.x);
  let j = i32(f.y);
  return mix(mix(cover_cell(i, j), cover_cell(i + 1, j), t.x),
             mix(cover_cell(i, j + 1), cover_cell(i + 1, j + 1), t.x), t.y);
}

// `air_layer` over the cover: the ray's stretch cut in kCoverSteps, each weighted by the share of
// air over its middle.
const kCoverSteps = 8;
fn covered_layer(dir: vec3f, t0: f32, t1: f32, scale: f32) -> f32 {
  if (body.cover_info.z < 0.5) {
    return air_layer(dir, t0, t1, scale);
  }
  var sum = 0.0;
  let dt = (t1 - t0) / f32(kCoverSteps);
  for (var k = 0; k < kCoverSteps; k++) {
    let a = t0 + dt * f32(k);
    let share = cover_at(dir.xz * (a + 0.5 * dt));
    if (share > 0.0) {
      sum += share * air_layer(dir, a, a + dt, scale);
    }
  }
  return sum;
}

// `air_layer` of the heat over the cover: a bend asks for no soft edge, so a step reads the one cell
// under its middle.
fn heat_layer(dir: vec3f, t0: f32, t1: f32) -> f32 {
  if (body.cover_info.z < 0.5) {
    return air_layer(dir, t0, t1, kHeatScale);
  }
  let per = body.cover_info.xy / max(body.box.zw - body.box.xy, vec2f(1e-3));
  let dt = (t1 - t0) / f32(kCoverSteps);
  let from_cell = (frame.eye.xz + dir.xz * (t0 + 0.5 * dt) - body.box.xy) * per;
  let step_cell = dir.xz * dt * per;
  // A step's height at its middle stands for the step: the heat's fall over it, summed.
  let h0 = frame.eye.y + dir.y * (t0 + 0.5 * dt) - body.info.x;
  var e = exp(-max(h0, 0.0) / kHeatScale);
  let fall = exp(-dir.y * dt / kHeatScale);
  var sum = 0.0;
  for (var k = 0; k < kCoverSteps; k++) {
    let c = floor(from_cell + step_cell * f32(k));
    sum += e * cover_cell(i32(c.x), i32(c.y));
    e = min(e * fall, 1.0);
  }
  return sum * dt;
}

// Stir `k`'s plume's weight along the ray: its Gaussian across the axis (radius r) integrated
// through the closest approach, times exp(-h / kStirScale) there, the stretch clipped to [t0, t1].
fn air_plume(dir: vec3f, t0: f32, t1: f32, k: u32) -> f32 {
  let s = body.stirs[k];
  let r = s.z;
  let o = frame.eye.xz - s.xy;
  let d = dir.xz;
  let dd = dot(d, d);
  if (dd < 1e-6) {  // straight down or up: the axis's own column
    return exp(-dot(o, o) / (r * r)) * air_layer(dir, t0, t1, kStirScale);
  }
  let tc = clamp(-dot(o, d) / dd, t0, t1);
  let q = o + d * tc;
  let h = max(frame.eye.y + dir.y * tc - body.info.x, 0.0);
  let across = min(1.7725 * r / sqrt(dd), t1 - t0);  // sqrt(pi) r over the plan's share
  return exp(-dot(q, q) / (r * r) - h / kStirScale) * across;
}
