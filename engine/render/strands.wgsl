// THE STRANDS (render/strands.hpp): trails as lengths of gas between nodes.
//
// A length of gas is a line smeared by a bell: at every point the smoke is the sum of what each
// inch of the line spread to there. Along a pixel's ray that adds up in closed form, a bell of the
// ray's distance to the line times a difference of two error functions along it, so two lengths
// sharing a node add up to one with no seam, no bead and no step, at any angle and any distance;
// and the same error function cuts it off softly at a wall behind and at the eye in front.
//
// The gas's own noise is read where the gas was LAID, stretched as the thread widened, so a
// billow grows and drifts with its smoke. Two looks at it a pixel: how much is there, and how much
// lies toward the light.
//
// One blend: `colour.rgb + picture x (1 - colour.a)`; a glow carries no alpha.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/gas_lights.wgsl"

struct Node {
  at: vec3f,
  born: f32,
  light: vec3f,
  kind: u32,
  drift: vec3f,
  along: f32,
  prev: u32,
  serial: u32,
  seed: u32,
  tint: u32,
}
struct Gust {
  at: vec3f,
  t: f32,
  reach: f32,
  push: f32,
  pad: vec2f,
}
struct Look {
  width: f32,
  spread: f32,
  thick: f32,
  keep: f32,
  rise: f32,
  wander: f32,
  broken: f32,
  life: f32,
  albedo: vec3f,
  burns: f32,
  glow: vec3f,
  glow_s: f32,
  glow_m: f32,
  bubbles: f32,
  coil: f32,  // m out from the thread
  turn: f32,  // radians a metre
  stir: f32,  // m/s past which what seeps is stirred into nothing; 0 the look does not seep
  pad0: f32,
  pad1: f32,
  pad2: f32,
}
struct Params {
  now: f32,
  pixel: f32,
  lit: f32,  // how many `lights`
  pad: f32,
  gusts: array<Gust, 8>,
  lights: array<vec4f, 16>,  // this frame's lights on the gas (wgsl/gas_lights.wgsl), two a light
  looks: array<Look, 13>,
}

@group(1) @binding(0) var<uniform> strands: Params;
@group(1) @binding(1) var<storage, read> nodes: array<Node>;
@group(1) @binding(2) var scene_depth: texture_depth_2d;

const kWet = 256u;
const kNone = 0xffffffffu;
const kBell = 2.6;     // the card's half width, in the bell's
const kRoot2 = 1.41421356;

fn strand_dealt(seed: u32, salt: u32) -> f32 {
  var x = (seed ^ (salt * 2654435761u)) * 747796405u + 2891336453u;
  x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
  return f32(((x >> 22u) ^ x) & 0xffffu) / 65535.0;
}

// render/strand.cpp's strand_place, from the eye, and the blasts' push over it.
fn strand_place(l: Look, n: Node, age: f32) -> vec3f {
  let thrown = 0.09 * (1.0 - exp(-age / 0.09));
  let lift = l.rise * (age - 0.3 * (1.0 - exp(-age / 0.3)));
  let s = f32(n.seed & 1023u) * 0.37;
  let a = n.along * 2.1;
  let b = n.along * 5.3;
  let eddy = vec3f(sin(a + s + age * 1.1) + 0.5 * sin(b + s * 1.7 - age * 2.3),
                   0.6 * sin(a * 1.3 + s * 2.3) + 0.4 * sin(b * 0.8 + s),
                   cos(a * 0.9 + s * 1.3 - age) + 0.5 * cos(b * 1.1 + s * 0.6));
  var p = n.at + n.drift * thrown + eddy * (l.wander * pow(max(age, 1e-4), 1.2)) +
          vec3f(0.0, lift, 0.0);
  for (var k = 0u; k < 8u; k++) {
    let g = strands.gusts[k];
    let since = strands.now - g.t;
    if (g.push <= 0.0 || since <= 0.0 || n.born > g.t || since > 4.0) {
      continue;
    }
    let away = p - g.at;
    let far = length(away);
    p += away / max(far, 0.05) * (g.push * exp(-far * far / (g.reach * g.reach)) *
                                  (1.0 - exp(-since / 0.12)));
  }
  return p - frame.eye.xyz;
}

