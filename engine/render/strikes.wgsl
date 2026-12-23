// THE CRATERS (render/strikes.hpp): a box round each hit, whose every pixel is placed on the
// surface by the depth behind it, then marched into the crater's own height field and lit by the
// light on the wall. The result MULTIPLIES the picture (the blend's source alpha) and adds the
// powder's paleness and the heat, so whatever the wall is painted with runs on into the hole.
//
// The crater is a function of the point alone, in the crater's own radii: how the surface breaks
// is `strike_height`'s switch (stone spalls, metal dents, wood splinters, dirt slumps, tile
// shatters, and an energy round leaves a molten pool), its raggedness read out of the frame's
// tileable noise at the hit's own place in it. Far away the finest detail is let go before it can
// shimmer, and a crater under a pixel is not drawn.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/blackbody.wgsl"
#include "render/wgsl/strike_common.wgsl"

@group(1) @binding(2) var strike_depth: texture_depth_2d;

// How far past the crater's own radius its cracks and powder reach, in radii.
const kStrikeApron = 2.6;
const kStrikeBlastApron = 3.6;  // a blast's soot
const kStrikeSteps = 7;

struct MarkOut {
  @builtin(position) position: vec4f,
  @location(0) @interpolate(flat) id: u32,
  @location(1) @interpolate(flat) axis: vec3f,
  @location(2) @interpolate(flat) light: vec3f,
}

const kBoxCorners = array<u32, 36>(0u, 2u, 1u, 1u, 2u, 3u, 4u, 5u, 6u, 5u, 7u, 6u,
                                   0u, 1u, 4u, 1u, 5u, 4u, 2u, 6u, 3u, 3u, 6u, 7u,
                                   0u, 4u, 2u, 2u, 4u, 6u, 1u, 3u, 5u, 3u, 7u, 5u);

