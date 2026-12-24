// THE EYE UNDER THE ACID (render/slime.hpp; docs/liquids.md § The acid): one triangle over the
// screen. A burning green murk with a short view: clouds of it at two distances slide past one
// another and the bright threads of the marbling hang overhead; strings of bubbles rise through
// it; the surface from below is a rolling lid, bright where it is thin and where it boils, its
// froth dark on it (no window up out of it: only clear water has one). It stings: the picture
// swims, and a pale burn creeps in from the edges and pulses.
//
// ge:summary WGSL: the view from under the acid: murk in depth, bubbles rising, the lid, the sting
// ge:keywords render slime acid under-slime from-below murk bubbles sting burn lid wgsl fs_under
// ge:skill render water
// ge:test tests/render_slime_field_test.cpp
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/liquid_body.wgsl"
#include "render/wgsl/slime_read.wgsl"

struct UnderOut {
  @builtin(position) position: vec4f,
  @location(0) @interpolate(flat) down: vec4f,  // the light on its surface; a white face's luminance
  @location(1) @interpolate(flat) own: vec3f,
  @location(2) @interpolate(flat) hue: vec3f,
}

@vertex
fn vs_under(@builtin(vertex_index) vid: u32) -> UnderOut {
  let p = vec2f(f32((vid << 1u) & 2u), f32(vid & 2u));
  var out: UnderOut;
  out.position = vec4f(p * 2.0 - 1.0, 0.0, 1.0);
  let white = white_luminance();
  var down = white * room_at(frame.eye.xz, body.flow.w) * PI;
  if (body.flow.z > 0.0) {
    down += sky_irradiance(vec3f(0.0, 1.0, 0.0)) * body.flow.z;
    if (frame.sun.y > 0.0) {
      down += sun_light(body.info.x, frame.eye.xz) * body.flow.z * frame.sun.y;
    }
  }
  out.down = vec4f(down, white);
  out.own = slime_own();
  out.hue = slime_hue();
  return out;
}

fn ray_at(uv: vec2f) -> vec3f {
  let ndc = vec2f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
  let p = frame.inv_view_proj * vec4f(ndc, 0.5, 1.0);
  return normalize(p.xyz / p.w);
}

// A cloud at `q`: the pigment's curls in two planes, so it has no grain along the view: x its
// thickness, y how lit it is.
fn cloud(q: vec3f) -> vec2f {
  let a = slime_curl(q.xz * 0.6 + 0.42 * q.y);
  let b = slime_curl(q.zy * 0.9 + 0.3 * q.x + 5.1);
  return vec2f(0.55 * a + 0.45 * b, clamp(0.5 + 1.2 * (b - a), 0.0, 1.0));
}

// Bubbles rising `at` metres off, in columns round the eye: xy the push of the one the ray is on,
// z how lit it is there, w 1 on one.
fn rising(dir: vec3f, turn: f32, at: f32, t: f32) -> vec4f {
  let round = turn * at / 0.16;
  let tall = dir.y / max(length(dir.xz), 0.2) * at + frame.eye.y;
  let col = floor(round);
  let h = hash2(vec2i(i32(col), i32(at * 10.0)));
  if (h.x > 0.45) {
    return vec4f(0.0);
  }
  let speed = 0.25 + 0.45 * h.y;
  let y = (tall - t * speed) / 0.55;
  let row = floor(y);
  let k = hash2(vec2i(i32(col) * 7 + i32(at * 10.0), i32(row)));
  let r = 0.012 + 0.03 * k.x * k.x;
  let sway = 0.03 * sin(y * 3.0 + h.x * 20.0);
  let o = vec2f((fract(round) - 0.5) * 0.16 + sway, (fract(y) - 0.5 + 0.5 * (k.y - 0.5)) * 0.55) / r;
  let d2 = dot(o, o);
  if (d2 > 1.0) {
    return vec4f(0.0);
  }
  let z = sqrt(1.0 - d2);
  return vec4f(o * (1.0 - z), 0.25 + 1.3 * pow(max(dot(vec3f(o, z), normalize(vec3f(-0.3, 0.8, 0.5))), 0.0), 6.0) +
                              0.5 * pow(1.0 - z, 3.0), 1.0);
}