struct GasOut {
  @builtin(position) position: vec4f,
  @location(0) @interpolate(flat) a: vec4f,       // one end from the eye; its bell
  @location(1) @interpolate(flat) b: vec4f,       // the other
  @location(2) @interpolate(flat) seat_a: vec4f,  // its seat in the noise; how thick it is there
  @location(3) @interpolate(flat) seat_b: vec4f,
  @location(4) @interpolate(flat) light: vec4f,   // on it; the look
  @location(5) @interpolate(flat) ages: vec4f,    // the ends' ages, s; the noise's scale; wet
  @location(6) @interpolate(flat) glow: vec3f,
  @location(7) @interpolate(flat) coil: vec4f,    // the turn it has made at the first end; out to; its
                                                  // rate; m along the strand
  @location(8) flash: vec3f,  // what this frame's flashes add to the light on it
}

// How thick the gas of a node still is: thinner as it widens, then gone.
fn strand_thick(l: Look, width: f32, age: f32, wet: bool) -> f32 {
  let life = l.life * select(1.0, 0.45, wet);
  let x = clamp(age / life, 0.0, 1.0);
  let gone = 1.0 - smoothstep(l.keep, 1.0, x);
  return l.thick * (l.width / width) * gone * gone;
}

// render/strand.cpp's strand_stirred: what a seeping thing on the move leaves of its smoke.
fn strand_stirred(l: Look, n: Node) -> f32 {
  if (l.stir <= 0.0) {
    return 1.0;
  }
  let held = 1.0 / (1.0 + dot(n.drift, n.drift) / (l.stir * l.stir));
  return held * held;
}