@vertex
fn vs_mark(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> MarkOut {
  var o: MarkOut;
  o.id = iid;
  o.position = vec4f(0.0, 0.0, -1.0, 1.0);
  let s = strikes[iid];
  let at = s.at - frame.eye.xyz;
  let dist = length(at);
  // Seen from behind its face, or smaller than a pixel: nothing.
  if (dot(at, s.normal) > 0.0 || s.radius * s.furrow < dist * clock.pixel * 0.7 ||
      (s.kind & kStrikeCutHeld) != 0u) {
    return o;
  }
  let axes = strike_axes(s);
  let c = kBoxCorners[vid];
  let apron = select(kStrikeApron, kStrikeBlastApron, strike_soot(s) > 0.0);
  var half_w = vec3f(s.radius * apron * s.furrow, s.radius * apron,
                     max(s.radius * 0.6, 0.012 + 0.002 * dist));
  if ((s.kind & kStrikeCut) != 0u) {
    half_w = vec3f(s.radius * s.furrow * kCutDust.x, kCutDust.y, half_w.z);
  }
  // Its near faces are drawn, tested against the depth, so a mark behind another wall costs no
  // pixel. An eye that would stand inside the box has its lid lowered to half way down to the wall.
  let aside = abs(vec2f(dot(at, axes[0]), dot(at, axes[1])));
  let within = all(aside < half_w.xy + 0.15);
  let lid = select(half_w.z, min(half_w.z, -0.5 * dot(at, s.normal)), within);
  var q = (vec3f(f32(c & 1u), f32((c >> 1u) & 1u), f32(c >> 2u)) * 2.0 - 1.0) * half_w;
  q.z = min(q.z, lid);
  o.position = frame.view_proj * vec4f(at + axes[0] * q.x + axes[1] * q.y + s.normal * q.z, 1.0);
  o.axis = axes[0];
  o.light = strike_light(s);
  return o;
}

// THE KNAPPED FACES of a stone or tile crater, a ring dealt once a pixel and only where it is
// asked for: two rings of planes, each its way
// out (xy) and how far it stands from the middle (z). Their upper envelope is a pit of flat faces
// meeting in edges, as stone breaks.
const kFacets = 6;
var<private> facets: array<vec3f, 12>;
var<private> dealt: vec2<bool>;

fn strike_facets(s: Strike, ring: i32) {
  if (dealt[ring]) {
    return;
  }
  dealt[ring] = true;
  for (var k = ring * kFacets; k < (ring + 1) * kFacets; k++) {
    let u = u32(k);
    let a = 6.2831853 * (f32(k % kFacets) + 0.9 * strike_dealt(s.seed, 0x100u + u)) / f32(kFacets);
    let far = select(0.62 + 0.5 * strike_dealt(s.seed, 0x120u + u),
                     0.2 + 0.34 * strike_dealt(s.seed, 0x120u + u), k >= kFacets);
    facets[k] = vec3f(cos(a), sin(a), far);
  }
}

// The pit of ring `ring` at `q`: 0 at its rim and past it (rising on), -1 at its middle.
fn strike_pit(q: vec2f, ring: i32) -> f32 {
  var h = -1.0;
  for (var k = ring * kFacets; k < (ring + 1) * kFacets; k++) {
    let f = facets[k];
    h = max(h, dot(q, f.xy) / f.z - 1.0);
  }
  return h;
}

// The crater at `q` (its own radii, x along it): x the height in its depths (0 the wall, negative
// in), y the share of it that is broken open (its fresh inside shows), z how dark the round's own
// smear is, w the cracks (only when `cracks` asks for them: the march and the slope do not).
// `untouched` is left true where the wall is level and whole for a step round `q`: most of a mark is
// its soot and its powder lying on such a wall, and that needs no march, no slope and no shade.
var<private> untouched: bool;

// The grain at `at`, let go of before a pixel is as big.
fn strike_grit(at: vec3f, fine: f32) -> f32 {
  if (fine <= 0.01) {
    return 0.0;
  }
  let g = textureSampleLevel(cloud_noise, linear_repeat, at, 0.0).rg;
  return (0.7 * g.r + 0.6 * g.g - 0.65) * fine;
}

fn strike_height(s: Strike, q_in: vec2f, fine: f32, cracks: bool) -> vec4f {
  let how = s.kind & 15u;
  untouched = false;
  let seat = vec3f(strike_dealt(s.seed, 1u), strike_dealt(s.seed, 2u), strike_dealt(s.seed, 3u));
  var q = q_in;
  if ((s.kind & kStrikeMolten) != 0u) {
    let n = textureSampleLevel(cloud_noise, linear_repeat, vec3f(q * 0.09, 0.0) + seat, 0.0).rg;
    let r = length(q) * (1.0 + 0.7 * (n.r - 0.5));
    let pool = 1.0 - smoothstep(0.42, 0.72, r);
    let lip = exp(-pow((r - 0.74) / 0.1, 2.0));
    untouched = r > 1.15;
    return vec4f(-pool * (0.8 + 0.4 * n.g) + 0.55 * lip, 0.0, 1.0 - smoothstep(0.5, 1.5, r), 0.0);
  }
  if (how == 2u) {
    // Wood: long along the grain (x), torn into fibres across it.
    q = vec2f(q.x * 0.5, q.y * 1.15);
    let f = textureSampleLevel(cloud_noise, linear_repeat,
                               vec3f(q.x * 0.05, q.y * 0.55, 0.0) + seat, 0.0).rg;
    let tear = abs(q.x) * (1.0 + 1.5 * (f.r - 0.5)) + 0.0;
    let r = length(vec2f(tear, q.y));
    let open = 1.0 - smoothstep(0.55, 0.85, r);
    let core = select(1.0 - smoothstep(0.12, 0.24, length(vec2f(q.x * 2.0, q.y))), 0.0,
                      strike_soot(s) > 0.0);
    let lift = exp(-pow((r - 0.85) / 0.14, 2.0)) * smoothstep(0.45, 0.7, f.g);
    untouched = r > 1.5;
    return vec4f(-open * (0.35 + 0.75 * f.r) - core * 0.9 + 0.35 * lift * fine, open, core,
                 fine * open * smoothstep(0.62, 0.72, f.g));
  }
  let n = textureSampleLevel(cloud_noise, linear_repeat, vec3f(q * 0.1, 0.0) + seat, 0.0).rg;
  let r = length(q);
  // Where the broken face's grain is read: grit and small breaks.
  let grain = vec3f(q.y, -q.x * (1.0 + 0.6 * (s.furrow - 1.0)), 0.4) * 0.62 + seat.yzx;
  if (how == 1u) {
    // Metal: a smooth dish, a rolled lip, the paint gone where it stretched.
    // A blast buckles it, creased and out of round.
    let buckled = strike_soot(s) > 0.0;
    let rr = r * (1.0 + select(0.22, 1.1, buckled) * (n.r - 0.5));
    let dish = max(1.0 - rr * rr, 0.0) * select(1.0, 0.45 + 1.1 * n.g, buckled);
    let lip = exp(-pow((rr - 1.02) / 0.15, 2.0));
    let bare = 1.0 - smoothstep(0.85, 1.2, rr + 0.9 * (n.g - 0.5));
    untouched = rr > 1.7;
    return vec4f(-dish * dish + 0.24 * lip, bare, 1.0 - smoothstep(0.25, 0.85, rr), 0.0);
  }
  if (how == 3u) {
    // Dirt, grass, sand: a soft pit, its rim crumbled up round it.
    let rr = r * (1.0 + 0.8 * (n.r - 0.5));
    let pit = 1.0 - smoothstep(0.0, 0.95, rr);
    let rim = exp(-pow((rr - 1.05) / 0.28, 2.0)) * (0.4 + 0.9 * n.g);
    var grit = 0.0;
    if (r < 1.6) {
      grit = strike_grit(grain, fine);
    }
    untouched = rr > 2.0;
    return vec4f(-pit + 0.4 * rim + grit * 0.75 * (1.0 - smoothstep(1.0, 1.6, rr)), 1.0 - smoothstep(0.8, 1.25, rr + 0.5 * (n.g - 0.5)),
                 0.2 * (1.0 - smoothstep(0.1, 0.5, rr)), 0.0);
  }
  // Stone and tile: a pit of knapped faces, a deep little hole where the round went in.
  let shatters = how == 4u;
  let q2 = q + (n - vec2f(0.5)) * select(0.62, 0.3, shatters);
  strike_facets(s, 0);
  let outer = strike_pit(q2, 0);
  untouched = outer > 0.3;
  var inner = 0.0;
  if (outer < 0.0) {
    strike_facets(s, 1);
    inner = min(strike_pit(q2, 1), 0.0);
  }
  let open = 1.0 - smoothstep(-0.07, 0.0, outer);
  var rough = 0.0;
  if (open > 0.0) {
    rough = ((n.g - 0.5) * 0.3 * fine + strike_grit(grain, fine) * 0.55) * open;
  }
  let blast = strike_soot(s) > 0.0;
  let core = select(1.0 - smoothstep(0.15, 0.3, r), 0.0, blast);
  // The cracks: a few, each its own way and length, wandering.
  var crack = 0.0;
  if (cracks && fine > 0.01 && r > 0.2) {
    let a = atan2(q.y, q.x) + 1.3 * (n.r - 0.5);
    let rays = select(select(4.0, 7.0, shatters), 9.0, blast);
    let turn = a / 6.2831853 * rays + seat.x * 8.0;
    let ray = floor(turn);
    let lucky = strike_dealt(s.seed, u32(i32(ray) + 64) % u32(rays) + 71u);
    let off = abs(fract(turn) - 0.5) / rays * 6.2831853 * r;
    let past = smoothstep(-0.12, 0.05, outer);
    let out = 0.8 + select(1.7, 2.6, blast) * lucky * lucky;
    crack = past * (1.0 - smoothstep(0.008, 0.034, off)) * (1.0 - smoothstep(out * 0.55, out, r)) * fine;
  }
  return vec4f(0.62 * min(outer, 0.0) + 0.5 * inner + rough - 0.8 * core, open, core, crack);
}

// THE RUBBLE in a blast's hole, at `q`: slabs broken loose, each a flat face with its own tilt and
// height, dark where two part. x the height in the hole's depths, y how near a gap (1 in it), z the
// slab's own shade, 0..1.
fn strike_rubble(s: Strike, q: vec2f) -> vec3f {
  let seat = vec2f(strike_dealt(s.seed, 0x140u), strike_dealt(s.seed, 0x141u));
  // Crooked, so that no two are of a size and their sides are broken, not cut: cobbles otherwise.
  let bent = textureSampleLevel(cloud_noise, linear_repeat, vec3f(q * 0.13, seat.x), 0.0).rg - vec2f(0.5);
  let chipped = textureSampleLevel(cloud_noise, linear_repeat, vec3f(q * 0.7, seat.y), 0.0).rg - vec2f(0.5);
  let at = q * 2.7 + seat * 40.0 + bent * 2.6 + chipped * 0.4;
  let cell = floor(at);
  var near = vec2f(9.0);  // the nearest and the next slab's middle, by distance
  var found = vec3f(0.0);
  for (var k = 0; k < 9; k++) {
    let c = cell + vec2f(f32(k % 3) - 1.0, f32(k / 3) - 1.0);
    let id = bitcast<u32>(i32(c.x) * 73 + i32(c.y) * 179) + 0x200u;
    let rel = at - c - vec2f(strike_dealt(s.seed, id), strike_dealt(s.seed, id + 0x4000u));
    let d = length(rel);
    if (d < near.x) {
      let tilt = vec2f(strike_dealt(s.seed, id + 0x8000u), strike_dealt(s.seed, id + 0xc000u)) - vec2f(0.5);
      near = vec2f(d, near.x);
      let own = strike_dealt(s.seed, id + 0x10000u);
      found = vec3f(0.5 * own + 1.1 * dot(tilt, rel), 0.0, own);
    } else if (d < near.y) {
      near.y = d;
    }
  }
  // Some lie tight against each other, some stand well apart.
  let apart = 0.3 * max(found.z + bent.x + 0.1, 0.0);
  return vec3f(found.x + 0.35 * chipped.y, (1.0 - smoothstep(0.25 * apart, apart + 0.02, near.y - near.x)) *
               smoothstep(0.0, 0.12, apart), found.z);
}

// How far what was blown out along the wall went, the way `q` lies (`r` its length): broad tongues
// with a few finer streaks in them, fraying with the distance, 0..1.
fn strike_ray(s: Strike, q: vec2f, r: f32) -> f32 {
  let way = q / max(r, 1e-4);
  let seat = strike_dealt(s.seed, 9u);
  let broad = textureSampleLevel(cloud_noise, linear_repeat, vec3f(way * 0.21, seat), 0.0).r;
  let streak = textureSampleLevel(cloud_noise, linear_repeat,
                                  vec3f(way * 0.62 + q * 0.03, r * 0.05 + seat), 0.0).g;
  return 0.68 * broad + 0.32 * streak;
}

struct MarkPixel {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

// How far a cut's own dust lies: along it in its half lengths, and across it in m.
const kCutDust = vec2f(1.7, 0.07);

// A BLADE'S CUT: a straight groove that runs out at both ends, as the disc does. It is LAID over
// what is there (the picture times what it leaves uncovered, plus its own colour), so a cut over a
// cut replaces it. `at` m along it and across it, `v` toward the eye.
fn cut_mark(s: Strike, at: vec2f, axes: mat2x3f, v: vec3f, dist: f32, light: vec3f) -> vec4f {
  let how = s.kind & 15u;
  let metal = how == 1u;
  let wood = how == 2u;
  let half_l = s.radius * s.furrow;
  let x = at.x / half_l;
  let px = dist * clock.pixel;
  let seat = strike_dealt(s.seed, 4u);
  let n = textureSampleLevel(cloud_noise, linear_repeat, vec3f(at * vec2f(5.0, 7.0), seat), 0.0).rg;
  // Deeper the longer it is held, and so a little wider.
  let held = 1.0 - exp(-s.glow.y / 5.0);
  let ragged = select(select(0.9, 0.5, wood), 0.12, metal);
  let taper = sqrt(max(1.0 - x * x, 0.0));
  let real = s.radius * taper * (0.75 + 0.35 * held) * (1.0 + ragged * (n.g - 0.5));
  // Never thinner than a pixel: fainter instead.
  let w = max(real, 0.6 * px);
  let u = at.y / w;
  let cover = (1.0 - smoothstep(0.75, 1.0 + min(px / w, 1.0), abs(u))) * min(real / w, 1.0);
  let wall_y = max(dot(s.wall, kLuma), 0.006);
  // Its two sides, one toward the light and one away, and its dark bottom.
  let steep = select(1.5, 0.7, metal) * (0.5 + 0.5 * held);
  let face = normalize(s.normal - axes[1] * (clamp(u, -1.0, 1.0) * steep) + axes[0] * (0.25 * (n.r - 0.5)));
  let lit = mix(0.62 + 0.3 * face.y, 1.35 * max(dot(face, s.to), 0.0) + 0.1, s.share);
  // Its dark bottom, spread over the whole cut once that is no wider than a pixel or two.
  let sunk = 1.0 - (0.5 + 0.25 * held) * mix(1.0 - smoothstep(0.0, 0.55, abs(u)), 0.25,
                                             smoothstep(0.15, 0.8, px / max(real, 1e-5)));
  var body = strike_pale(s.wall) * (lit * mix(1.0, sunk, select(1.0, 0.75, wood)) * (0.75 + 0.5 * n.r));
  var beside = 0.0;  // how much its dust covers the wall next to it
  var dark = 0.0;    // how much it darkens it
  var scratch = 0.0;
  if (metal) {
    // Bare steel in fine lines the way the teeth went; the paint beside it blued by the heat.
    let lines = textureSampleLevel(cloud_noise, linear_repeat, vec3f(at.x * 0.8, at.y * 60.0, seat), 0.0).r;
    // Finer scratches beside it, where the blade danced.
    let fine = textureSampleLevel(cloud_noise, linear_repeat, vec3f(at.x * 1.3 + 0.4, at.y * 34.0, seat + 0.5), 0.0).g;
    let danced = 1.0 - smoothstep(0.3, 1.0, abs(at.y) / (s.radius * 4.5));
    scratch = 0.75 * smoothstep(0.52, 0.66, fine) * danced * taper * held * (1.0 - smoothstep(0.0012, 0.004, px));
    let half_v = normalize(s.to + v);
    let gleam = pow(max(1.0 - abs(dot(half_v, axes[0])), 0.0), 6.0) * max(dot(face, half_v), 0.0);
    let steel = clamp(1.9 * wall_y + 0.13, 0.17, 0.5);
    body = vec3f(1.0, 0.985, 0.96) * (steel * (0.35 + 1.25 * lines) * (0.55 + 0.45 * lit + 0.6 * gleam));
    dark = 0.35 * (1.0 - smoothstep(1.0, 3.2, abs(u))) * taper;
  } else {
    // What it ground out lies along it, more of it on ahead of the teeth.
    let reach = kCutDust.y * (0.35 + 0.65 * n.r) * (1.0 - 0.35 * x * sign(x) * step(x, 0.0));
    let ahead = 1.0 - smoothstep(0.55, 1.0, abs(x - 0.15) / kCutDust.x * 1.15);
    beside = min(s.powder, 1.0) * select(0.5, 0.3, wood) * held * ahead *
             exp(-at.y * at.y / (reach * reach * 0.22)) * (0.55 + 0.9 * n.g);
    beside *= 1.0 - smoothstep(0.8, 1.0, abs(at.y) / kCutDust.y);
    if (how == 3u) {
      body = s.wall * (lit * sunk * (0.7 + 0.5 * n.r));
      beside *= 0.4;
    }
  }
  var keep = 1.0 - beside - dark;
  var add = select(strike_dust(s.wall), s.wall, how == 3u) * light * (beside * 0.85);
  let laid = max(cover, scratch);
  keep *= 1.0 - laid;
  add = mix(add, body * light, laid);
  let since = clock.now - s.glow.x;
  if (s.heat_k > 0.0 && since < s.heat_s * 5.0) {
    // Hottest at the end the teeth leave by.
    let k = s.heat_k * exp(-since / s.heat_s) * (0.78 + 0.22 * smoothstep(-0.8, 0.7, x));
    add += strike_heat(k) * (cover * 0.45);
  }
  let small = smoothstep(0.7, 2.0, half_l / px);
  return vec4f(add * small, mix(1.0, max(keep, 0.03), small));
}

@fragment
fn fs_mark(in: MarkOut) -> MarkPixel {
  var o: MarkPixel;
  let depth = textureLoad(strike_depth, vec2i(in.position.xy), 0);
  if (depth <= 0.0) {
    discard;
    return MarkPixel();
  }
  let s = strikes[in.id];
  let uv = in.position.xy * frame.size.zw;
  let clip = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, depth, 1.0);
  let p = clip.xyz / clip.w;
  let dist = length(p);
  let v = -p / dist;
  let n = s.normal;
  let rel = p - (s.at - frame.eye.xyz);
  let up = dot(rel, n);
  let slab = min(max(s.radius * 0.5, 0.008 + 0.002 * dist), 0.09 + 0.002 * dist);
  if (abs(up) > slab) {
    discard;
    return MarkPixel();
  }
  let t = in.axis;
  let b = cross(n, t);
  if ((s.kind & kStrikeCut) != 0u) {
    o.colour = cut_mark(s, vec2f(dot(rel, t), dot(rel, b)), mat2x3f(t, b), v, dist, in.light);
    o.motion = vec4f(0.0);
    return o;
  }
  let scale = vec2f(1.0 / (s.radius * s.furrow), 1.0 / s.radius);
  var q = vec2f(dot(rel, t), dot(rel, b)) * scale;
  let burnt = strike_soot(s);
  let apron = select(kStrikeApron, kStrikeBlastApron, burnt > 0.0);
  if (dot(q, q) > apron * apron) {
    discard;
    return MarkPixel();
  }
  // A pixel's size in the crater's radii; the fine detail goes as it nears the detail's own.
  let nv = max(dot(n, v), 0.12);
  let px = dist * clock.pixel / s.radius;
  let fine = 1.0 - smoothstep(0.06, 0.3, px);
  let deep = s.depth / s.radius;

  // INTO THE CRATER: down the eye's ray until it meets the height, when near enough to see in.
  var h = strike_height(s, q, fine, true);
  let whole = untouched;
  if (!whole && px < 0.22 && dot(q, q) < 2.0) {
    let slide = -vec2f(dot(v, t), dot(v, b)) / nv * vec2f(1.0 / s.furrow, 1.0) * deep;
    let floor_h = 1.65;
    let dh = floor_h / f32(kStrikeSteps);
    var last = 0.0;
    var under = -h.x;
    var level = 0.0;
    var at = q;
    for (var k = 0; k < kStrikeSteps; k++) {
      if (under <= level) {
        break;
      }
      last = under - level;
      level += dh;
      at = q + slide * level;
      h = strike_height(s, at, fine, false);
      under = -h.x;
    }
    if (level > 0.0) {
      // Between the last two steps, where the ray crossed.
      let past = max(level - under, 0.0);
      let back = dh * past / max(past + last, 1e-4);
      q = q + slide * (level - back);
      h = strike_height(s, q, fine, true);
    }
  }
  let r = length(q);

  // ITS SLOPE and the light on it, against the light on the flat wall.
  var keep = 1.0;
  var face = n;
  if (!whole) {
    let e = max(0.05, px * 0.7);
    let hx = strike_height(s, q + vec2f(e, 0.0), fine, false).x;
    let hy = strike_height(s, q + vec2f(0.0, e), fine, false).x;
    var slope = vec2f(hx - h.x, hy - h.x) / e * deep * vec2f(1.0 / s.furrow, 1.0);
    // A blast's hole in stone lies full of what it broke, and is seen by a light of its own that comes
    // in low: under an even ceiling a hole has no lit side, and reads as a stain.
    let kind = s.kind & 15u;
    let broken = burnt > 0.0 && (kind == 0u || kind == 4u);
    var rubble = vec3f(0.0);
    var key = s.to;
    var share = s.share;
    if (broken) {
      if (h.y > 0.0 && fine > 0.01) {
        rubble = strike_rubble(s, q);
        let g = max(0.03, px * 0.7);
        slope += vec2f(strike_rubble(s, q + vec2f(g, 0.0)).x - rubble.x,
                       strike_rubble(s, q + vec2f(0.0, g)).x - rubble.x) / g * (0.3 * h.y * fine);
      }
      let a = 6.2831853 * strike_dealt(s.seed, 12u);
      key = normalize(s.to + (t * cos(a) + b * sin(a)) * (1.0 - s.share));
      share = max(share, 0.7);
    }
    face = normalize(n - t * slope.x - b * slope.y);
    let flat_l = max(dot(n, key), 0.05);
    let sunk = clamp(-h.x, 0.0, 1.6);
    // What the walls of the hole keep off it: the wide light by how deep, the straight light by how
    // low it stands over the rim it comes past.
    let away = vec2f(dot(key, t), dot(key, b));
    let ahead = q + normalize(away + vec2f(1e-5)) * 0.42;
    let rim = strike_height(s, ahead, fine, false).x - h.x;
    let hidden = smoothstep(0.1, 0.75, rim * deep * length(away) / max(flat_l, 0.15) / 0.42 * 0.8);
    let direct = max(dot(face, key), 0.0) / flat_l * (1.0 - 0.8 * hidden);
    let wide = (0.55 + 0.45 * face.y) / (0.55 + 0.45 * n.y) /
               (1.0 + 1.1 * sunk * min(deep * 3.0, 1.0));
    // Steel's lip is thin and scuffed: it never doubles the light on it.
    let most = select(2.2, 1.45, (s.kind & 47u) == 1u);
    keep = mix(wide, min(direct, most), share);
    if (broken) {
      keep *= mix(1.0, 0.45, smoothstep(0.35, 1.25, sunk)) * mix(1.0, 0.5, rubble.y * h.y * fine) *
              mix(1.0, 0.7 + 0.6 * rubble.z, h.y);
    }
  }

  // ITS TONE: the fresh inside, the round's smear at the bottom, the cracks.
  let wet = (s.kind & kStrikeWet) != 0u;
  let open = h.y;
  let molten = (s.kind & kStrikeMolten) != 0u;
  let age = clock.now - s.born;
  var add = vec3f(0.0);
  let wall_y = max(dot(s.wall, kLuma), 0.006);
  if (molten) {
    // Glassed: dark, smooth, catching the light; a stain of soot thinning out round it.
    // In rays the way it splashed.
    let ray = strike_ray(s, q, r);
    let soot = 1.0 - smoothstep(0.55, 1.05 + 1.5 * smoothstep(0.34, 0.68, ray), r);
    keep *= mix(1.0, 0.36, soot * soot);
    let glass = 1.0 - smoothstep(0.55, 0.8, r);
    let half_v = normalize(s.to + v);
    add += in.light * (glass * 0.5 * pow(max(dot(face, half_v), 0.0), 40.0));
  } else {
    if (burnt > 0.0) {
      // THE SOOT, blown out along the wall in rays, thickest at the rim; it only greys what broke
      // open, which was still wall when the fire passed.
      let ray = strike_ray(s, q, r);
      let cloud = textureSampleLevel(cloud_noise, linear_repeat,
                                     vec3f(q * 0.17, strike_dealt(s.seed, 8u)), 0.0).rg;
      let far = 2.3 + 2.2 * smoothstep(0.34, 0.68, ray) + 1.8 * (cloud.r - 0.5);
      let thin = clamp(1.0 - (r - 0.55) / (far - 0.55), 0.0, 1.0);
      let black = min(1.5 * thin * thin, 1.0) * (0.72 + 0.56 * cloud.g) *
                  (1.0 - smoothstep(2.8, kStrikeBlastApron, r)) *
                  (1.0 - smoothstep(slab * 0.5, slab, abs(up)));
      keep *= 1.0 - burnt * black * mix(1.0, 0.45, open);
    }
    // Never past what a pale face can send back.
    let fresh = min(s.fresh, 0.85 / wall_y);
    keep *= mix(1.0, fresh, open) * mix(1.0, 0.38, h.z) * mix(1.0, 0.45, h.w);
    // The broken inside is greyer than the painted face; loose ground is one colour through.
    let grey = select(0.22, 0.04, (s.kind & 15u) == 3u) * open;
    add += vec3f(wall_y) * in.light * (grey * keep);
    keep *= 1.0 - grey;
    if ((s.kind & 15u) != 1u && open > 0.0) {
      // Under its grime even the darkest wall is pale, and laid on rather than multiplied, so holes
      // broken into one another stay one pale hole.
      let laid = 0.52 * open;
      let shade = keep / max(mix(1.0, fresh, open), 1e-3);
      // The facets' light drawn harder than the room gives it, and the stone's own patches in it.
      let patchy = textureSampleLevel(cloud_noise, linear_repeat,
                                      vec3f(q * 0.31, strike_dealt(s.seed, 6u)), 0.0).r;
      let deeper = min(pow(shade, 2.6), 1.5) * (0.55 + 0.9 * patchy);
      add = mix(add, strike_pale(s.wall) * in.light * (1.35 * deeper), laid);
      keep = mix(keep, deeper, open) * (1.0 - laid);
    }
    if ((s.kind & 15u) == 1u) {
      let half_v = normalize(s.to + v);
      // Scuffed steel under the paint: its gleam goes with how bright the wall is kept, or a dent in
      // dark plate reads as a coin stuck on it.
      // Laid over what is there, as the stone is: dents one on another never add up to a white ring.
      let gleam = open * (1.0 - h.z) * pow(max(dot(face, half_v), 0.0), 26.0);
      keep = min(keep, 1.0) * (1.0 - gleam);
      add = add * (1.0 - open) + in.light * (gleam * min(1.9 * wall_y, 0.6));
    } else if (!wet && open < 1.0 && s.powder > 0.0) {
      // The powder dusted round it: pale, in rays the way it was blown, thickest at the rim.
      let a = atan2(q.y, q.x);
      let ray = textureSampleLevel(cloud_noise, linear_repeat,
                                   vec3f(a * 0.22, r * 0.05, strike_dealt(s.seed, 9u)), 0.0).r;
      let dust = s.powder * 0.16 * (1.0 - 0.8 * burnt) * (1.0 - open) * (1.0 - smoothstep(0.9, kStrikeApron, r + 2.2 * (ray - 0.4))) * (1.0 - smoothstep(2.0, kStrikeApron, r));
      let pale = strike_pale(s.wall);
      keep *= 1.0 - dust;
      add += pale * in.light * dust;
    }
  }

  // ITS HEAT: hottest in the middle, the edge cold first. A pool skins over as it cools: dark
  // plates, the light left in the seams between them.
  if (s.heat_k > 0.0 && age < s.heat_s * 5.0) {
    let spread = select(0.42, 0.72, molten);
    var k = s.heat_k * exp(-age / s.heat_s) * (1.0 - 0.3 * smoothstep(0.0, spread, r));
    if (molten) {
      let skin = textureSampleLevel(cloud_noise, linear_repeat,
                                    vec3f(q * 0.42, strike_dealt(s.seed, 5u)), 0.0).g;
      let skinned = smoothstep(0.1, 0.5, age / s.heat_s);
      k *= 1.0 + 0.3 * skinned * (0.45 - smoothstep(0.35, 0.75, skin));
      // The round's own light, white where it is thickest; out before the heat shows, or a blue
      // round goes pink on its way to orange.
      let burn = exp(-age * age / 0.0121);
      let heart = exp(-r * r * 11.0);
      add += mix(s.glow, vec3f(max(s.glow.r, max(s.glow.g, s.glow.b))), 0.6 * heart) *
             (white_luminance() * burn * (1.6 * heart + 0.55 * exp(-r * r * 2.2) * (1.0 - smoothstep(1.4, 2.4, r))));
    }
    let within = 1.0 - smoothstep(spread * 0.8, spread * 1.2, r);
    if (molten) {
      // Rounds poured into one spot: each new pool lies over the last, so their heat never adds up
      // to a white wall.
      keep *= 1.0 - within * (1.0 - smoothstep(0.6, 1.6, age / s.heat_s));
    }
    add += strike_heat(k) * within;
  }
  // Gone before a crater's own pixels are.
  let small = smoothstep(0.7, 1.6, s.radius / (dist * clock.pixel));
  o.colour = vec4f(add * small, mix(1.0, max(keep, 0.03), small));
  o.motion = vec4f(0.0);
  return o;
}