@fragment
fn fs_under(in: UnderOut) -> FragmentOut {
  let t = frame.time.x;
  let uv0 = in.position.xy * frame.size.zw;
  let depth = max(body.info.x - frame.eye.y, 0.0);
  // The thick stuff swims before the eye.
  let swim = vec2f(sin(t * 0.9 + uv0.y * 9.0) + 0.5 * sin(t * 2.3 + uv0.y * 23.0),
                   cos(t * 0.7 + uv0.x * 7.0) + 0.5 * cos(t * 1.9 + uv0.x * 19.0));
  var uv = uv0 + 0.0035 * swim;
  var dir = ray_at(uv);
  let turn = atan2(dir.x, dir.z);
  var lit_bubble = 0.0;
  var on_bubble = 0.0;
  var bubble_far = 1.0;
  for (var k = 0; k < 3; k++) {
    let off = 0.5 + 0.75 * f32(k);
    let b = rising(dir, turn, off, t);
    if (b.w > 0.5) {
      lit_bubble = b.z;
      on_bubble = 1.0;
      bubble_far = off;
      uv += b.xy * vec2f(0.03, -0.03) / off;
      break;
    }
  }
  uv = clamp(uv, vec2f(0.0), vec2f(0.9999));
  dir = ray_at(uv);
  let pixel = vec2i(uv * frame.size.xy);
  let d = behind_distance(pixel, uv);
  let K = body.absorb.rgb;
  let S = max(body.scatter.rgb, vec3f(1e-4));
  // A game's least view: no band thicker than 3 / reach.
  var c = K + S;
  if (body.fx.w > 0.0) {
    c = min(c, vec3f(3.0 / body.fx.w));
  }
  let own = in.own;
  let hue = in.hue;
  let down = in.down.rgb;
  let white = in.down.w;
  let kd = min(sqrt(K * (K + 2.0 * S)), vec3f(0.9));
  // Brighter up toward the lid, dim below.
  let lift = 0.62 + 0.55 * smoothstep(-0.7, 0.9, dir.y);
  let murk = own * down * exp(-kd * depth) / PI * lift * 1.25 +
             body.glow.rgb * frame.world.y / kSunLuxCd;

  let ts = select(1e9, depth / max(dir.y, 1e-5), dir.y > 1e-5);
  var beyond = textureLoad(scene_colour, pixel, 0).rgb * mix(vec3f(1.0), hue, 0.5);
  var path = d;
  if (ts < d) {
    // THE LID: rolling, bright where it is thin, the marbling's threads through it, the froth dark.
    path = ts;
    let xz = dir.xz * ts + frame.eye.xz;
    let s = slime_stuff_at(xz);
    let h = slime_height(xz);
    let roll = clamp(1.0 + 5.0 * h.x + 2.2 * (h.y * 0.6 + h.z * 0.4), 0.3, 2.6);
    let m = slime_marble(xz, path * 0.004 / max(dir.y, 0.1));
    beyond = own * down / PI * (0.22 + 2.6 * m.x * m.x + 1.2 * m.y) * roll;
    beyond += body.glow.rgb * frame.world.y / kSunLuxCd * (0.3 + 2.4 * m.x + 1.5 * m.y);
    beyond *= 1.0 - 0.6 * min(s.g, 1.0);
    beyond = mix(beyond, kStainFresh * down, min(s.a, 1.0) * 0.8);
    beyond += slime_boil(hue, s.r) * white * 0.4 * min(s.r, 1.5);
  }
  // THE MURK in depth: two veils of cloud between the eye and what is seen.
  let through = exp(-c * path);
  // SHAFTS: the light comes down where the marbling overhead is thin, so the murk is streaked by
  // what hangs over each stretch of the ray, and each stretch dims what is behind it.
  var shafts = 0.0;
  for (var k = 0; k < 2; k++) {
    let q = frame.eye.xz + dir.xz * min(0.5 + 1.3 * f32(k), path);
    shafts += smoothstep(0.15, 0.9, slime_curl(q)) * (0.6 - 0.2 * f32(k));
  }
  var seen = beyond * through + murk * mix(0.35, 1.9, shafts) * (1.0 - through);
  for (var k = 1; k >= 0; k--) {
    let off = 0.55 + 1.15 * f32(k);
    if (off < path) {
      let q = (frame.eye.xyz + dir * off) * (1.9 / (0.6 + 0.6 * f32(k))) -
              vec3f(0.05, 0.16 + 0.06 * f32(k), 0.03) * t;
      let drift = cloud(q + vec3f(f32(k) * 3.3));
      seen = mix(seen, murk * mix(0.45, 1.6, drift.y), smoothstep(0.34, 0.74, drift.x) * 0.55);
    }
  }
  if (on_bubble > 0.5) {
    let clear = exp(-0.5 * bubble_far);
    seen = mix(seen, seen * 0.8 + hue * slime_luma(murk) * lit_bubble, clear);
  }
  // THE STING: a pale burn from the edges, throbbing.
  let o = (uv0 - 0.5) * vec2f(1.0, 0.85) * 2.0;
  let ragged = value_noise(vec2f(atan2(o.y, o.x) * 4.0, t * 0.8)) * 0.35;
  let throb = 0.75 + 0.25 * sin(t * 4.2);
  let sting = smoothstep(0.75, 1.45, length(o) + ragged) * throb;
  seen = mix(seen, slime_boil(hue, 1.0) * max(slime_luma(murk) * 2.2, white * 0.12), sting * 0.55);
  var out: FragmentOut;
  out.colour = vec4f(min(seen, vec3f(60000.0)), 1.0);
  out.motion = vec4f(0.0);
  return out;
}