@vertex
fn vs_gas(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> GasOut {
  var o: GasOut;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  let n1 = nodes[iid];
  let count = arrayLength(&nodes);
  if (n1.prev == kNone) {
    return o;
  }
  let n0 = nodes[n1.prev % count];
  let l = strands.looks[n1.kind & 255u];
  let age1 = max(strands.now - n1.born, 0.0);
  let age0 = max(strands.now - n0.born, 0.0);
  if (n0.serial != n1.prev || age1 > l.life) {
    return o;
  }
  let wet = (n1.kind & kWet) != 0u;
  let w0 = sqrt(l.width * l.width + l.spread * l.spread * age0);
  let w1 = sqrt(l.width * l.width + l.spread * l.spread * age1);
  let p0 = strand_place(l, n0, age0);
  let p1 = strand_place(l, n1, age1);
  // The card: along the length as it is seen, a bell and a half past each end, wide enough for
  // whichever end is nearer.
  let mid = 0.5 * (p0 + p1);
  let e = mid / max(length(mid), 1e-4);
  let u = p1 - p0;
  let flat_u = u - e * dot(u, e);
  var ex = cross(e, vec3f(0.0, 1.0, 0.0013));
  if (dot(flat_u, flat_u) > 1e-8) {
    ex = flat_u;
  }
  ex = normalize(ex);
  let ey = cross(e, ex);
  let end = array<u32, 6>(0u, 1u, 1u, 0u, 1u, 0u)[vid];
  let side = array<f32, 6>(-1.0, -1.0, 1.0, -1.0, 1.0, 1.0)[vid];
  let p = select(p0, p1, end == 1u);
  var w = select(w0, w1, end == 1u) * kBell;
  let out_to = l.coil * (1.0 - exp(-age1 / 0.16)) * (1.0 + 0.5 * age1);
  w = max(w, out_to * 1.25 + 0.02 * sign(l.coil));
  let dist = length(p);
  w *= 1.0 + min(w / max(dist - w, 0.2), 1.0);
  // Never under a pixel, thinner in what it holds instead.
  let least = dist * strands.pixel;
  w = max(w, least * 1.5);
  o.position = frame.view_proj *
               vec4f(p + ex * (w * select(-1.0, 1.0, end == 1u)) + ey * (w * side), 1.0);
  // The noise's cells about as big as the bell gets.
  let grown = l.width + l.spread * 0.55;
  let scale = 0.06 / grown;
  let jump = vec3f(strand_dealt(n1.seed, 1u), strand_dealt(n1.seed, 2u), strand_dealt(n1.seed, 3u));
  o.a = vec4f(p0, max(w0, least * 0.5));
  o.b = vec4f(p1, max(w1, least * 0.5));
  // What seeps from a thing that stands still was all laid in one place: the noise runs on up it.
  let up = select(vec3f(0.0), vec3f(0.31, 0.9, 0.17), l.stir > 0.0);
  o.seat_a = vec4f((n0.at + up * n0.along) * scale + jump,
                   strand_thick(l, w0, age0, wet) * strand_stirred(l, n0) * w0 / o.a.w);
  o.seat_b = vec4f((n1.at + up * n1.along) * scale + jump,
                   strand_thick(l, w1, age1, wet) * strand_stirred(l, n1) * w1 / o.b.w);
  o.light = vec4f(0.5 * (n0.light + n1.light) * white_luminance(), f32(n1.kind & 255u));
  o.flash = vec3f(0.0);
  for (var k = 0u; k < u32(strands.lit); k++) {
    // At this end, so the light runs on from one length into the next.
    o.flash += gas_light(p + frame.eye.xyz, select(w0, w1, end == 1u) * 2.0, strands.lights[2u * k],
                         strands.lights[2u * k + 1u]) * white_luminance();
  }
  o.glow = l.glow;
  if (n1.tint != 0u) {
    // Its own colour, as bright as the look's.
    let c = unpack4x8unorm(n1.tint).zyx;
    let c2 = c * c + 0.03;
    o.glow = c2 * (max(l.glow.x, max(l.glow.y, l.glow.z)) / max(c2.x, max(c2.y, c2.z)));
  }
  o.coil = vec4f(n0.along * l.turn + 6.2831853 * jump.x, out_to,
                 (n1.along - n0.along) * l.turn / max(length(u), 1e-3), n0.along);
  o.ages = vec4f(age0, age1, scale * grown, select(0.0, 1.0, wet));
  return o;
}

// The error function to three thousandths.
fn strand_erf(x: f32) -> f32 {
  let c = clamp(x, -4.0, 4.0);
  return tanh(c * (1.12838 + 0.10277 * c * c));
}

struct Pixel {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_gas(in: GasOut) -> Pixel {
  let l = strands.looks[u32(in.light.w + 0.5)];
  let uv = in.position.xy * frame.size.zw;
  let d = view_ray(frame, uv);
  // Where the ray and the line of the length come nearest.
  let u = in.b.xyz - in.a.xyz;
  let len = max(length(u), 1e-4);
  let axis = u / len;
  let along_ray = dot(axis, d);
  let across2 = max(1.0 - along_ray * along_ray, 2e-3);
  let across = sqrt(across2);
  let ad = dot(in.a.xyz, d);
  let s = (ad * along_ray - dot(in.a.xyz, axis)) / across2;
  let k = clamp(s / len, 0.0, 1.0);
  let on = in.a.xyz + axis * (k * len);
  let t = max(dot(on, d), 0.0);
  let bell = mix(in.a.w, in.b.w, k);
  let near = ad + s * along_ray;
  let off_line = near * d - in.a.xyz - axis * s;
  let x2 = dot(off_line, off_line) / (bell * bell);
  // The two ends' share of it, seen along the ray. Looked down from behind, as the one who fired it
  // looks, a trail would be a wall of its own smoke: its depth end on is held low.
  let share = 0.5 * (strand_erf((len - s) * across / (kRoot2 * bell)) +
                     strand_erf(s * across / (kRoot2 * bell))) / max(across, 0.5) *
              mix(0.13, 1.0, smoothstep(0.05, 0.6, across));
  let coiled = in.coil.y > 0.0;
  if ((x2 > 6.7 && !coiled) || (share < 1e-3 && !coiled)) {
    discard;
  }
  // What is behind it, and the eye in it.
  var seen = smoothstep(0.12, 0.9, t);
  let z = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  if (z > 0.0) {
    let w = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, z, 1.0);
    seen *= 0.5 + 0.5 * strand_erf((length(w.xyz / w.w) - t) / (kRoot2 * bell));
  }
  let age = mix(in.ages.x, in.ages.y, k);
  var hot = exp(-age / l.glow_s);
  if (l.burns > 0.5) {
    // A flame ends: drawn in to a point that leaps to and fro, and the smoke starts from there. By
    // the gas's own clock, so it slows with a slowed scene, and a few times a second: faster than
    // a film's pictures follow, it would only flicker.
    let leap = 1.0 + 0.1 * sin(strands.now * 23.0) + 0.06 * sin(strands.now * 37.0 + 1.3);
    let left = clamp(1.0 - age / (1.7 * l.glow_s * leap), 0.0, 1.0);
    hot *= left * left;
  }
  // Nothing at the card's edge.
  let rim = 1.0 - smoothstep(3.6, 6.7, x2);
  let body = exp(-0.5 * x2) * rim;
  // The gas's own seat in the noise, widened with it.
  let off = (t * d - on) / bell;
  let seat = mix(in.seat_a.xyz, in.seat_b.xyz, k) + off * in.ages.z;
  let n = textureSampleLevel(cloud_noise, linear_repeat, seat, 0.0).rg;
  let clump = 0.65 * n.r + 0.35 * n.g;
  let torn = l.broken * (1.0 - exp(-age / 0.07));
  let billow = smoothstep(0.0, 1.0, body * 1.15 - (1.0 - clump) * 2.0 + 0.66) * 1.75;
  // Hot gas is clear: it takes a moment to turn to smoke, so the flame stands alone at its root.
  let formed = smoothstep(0.016, 0.1, age);
  let there = mix(1.0, billow, torn);
  var o: Pixel;
  var a = 0.0;
  var rgb = vec3f(0.0);
  if (l.thick > 0.0) {
    let depth = mix(in.seat_a.w, in.seat_b.w, k) * body * share * there * formed * seen;
    a = 1.0 - exp(-depth);
    if (a > 0.002) {
      // Toward the light (from above and a little aside, as a room's is): what lies that way.
      let to = vec3f(0.33, 0.87, 0.37);
      let over = textureSampleLevel(cloud_noise, linear_repeat, seat + to * 0.045, 0.0).r;
      let round_ = dot(off, to) * 0.22;
      let shade = clamp(0.86 + round_ + (n.r - over) * 1.15 * torn - 0.1 * min(depth, 1.5), 0.4, 1.3);
      var white = l.albedo;
      if (in.ages.w > 0.5) {
        white = vec3f(0.75, 0.8, 0.82);  // steam and torn water, whatever burnt
      }
      // Its own fire lights the smoke round it.
      let lit = (in.light.rgb + in.flash) * shade + in.glow * white_luminance() * (0.12 * exp(-age / (3.0 * l.glow_s)));
      rgb = white * lit * a;
    }
  }
  let ember = dot(in.glow, in.glow) > 0.0 && hot > 0.004;
  if (ember) {
    // The glow's own thinner bell, drawn out to a point, and its colour cooling.
    let g = l.glow_m * (0.12 + 0.88 * sqrt(hot));
    let wide = max(g, 0.55 * t * strands.pixel);
    let gx = exp(-0.5 * x2 * bell * bell / (wide * wide)) * rim * share * g / wide;
    var c = in.glow;
    if (l.burns > 0.5) {
      c *= vec3f(1.0, 0.25 + 0.75 * hot, hot * hot);
    }
    let streaked = mix(1.0, 0.35 + 1.3 * clump, l.broken * (1.0 - hot));
    // A white heart where it is brightest.
    let bright = hot * gx * streaked;
    c = mix(c, vec3f(dot(c, vec3f(0.34))), 0.55 * bright * bright);
    rgb += c * (bright * seen * white_luminance()) * (1.0 - 0.6 * a);
  }
  if (coiled) {
    // THE COIL: where the ray goes through the tube it lies on, how far off the wound line it is
    // there, before and behind; exact from any side, and down the thread too.
    let faint = exp(-age / 0.32);
    let r = in.coil.y;
    let d2 = dot(off_line, off_line);
    let half = sqrt(max(r * r - d2, 0.0)) / across;
    let ux = normalize(cross(axis, vec3f(0.21, 0.93, 0.3)));
    let uy = cross(axis, ux);
    let thin = max(0.007 + 0.012 * age, 0.6 * near * strands.pixel);
    let rate = in.coil.z;
    let slope = r * r * rate / (1.0 + r * r * rate * rate);
    var lines = 0.0;
    for (var side = -1.0; side < 1.5; side += 2.0) {
      let h = (near + side * half) * d - in.a.xyz;
      let sh = dot(h, axis);
      var turn = atan2(dot(h, uy), dot(h, ux)) - in.coil.x - sh * rate;
      turn -= 6.2831853 * round(turn / 6.2831853);
      // The line's own nearest place, and how far the ray passes from it.
      var sl = sh + turn * slope;
      var miss = vec3f(0.0);
      var tc = 0.0;
      for (var step_ = 0; step_ < 3; step_++) {
        let at = in.coil.x + sl * rate;
        let c = in.a.xyz + axis * sl + (ux * cos(at) + uy * sin(at)) * r;
        tc = dot(c, d);
        miss = c - d * tc;
        if (step_ < 2) {
          let way = axis + (uy * cos(at) - ux * sin(at)) * (r * rate);
          let flat_way = way - d * dot(way, d);
          sl -= clamp(dot(miss, flat_way) / max(dot(flat_way, flat_way), 0.02), -0.6 / rate, 0.6 / rate);
        }
      }
      if (sl < 0.0 || sl >= len) {
        continue;
      }
      // Too far to tell the turns apart it is a haze of the same light.
      let blur = clamp(near * strands.pixel * rate * 0.7 / across, 0.0, 1.0);
      let line = exp(-0.5 * dot(miss, miss) / (thin * thin)) * smoothstep(0.15, 0.6, tc) *
                 smoothstep(0.0, 0.7, in.coil.w + sl);
      lines = max(lines, mix(line, min(thin * rate * 0.4, 0.5) * select(0.0, 1.0, half > 0.0), blur));
    }
    let bits = smoothstep(0.2, 0.75, clump + 0.5 * faint - 0.1);
    rgb += in.glow * (0.55 * lines * faint * bits * seen * white_luminance());
  }
  o.colour = vec4f(rgb, a);
  o.motion = vec4f(0.0, 0.0, clamp(0.45 * a + select(0.0, 0.6 * hot, ember), 0.0, 0.8), 0.0);
  return o;
}

// ── The bubbles ──

struct BubbleOut {
  @builtin(position) position: vec4f,
  @location(0) q: vec2f,
  @location(1) @interpolate(flat) light: vec4f,
}

const kQuad = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0),
                              vec2f(-1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, 1.0));

const kBubbleVerts = 36u;
const kFizzLife = 0.2;  // s: the longest a fuse's spark burns

// A FUSE'S FIZZ, quad `j`: 0 the burning end itself, the rest sparks spat from it, each born again
// and again at its own moment, somewhere new every time. `n` is the node riding on the thing.
fn fizz(n: Node, l: Look, j: u32, vert: u32) -> BubbleOut {
  var o: BubbleOut;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  if ((n.kind & kWet) != 0u || strands.now - n.born > 0.1) {
    return o;
  }
  let q = kQuad[vert];
  let root = n.at - frame.eye.xyz;
  let dist = max(length(root), 1e-3);
  let e = -root / dist;
  if (j == 0u) {
    let right = normalize(cross(vec3f(0.0, 1.0, 0.001), e));
    let leap = 0.75 + 0.25 * sin(strands.now * 91.0 + f32(n.seed & 63u)) * sin(strands.now * 37.0);
    let r = 0.032 * leap;
    o.position = frame.view_proj *
                 vec4f(root + e * 0.03 + (right * q.x + cross(e, right) * q.y) * r, 1.0);
    o.q = q;
    o.light = vec4f(l.glow * (leap * white_luminance()), -1.0);
    return o;
  }
  let life = kFizzLife * (0.35 + 0.65 * strand_dealt(n.seed, 40u + j));
  let turn = strands.now / life + strand_dealt(n.seed, 60u + j);
  let born = u32(floor(turn));
  let seed = n.seed ^ (born * 7919u + j * 131u);
  let age = fract(turn) * life;
  let way = vec3f(strand_dealt(seed, 21u), strand_dealt(seed, 22u), strand_dealt(seed, 23u)) * 2.0 -
            vec3f(1.0, 0.55, 1.0);
  let v = way * (1.0 + 2.6 * strand_dealt(seed, 24u));
  let old = max(age - 0.016, 0.0);
  let head = root + v * age - vec3f(0.0, 4.9 * age * age, 0.0);
  let tail = root + v * old - vec3f(0.0, 4.9 * old * old, 0.0);
  let along = (head - tail) / max(length(head - tail), 1e-4);
  let across = normalize(cross(along, e) + vec3f(1e-5, 0.0, 0.0));
  let wide = max(0.0011, 0.6 * dist * strands.pixel);
  o.position = frame.view_proj * vec4f(mix(tail, head, 0.5 + 0.5 * q.x) + across * (wide * q.y), 1.0);
  o.q = q;
  let x = age / life;
  let c = l.glow * vec3f(1.0, 1.0 - 0.5 * x, 1.0 - 0.8 * x);
  o.light = vec4f(c * ((1.0 - x * x) * min(1.0, 0.3 + 0.0011 / wide) * white_luminance()), -2.0);
  return o;
}

@vertex
fn vs_bubble(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> BubbleOut {
  var o: BubbleOut;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  let n = nodes[iid];
  let l = strands.looks[n.kind & 255u];
  if (vid >= kBubbleVerts) {
    return fizz(n, l, (vid - kBubbleVerts) / 6u, vid % 6u);
  }
  let j = vid / 6u;
  if ((n.kind & kWet) == 0u || f32(j) >= l.bubbles || n.prev == kNone) {
    return o;
  }
  let m = nodes[n.prev % arrayLength(&nodes)];
  if (m.serial != n.prev) {
    return o;
  }
  // Each somewhere on the length, let go a little late, on its own way up.
  let seed = n.seed ^ (n.serial * 977u + j * 131u);
  let r0 = strand_dealt(seed, 11u);
  let radius = 0.004 + 0.016 * r0 * r0;
  let life = max(l.life, 0.9) * (0.6 + 0.4 * strand_dealt(seed, 12u));
  let age = strands.now - n.born - 0.1 * strand_dealt(seed, 13u);
  if (age < 0.0 || age > life) {
    return o;
  }
  let p = mix(m.at, n.at, strand_dealt(seed, 14u)) - frame.eye.xyz;
  let way = vec3f(strand_dealt(seed, 15u), strand_dealt(seed, 16u), strand_dealt(seed, 17u)) - 0.5;
  let rise = (0.18 + 8.0 * radius) * (age - 0.12 * (1.0 - exp(-age / 0.12)));
  let turn = age * (8.0 + 5.0 * r0) + 20.0 * r0;
  let c = p + way * (0.05 + 2.0 * l.width) * 2.0 * (1.0 - exp(-age * 5.0)) +
          vec3f(sin(turn) * radius * 1.8, rise, cos(turn * 0.9) * radius * 1.8);
  let dist = max(length(c), 1e-3);
  let e = -c / dist;
  let right = normalize(cross(vec3f(0.0, 1.0, 0.001), e));
  let q = kQuad[vid % 6u];
  let least = dist * strands.pixel * 0.7;
  let wide = max(radius, least);
  o.position = frame.view_proj * vec4f(c + (right * q.x + cross(e, right) * q.y) * wide, 1.0);
  o.q = q;
  let cover = radius / wide;
  o.light = vec4f(n.light * white_luminance(),
                  cover * cover * (1.0 - smoothstep(life - 0.25, life, age)));
  return o;
}

@fragment
fn fs_bubble(in: BubbleOut) -> Pixel {
  if (in.light.w < 0.0) {
    // A fuse's fizz, all light: its burning end a small white heart in a glow, its sparks streaks.
    var f: Pixel;
    let d2 = dot(in.q, in.q);
    let heart = exp(-d2 * 26.0);
    let round_ = max(1.0 - d2, 0.0);
    let glow = in.light.rgb * (0.16 * round_ * round_ * exp(-d2 * 3.0)) +
               mix(in.light.rgb, vec3f(max(in.light.r, max(in.light.g, in.light.b))), 0.5) * heart;
    let streak = in.light.rgb * ((1.0 - in.q.y * in.q.y) * smoothstep(-1.0, 0.7, in.q.x));
    f.colour = vec4f(select(streak, glow, in.light.w > -1.5), 0.0);
    f.motion = vec4f(0.0, 0.0, 0.8, 0.0);
    return f;
  }
  let r2 = dot(in.q, in.q);
  if (r2 >= 1.0) {
    discard;
  }
  // A ball of air: clear in the middle, its rim bright, one glint and the light through it.
  let rim = r2 * r2 * r2;
  let g = in.q - vec2f(-0.35, 0.45);
  let h = in.q - vec2f(0.3, -0.5);
  let bright = 0.8 * rim + 1.8 * exp(-dot(g, g) * 40.0) + 0.2 * exp(-dot(h, h) * 9.0);
  var o: Pixel;
  o.colour = vec4f(in.light.rgb * (bright * in.light.a), 0.3 * rim * in.light.a);
  o.motion = vec4f(0.0, 0.0, 0.7 * in.light.a, 0.0);
  return o;
}
