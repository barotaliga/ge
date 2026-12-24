// THE PAINTED SKY (render/sky_paint.hpp): a sky that is a picture of a mood and not a place's air:
// torn sheets of cloud lit by nothing but themselves, a blaze on one side and soot on the other,
// rocks hanging in the void, a black skyline, the same at every hour. It stands in the sky pass's
// place (render/sky.wgsl) while a sky type sets it, drawn where nothing covers the picture, and
// its colours are the DISPLAY'S: what a colour says is what the screen shows, whatever the hour
// and wherever the eye's exposure stands (`shown` undoes both and the tone curve).
//
// From the back: the backdrop's three colours by height, the lights (`kLobeLight`), the stars, the
// balls, the far rocks, the sheets of cloud farthest first, the near rocks, the land and what is
// built on it. Each part is skipped while its strength is 0.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/moons.wgsl"
#include "render/wgsl/night_sky.wgsl"
#include "render/wgsl/cloud_square.wgsl"

const kPaintLayers = 3;
const kPaintLobes = 5;
const kPaintBalls = 2;

// render/sky_paint.hpp's PaintSheet, as its rows.
struct Sheet {
  dark: vec4f,   // where the cloud is thinnest; w: the share of the sky it covers
  body: vec4f,   // its middle; w: how soft its edges are
  lit: vec4f,    // where it is thickest; w: 1 its light is added, 0 it hides what is behind
  shape: vec4f,  // features to the sheet's height, the stretch, the curl, the share of billows
  form: vec4f,   // the relief, the sheet's flatness, the share of the lights it takes, its strength
  drift: vec4f,  // its drift (tiles x, z), its age (the noise's third axis), its heading (rad)
  pits: vec4f,   // the share of cells with a pit torn in it, cells to a feature, their rims' light,
                 // how near the horizon it melts into the backdrop (rad)
  tone: vec4f,   // its contrast, how much its fine folds weigh, how far it opens overhead,
                 // its height over the eye (m; 0 endlessly far)
}

// PaintLobe: a light, a gathering of the last sheet, or a gap in every sheet.
struct Lobe {
  toward: vec4f,  // the unit direction; w: its radius (rad)
  colour: vec4f,  // w: 0 none, 1 a light, 2 smoke gathers, 3 a gap
  form: vec4f,    // how much wider than high, its rays, how torn its edge is, how hard its heart
}

struct Paint {
  zenith: vec4f,   // w: the horizon's height (rad)
  horizon: vec4f,  // w: the share of the zenith's colour mottled into it
  below: vec4f,    // under the horizon; w: how deep it is reached (rad)
  sheets: array<Sheet, kPaintLayers>,
  lobes: array<Lobe, kPaintLobes>,
  rocks: vec4f,        // the share of cells holding one, their size, the band's middle and half width (rad)
  rock_colour: vec4f,  // w: the light on their dark side
  light: vec4f,        // toward the light on rocks, land and buildings; w: the stars
  spin: vec4f,         // the turn since the start as a quaternion
  balls: array<vec4f, 2 * kPaintBalls>,  // toward it and its radius; its tint and its face
  land: vec4f,       // the land's height (rad), how jagged, its buildings' height (rad), their share
  land_near: vec4f,  // w: the kinds of building (bits)
  land_far: vec4f,   // w: the share of windows lit
  ground: vec4f,     // the ground's relief, its features, the glow on its rims, the seed
  curve: vec4f,      // x: 1 the frame's tone curve has a toe (PostSettings::toe)
}
@group(1) @binding(1) var moon_map: texture_2d<f32>;
@group(1) @binding(2) var moon_maps: texture_2d_array<f32>;
@group(1) @binding(3) var moon_colours: texture_2d_array<f32>;
@group(1) @binding(4) var<uniform> paint: Paint;

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) uv: vec2f,
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> VertexOut {
  let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u)) * 2.0 - 1.0;
  var out: VertexOut;
  out.position = vec4f(p, 0.0, 1.0);
  out.uv = vec2f(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
  return out;
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

// ── The display's colours ──

// The light that shows as `c` (linear, 1 the display's white): the tone curve (render/post.wgsl's
// `tone`) and the exposure undone.
fn shown(light: vec3f) -> vec3f {
  // Past what the display holds each channel fills up by itself: red, then yellow, then white, as a
  // fire does on film.
  let c = select(light, 0.7 + 0.3 * (1.0 - exp((0.7 - light) / 0.3)), light > vec3f(0.7));
  let peak = max(max(c.r, max(c.g, c.b)), 1e-6);
  let low = min(c.r, min(c.g, c.b));
  // The shoulder: past 0.76 the curve eases toward white and pales what it presses. A strong
  // colour stops short of that; a pale one goes on to white.
  let held = min(peak, mix(0.8, 0.985, low / peak));
  let raw = select(peak, 0.0576 / (1.0 - held) + 0.52, held > 0.76);
  let pale = 1.0 - 1.0 / (0.15 * max(raw - held, 0.0) + 1.0);
  let clear = max((c * (held / peak) - held * pale) / (1.0 - pale), vec3f(0.0));
  let up = clear * (raw / held);
    // The toe, where the frame has one: what it takes off by the darkest channel.
  let least = max(min(up.r, min(up.g, up.b)), 0.0);
  let toe = select(0.04, sqrt(least / 6.25) - least, least < 0.04) * paint.curve.x;
  return (up + toe) / max(exposure(), 1e-20);
}

// ── Noise ──

// The cloud's noise at `p` (its tile 0..1): x the smooth lumps, y the billows; read between its
// texels by a smooth step, so what fills the sky shows no facets.
fn lumps(p: vec3f) -> vec2f {
  let q = p * 64.0 - 0.5;
  let i = floor(q);
  let f = q - i;
  let w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  return textureSampleLevel(cloud_noise, linear_repeat, (i + w + 0.5) / 64.0, 0.0).rg;
}

// How much of an octave whose features are `size` across a pixel of `fp` still holds.
fn holds(size: f32, fp: f32) -> f32 {
  return clamp(1.5 - 4.0 * fp / size, 0.0, 1.0);
}

// ── The sheets ──

struct Seen {
  colour: vec3f,
  cover: f32,
}

// With no land under it a sheet has no horizon either: it hangs on past it, to 20 degrees below, so no
// line shows where a map's eye looks level.
fn sunk(d: vec3f) -> vec3f {
  return select(d, normalize(d + vec3f(0.0, 0.36, 0.0)), paint.land.x <= 0.0);
}

// Where `d` meets a sheet: a shell one unit over the eye on a world `flatness` units across, so the
// sheet is close overhead, foreshortened toward the horizon and never ends in a line.
fn on_sheet(d: vec3f, flatness: f32) -> vec2f {
  let r = max(flatness, 0.05);
  // With no land under it the sky goes on below: the shell again, mirrored, round at the seam.
  let up = select(d.y, sqrt(d.y * d.y + 0.004), paint.land.x <= 0.0);
  let along = sqrt(up * up * r * r + 2.0 * r + 1.0) - up * r;
  return d.xz * along;
}

// `on_sheet` and `sunk` undone: the direction whose place on the sheet is `uv`, `side` -1 for the
// shell mirrored under the horizon.
fn from_sheet(uv: vec2f, flatness: f32, side: f32) -> vec3f {
  let r = max(flatness, 0.05);
  let y = sqrt(max((r + 1.0) * (r + 1.0) - dot(uv, uv), 0.0)) - r;
  let d = normalize(vec3f(uv.x, y * side, uv.y));
  if (paint.land.x > 0.0) {
    return d;
  }
  return d * (0.36 * d.y + sqrt(1.0 - 0.1296 * (1.0 - d.y * d.y))) - vec3f(0.0, 0.36, 0.0);
}

// Where the last frame's eye saw what sheet `i` shows along `seen`: the eye has walked under it
// since. The same direction for a sheet endlessly far.
fn seen_before(i: i32, seen: vec3f) -> vec3f {
  let height = paint.sheets[i].tone.w;
  let walked = frame.eye_delta.xz;
  if (height <= 0.0 || all(walked == vec2f(0.0))) {
    return seen;
  }
  let d = sunk(seen);
  let flatness = paint.sheets[i].form.y;
  let side = select(1.0, -1.0, d.y < 0.0 && paint.land.x <= 0.0);
  let uv = on_sheet(d, flatness);
  return seen + from_sheet(uv + walked / height, flatness, side) - from_sheet(uv, flatness, side);
}

// The cloud's octaves: each about twice as fine as the last and turned another way, so the noise's
// own square grid never shows. Whole numbers, so each still repeats where the drift wraps.
const kOctaves = array(vec2f(2.0, 1.0), vec2f(3.0, -4.0), vec2f(10.0, 3.0), vec2f(9.0, -19.0),
                       vec2f(38.0, 18.0), vec2f(31.0, -79.0));

// The sheet's cloud at `p` (cells of the noise): 0..1 about its middle, `octaves` of it.
// Where `p` is once the curl has pushed it.
fn curled(s: Sheet, p: vec2f) -> vec2f {
  let z = s.drift.z;
  // The curl: the sheet's own lumps push it about, twice, so it tears and folds as smoke does.
  let a = lumps(vec3f(p * 0.0625, z)).x - 0.5;
  let b = lumps(vec3f(p.yx * 0.0625, z + 0.37)).x - 0.5;
  var q = p + vec2f(a, b) * (s.shape.z * 9.0);
  let e = lumps(vec3f(q * 0.25, z + 0.11)).x - 0.5;
  let g = lumps(vec3f(q.yx * 0.25, z + 0.71)).x - 0.5;
    return q + vec2f(e, g) * (s.shape.z * 2.6);
}

// The sheet's cloud at `q` (curled): 0..1 about its middle; x by all its octaves, y by the first four.
fn cloud_at(s: Sheet, q: vec2f, octaves: i32, fp: f32) -> vec2f {
  let z = s.drift.z;
  var broad = 0.0;
  var sum = 0.0;
  var weight = 0.0;
  var amp = 1.0;
  for (var k = 0; k < octaves; k++) {
    let m = kOctaves[k] / 16.0;
    let hold = holds(1.0 / (length(m) * 8.0), fp);
    if (hold <= 0.0) {
      break;
    }
    let n = lumps(vec3f(q.x * m.x + q.y * m.y, q.y * m.x - q.x * m.y, z + 0.23 * f32(k)));
    sum += amp * hold * (mix(n.x, n.y, s.shape.w) - 0.5);
        weight += amp;
    amp *= s.tone.y;
    if (k < 4) {
      broad = sum / weight;
    }
  }
  return 0.5 + 2.6 * s.tone.x * vec2f(sum / weight, broad);
}

// The pits torn in a sheet at `p`: x how deep inside one (0 outside .. 1), y its rim, 1 on the side
// toward the light and -1 on the other.
// Two sizes, each pit pulled about by the cloud so none is a circle.
fn pits_at(s: Sheet, p: vec2f, fp: f32) -> vec2f {
  var deep = 0.0;
  var rim = 0.0;
  var cells = s.pits.y;
  for (var k = 0; k < 2; k++) {
    let bend = lumps(vec3f(p * cells * 0.25, 0.31 + 0.2 * f32(k))) - 0.5;
    let finer = lumps(vec3f(p.yx * cells * 0.5, 0.77)) - 0.5;
    let q = p * cells + bend * 1.5 + finer * 0.35;
    let at = floor(q);
    let edge = 0.09 + 2.0 * fp * cells;
    for (var y = -1; y <= 1; y++) {
      for (var x = -1; x <= 1; x++) {
        let c = at + vec2f(f32(x), f32(y));
        // The pits repeat where the sheet's drift wraps (16 tiles of 8 cells).
        let round = 128.0 * cells;
        let h = hash4(vec3u(vec2u(c - round * floor(c / round)), 91u + u32(k)));
        if (h.w > s.pits.x) {
          continue;
        }
        let r = mix(0.16, 0.6, h.z * h.z);
        let rel = (q - c - 0.2 - 0.6 * h.xy) * vec2f(1.0, mix(0.8, 1.7, h.x));
        let off = length(rel);
        deep = max(deep, 1.0 - smoothstep(r - edge, r + edge, off));
        // Lit on the side toward the light, so the cloud has a thickness there; dark on the other.
        let side = dot(rel, vec2f(0.6, 0.8)) / max(off, 1e-3);
        rim += (1.0 - smoothstep(r, r + 0.3, off)) * smoothstep(r - edge, r + edge, off) * side;
      }
    }
    cells *= 2.0;
  }
  return vec2f(deep, clamp(rim, -1.0, 1.0));
}

// What a lobe does along `d`: how far from it (its radii), torn by the noise.
fn lobe_at(l: Lobe, d: vec3f) -> f32 {
  let across = normalize(vec3f(l.toward.z, 0.0, -l.toward.x) + vec3f(1e-5, 0.0, 0.0));
  let up = cross(l.toward.xyz, across);
  let ahead = dot(d, l.toward.xyz);
  let side = atan2(dot(d, across), ahead);
  let over = asin(clamp(dot(d, up), -1.0, 1.0));
  var r = length(vec2f(side / max(l.form.x, 0.1), over)) / l.toward.w;
    // Its torn edge, where there is still an edge to see.
  if (l.form.z > 0.0 && r < 1.5 * l.form.z + pow(9.0, 1.0 / l.form.w)) {
    let n = lumps(d * 0.21 + 0.31).x * 0.62 + lumps(d.yzx * 0.52 + 0.13).x * 0.38 - 0.5;
    r += n * 3.0 * l.form.z;
  }
  return max(r, 0.0);
}

// The lights along `d`: each lobe's, its rays fanned out of it.
fn lights(d: vec3f) -> vec3f {
  var sum = vec3f(0.0);
  for (var k = 0; k < kPaintLobes; k++) {
    let l = paint.lobes[k];
    if (l.colour.w != 1.0) {
      continue;
    }
    let r = lobe_at(l, d);
    var g = exp(-pow(r, l.form.w));
    if (l.form.y > 0.0) {
      let across = normalize(vec3f(l.toward.z, 0.0, -l.toward.x) + vec3f(1e-5, 0.0, 0.0));
      let up = cross(l.toward.xyz, across);
      let turn = atan2(dot(d, up) * l.form.x, dot(d, across));
      let ray = lumps(vec3f(vec2f(cos(turn), sin(turn)) * 0.42 + 0.5, r * 0.05 + 0.2)).x * 0.6 +
                lumps(vec3f(vec2f(cos(turn), sin(turn)) * 1.1 + 0.2, r * 0.09 + 0.6)).x * 0.4;
      g *= mix(1.0, clamp(0.35 + 3.4 * (ray - 0.36), 0.0, 1.8), l.form.y * smoothstep(0.05, 0.9, r));
    }
    sum += l.colour.rgb * g;
  }
  return sum;
}

// How far the last sheet's smoke gathers along `d`, and how far every sheet is parted.
fn gathers(d: vec3f) -> vec2f {
  var out = vec2f(0.0);
  for (var k = 0; k < kPaintLobes; k++) {
    let l = paint.lobes[k];
    if (l.colour.w >= 2.0) {
      let g = exp(-pow(lobe_at(l, d), l.form.w));
      out = max(out, select(vec2f(0.0, g), vec2f(g, 0.0), l.colour.w == 2.0));
    }
  }
  return out;
}

fn sheet_seen(i: i32, seen: vec3f, px: f32, light: vec3f, gather: vec2f) -> Seen {
  let d = sunk(seen);
  let s = paint.sheets[i];
  let uv = on_sheet(d, s.form.y);
  let c = cos(s.drift.w);
  let n = sin(s.drift.w);
  let turned = vec2f(uv.x * c + uv.y * n, uv.y * c - uv.x * n);
  let stretch = vec2f(1.0 / s.shape.y, 1.0);
  var p = turned * stretch * s.shape.x + s.drift.xy * 8.0;
  if (d.y < 0.0 && s.pits.w > 0.0) {
    p += vec2f(37.0, 19.0);  // under the melt another part of it, so it is no mirror
  }
  // A pixel's footprint on the sheet, in cells: across the look, and along it, where a flat sheet
  // runs away toward the horizon.
  let step = 0.01;
  let away = length(on_sheet(normalize(d + vec3f(0.0, step, 0.0)), s.form.y) - uv) / step;
  let round = length(uv) / max(length(d.xz), 0.05);
  let fp = px * s.shape.x * (0.35 * min(round, away) + 0.65 * max(round, away));
    let want = clamp(s.dark.w + select(0.0, gather.x, i == kPaintLayers - 1), 0.0, 1.0) *
             (1.0 - gather.y);
  if (want < 0.03) {
    return Seen(vec3f(0.0), 0.0);  // no cloud is so thick that it passes the cut
  }
  let q = curled(s, p);
  let cloud = cloud_at(s, q, 6, fp);
  let v = cloud.x;
  // Its cover: where the cloud passes the cut, edges as soft as the sheet's; whole at a cover of 1.
    var cover = 1.0;
  if (want < 1.0) {
    let cut = 1.12 - 1.24 * want;
    cover = smoothstep(cut - 0.5 * s.body.w, cut + 0.5 * s.body.w + 0.02, v) * smoothstep(0.03, 0.1, want);
  }
  var rim = 0.0;
  if (s.pits.x > 0.0) {
    let torn = pits_at(s, p, fp);
    cover *= 1.0 - torn.x;
        rim = torn.y * s.pits.z;
  }
  let melt = select(0.0, exp(-d.y * d.y / (s.pits.w * s.pits.w)), s.pits.w > 0.0);
  cover *= s.form.w * (1.0 - melt);
  if (cover < 0.002) {
    return Seen(vec3f(0.0), 0.0);
  }
  // Its colour by how thick it is, and its folds: the side toward the light a little brighter.
  // Eased at both ends, so no patch of it is one flat tone.
  let t = 0.5 + 0.5 * tanh(2.2 * (v - 0.5));
  var colour = mix(mix(s.dark.rgb, s.body.rgb, pow(min(2.0 * t, 1.0), 1.7)), s.lit.rgb,
                   pow(max(2.0 * t - 1.0, 0.0), 1.4));
    if (s.lit.w > 0.0) {
    // A fog of light: one even run from its dark through its body to its lit, with no step in it.
        let u = pow(t, 1.6);
    colour = mix(mix(s.dark.rgb, s.body.rgb, u), mix(s.body.rgb, s.lit.rgb, u), u);
  }
  if (s.form.x > 0.0) {     let side = cloud_at(s, q + vec2f(0.16, 0.22), 4, fp).y;
    colour *= clamp(1.0 + s.form.x * 2.2 * (cloud.y - side), 0.25, 1.6);
  }
  colour = mix(colour, select(s.dark.rgb, s.lit.rgb, rim > 0.0), abs(rim));
  // A sheet with no pits but with rims: its thin edge takes the dark colour, a ring round what it is.
  if (s.pits.x <= 0.0 && s.pits.z > 0.0) {
    colour = mix(colour, s.dark.rgb, s.pits.z * (1.0 - smoothstep(0.45, 0.95, cover)));
  }
  colour += light * s.form.z * mix(0.25, 1.0, t);
    let open = 1.0 - s.tone.z * smoothstep(0.72, 0.99, seen.y + 0.3 * (t - 0.5));
  return Seen(max(colour, vec3f(0.0)), cover * open);
}

// ── Hard things: stars, rocks, balls ──

// The sphere on a square, -1..1 a side, and back: equal corners, no poles.
fn to_square(d: vec3f) -> vec2f {
  let q = d.xz / (abs(d.x) + abs(d.y) + abs(d.z));
  if (d.y >= 0.0) {
    return q;
  }
  return (1.0 - abs(q.yx)) * select(vec2f(-1.0), vec2f(1.0), q >= vec2f(0.0));
}

fn from_square(q: vec2f) -> vec3f {
  let y = 1.0 - abs(q.x) - abs(q.y);
  if (y >= 0.0) {
    return normalize(vec3f(q.x, y, q.y));
  }
  let s = (1.0 - abs(q.yx)) * select(vec2f(-1.0), vec2f(1.0), q >= vec2f(0.0));
  return normalize(vec3f(s.x, y, s.y));
}

// The square's cells lie closest at the axes: the share of them to keep at `d` so that what they
// hold is spread evenly over the sphere.
fn evenly(d: vec3f) -> f32 {
  let sum = abs(d.x) + abs(d.y) + abs(d.z);
  return sum * sum * sum / 5.196;
}

fn stars(d: vec3f, px: f32) -> vec3f {
  var sum = vec3f(0.0);
  for (var k = 0; k < 2; k++) {
    let cells = select(46.0, 160.0, k == 1);
    let cell = floor((to_square(d) * 0.5 + 0.5) * cells);
    let h = hash4(vec3u(vec2u(cell), 77u + u32(k)));
    let at = from_square(((cell + 0.2 + 0.6 * h.xy) / cells) * 2.0 - 1.0);
    let off = length(d - at) / max(px, 0.0006);
    let kept = max(h.z - 1.0 + evenly(at), 0.0) / evenly(at); let bright = pow(kept, select(5.0, 9.0, k == 1)) * select(1.0, 0.55, k == 1);
    let tint = mix(vec3f(1.0, 0.82, 0.62), vec3f(0.72, 0.84, 1.0), h.w);
    sum += tint * bright * exp(-off * off * mix(1.9, 0.7, bright));
  }
  return sum * paint.light.w;
}

fn turn_by(q: vec4f, v: vec3f) -> vec3f {
  let t = 2.0 * cross(q.xyz, v);
  return v + q.w * t + cross(q.xyz, t);
}

// ROCKS hanging in the sky: at most one a cell of the sphere's square, broken lumps lit from
// `light`.
fn rocks(d: vec3f, px: f32, cells: f32, share: f32, size: f32, salt: u32, light: vec3f) -> vec4f {
  let cell = floor((to_square(d) * 0.5 + 0.5) * cells);
  let h = hash4(vec3u(vec2u(cell), salt));
  let k = hash4(vec3u(vec2u(cell), salt + 9u));
  let at = from_square(((cell + 0.36 + 0.28 * h.xy) / cells) * 2.0 - 1.0);
  let el = asin(at.y);
  let band = 1.0 - smoothstep(0.7, 1.3, abs(el - paint.rocks.z) / max(paint.rocks.w, 1e-3));
    // In swarms, with empty sky between.
  let swarm = smoothstep(0.36, 0.62, lumps(at * 0.13 + 0.37 + 0.11 * f32(salt)).x);
  if (h.z > min(1.7 * share, 1.0) * band * evenly(at) * (0.2 + 1.5 * swarm)) {
    return vec4f(0.0);
  }
  let r = size * mix(0.22, 1.0, pow(k.x, 2.5));
  let east = normalize(vec3f(at.z, 0.0, -at.x) + vec3f(1e-5, 0.0, 0.0));
  let up = cross(at, east);
  var q = vec2f(dot(d, east), dot(d, up)) / r;
  // Each its own shape: longer than wide, turned.
  let a = k.y * 2.0 * PI;
  q = vec2f(q.x * cos(a) + q.y * sin(a), q.y * cos(a) - q.x * sin(a)) * vec2f(1.0, mix(1.05, 1.7, k.z));
  let rho = length(q);
  if (rho > 1.0) {
    return vec4f(0.0);
  }
  let seed = vec3f(h.x, h.w, k.w);
  let bulge = normalize(vec3f(q, sqrt(max(1.0 - rho * rho, 0.0)) + 0.05));
  let shape = lumps(bulge * 0.085 + seed);
    let chips = lumps(bulge * 0.31 + seed.yzx);
  let edge = 0.62 + 0.75 * (shape.x - 0.5) + 0.42 * (shape.y - 0.5) + 0.26 * (chips.x - 0.5);
  let cover = smoothstep(0.0, max(px / r, 0.02), edge - rho);
  if (cover <= 0.0) {
    return vec4f(0.0);
  }
  // Its face: the ball's normal broken by the lumps' slopes at two sizes.
  let n0 = vec3f(q / edge, sqrt(max(1.0 - dot(q, q) / (edge * edge), 0.02)));
  let e = 0.012;
  let f0 = lumps(n0 * 0.085 + seed);
  let fx = lumps((n0 + vec3f(e * 9.0, 0.0, 0.0)) * 0.085 + seed);
  let fy = lumps((n0 + vec3f(0.0, e * 9.0, 0.0)) * 0.085 + seed);
  let g0 = lumps(n0 * 0.27 + seed);
  let gx = lumps((n0 + vec3f(e * 3.0, 0.0, 0.0)) * 0.27 + seed);
  let gy = lumps((n0 + vec3f(0.0, e * 3.0, 0.0)) * 0.27 + seed);
    let rough = vec2f(fx.y - f0.y + 0.6 * (fx.x - f0.x), fy.y - f0.y + 0.6 * (fy.x - f0.x)) * 6.5 +
              vec2f(gx.y - g0.y + 0.7 * (gx.x - g0.x), gy.y - g0.y + 0.7 * (gy.x - g0.x)) * 5.0;
  let n = normalize(n0 - vec3f(rough, 0.0));
  // The light in the rock's own frame.
  let lx = dot(light, east);
  let ly = dot(light, up);
  let l = vec3f(lx * cos(a) + ly * sin(a), ly * cos(a) - lx * sin(a), -dot(light, at));
  let lit = max(dot(n, l), 0.0) * (0.55 + 0.9 * g0.x);
    // Its night side takes the cold light of the stars.
  let night = vec3f(0.55, 0.75, 1.7) * (paint.rock_colour.w * (0.3 + 1.4 * g0.y) * (1.0 - min(2.0 * lit, 1.0)));
  return vec4f(paint.rock_colour.rgb * (vec3f(lit) + night), cover);
}

// THE FACE of a ball at `n` (its unit normal, x to the right, y up, z toward the eye): the Earth's
// own moon as it looks from the ground, a living world (seas, land, cloud), or a molten one (dark
// crust, its cracks alight: w is their light).
fn ball_face(face: i32, n: vec3f, fp: f32) -> vec4f {
  if (face == -1) {
    let uv = vec2f(atan2(n.x, n.z) / kTurn + 0.5, 0.5 - asin(clamp(n.y, -1.0, 1.0)) / PI);
    let lod = max(log2(fp * f32(textureDimensions(moon_map).x) / kTurn), 0.0);
    return vec4f(vec3f(textureSampleLevel(moon_map, linear_repeat, uv, lod).r * 4.2), 0.0);
  }
  let p = n * 0.21 + 0.4;
  let bend = lumps(p * 1.7 + 0.2).xyx - 0.5;
  let wide = lumps(p + bend * 0.16).x;
  let mid = lumps(p.zxy * 2.6 + bend * 0.3).x;
  let fine = lumps(p.yzx * 7.0 + bend * 0.5);
  if (face == -2) {
    let height = 0.6 * wide + 0.3 * mid + 0.1 * fine.x;
    let land = smoothstep(0.52, 0.54, height);
    let sea = vec3f(0.015, 0.05, 0.16);
    let ground = mix(vec3f(0.10, 0.12, 0.05), vec3f(0.42, 0.30, 0.16), smoothstep(0.4, 0.6, mid));
    let ice = smoothstep(0.80, 0.86, abs(n.y) + 0.12 * (fine.x - 0.5));
    let swirl = lumps(vec3f(p.x, p.y * 2.4, p.z) * 1.9 + bend * 0.5).x * 0.55 + fine.x * 0.45;
    let cloud = smoothstep(0.38, 0.74, swirl);
    let bare = mix(mix(sea, ground, land), vec3f(0.85), ice);
    // The air over its edge, blue and thick where it is seen aslant.
    let air = pow(1.0 - max(n.z, 0.0), 3.0);
    return vec4f(mix(mix(bare, vec3f(0.95), cloud), vec3f(0.35, 0.6, 1.1), 0.7 * air), 0.0);
  }
  let crack = pow(1.0 - abs(2.0 * mid - 1.0), 9.0) + 0.7 * pow(1.0 - abs(2.0 * fine.x - 1.0), 12.0);
  let hot = crack * smoothstep(0.42, 0.62, wide) + pow(1.0 - max(n.z, 0.0), 3.0);
  return vec4f(vec3f(0.5, 0.33, 0.24) * (0.4 + 1.2 * fine.y), hot);
}

// A BALL: a moon's or a planet's disc with a real moon's face (render/moon_maps.hpp), lit from the
// sky's own light, so its phase is the picture's.
fn ball(k: i32, d: vec3f, px: f32, light: vec3f) -> vec4f {
  let b = paint.balls[2 * k];
  if (b.w <= 0.0 || dot(d, b.xyz) < cos(b.w)) {
    return vec4f(0.0);
  }
  let look = paint.balls[2 * k + 1];
  let q = (d - b.xyz * dot(d, b.xyz)) / sin(b.w);
  let rho2 = min(dot(q, q), 1.0);
  let n = q - b.xyz * sqrt(1.0 - rho2);
  let mu0 = dot(n, light);
  let kind = i32(look.w);
  var face = vec4f(0.0);
  if (kind >= 0) {
    face = vec4f(moon_albedo(kind, n.xzy, px / b.w), 0.0);
  } else {
    let across = normalize(vec3f(b.z, 0.0, -b.x) + vec3f(1e-5, 0.0, 0.0));
    let up = cross(b.xyz, across);
    face = ball_face(kind, vec3f(dot(n, across), dot(n, up), -dot(n, b.xyz)), px / b.w);
  }
  let lit = smoothstep(-0.06, 0.5, mu0) * (0.35 + 0.65 * max(mu0, 0.0));
  let cover = 1.0 - smoothstep(1.0 - 2.0 * px / b.w, 1.0, sqrt(rho2));
  let seen = look.rgb * max(mix(vec3f(1.0), face.rgb, 1.25), vec3f(0.0)) * (lit + 0.035);
  return vec4f(seen + vec3f(1.0, 0.16, 0.02) * face.w, cover);
}

// ── The land and what is built on it ──

const kTurn = 6.28318530718;

// The land's edge over the horizon at heading `az` (rad), the range `k` (0 the farthest).
fn range_at(az: f32, k: f32) -> f32 {
  let jag = paint.land.y;
  let seed = paint.ground.w * 0.131 + k * 0.29;
  let ring = vec2f(sin(az), cos(az));
  let a = lumps(vec3f(ring * (0.17 + 0.05 * k) + 0.5, seed)).x;
  let b = lumps(vec3f(ring * (0.55 + 0.13 * k) + 0.3, seed + 0.4)).x;
  let c = lumps(vec3f(ring * 1.63 + 0.1, seed + 0.7));
  let e = lumps(vec3f(ring * 4.1 + 0.8, seed + 0.2));
  let round_ = 0.62 * a + 0.38 * b;
  let sharp = 0.5 * (1.0 - abs(2.0 * a - 1.0) * 1.6) + 0.34 * (1.0 - abs(2.0 * b - 1.0) * 1.8) +
              0.2 * c.y + 0.1 * e.y;
  return paint.land.x * max(mix(1.5 * round_ - 0.25, sharp, jag), 0.05) * mix(1.0, 0.62, k * 0.5);
}

// A BUILDING's edge: how far (x, y) is outside it, both in its half widths, `tall` of them high.
fn building(kind: i32, x: f32, y: f32, tall: f32, h: vec4f) -> f32 {
  let ax = abs(x);
  switch kind {
    case 0: {  // a dome on a drum
      return min(max(ax - 1.0, y - 0.25 * tall), length(vec2f(x, (y - 0.25 * tall) * 1.15)) - 1.0);
    }
    case 1: {  // a tower with a bulb for a head
      let up = clamp(y / tall, 0.0, 1.0);
      let neck = max(ax - (0.44 + 0.6 * pow(1.0 - up, 6.0)), y - 0.7 * tall);
      let r = abs(vec2f(x, (y - 0.63 * tall) / (0.37 * tall)));
      let head = (pow(dot(pow(r, vec2f(2.3)), vec2f(1.0)), 0.435) - 1.0) * 0.9;
      return min(neck, head);
    }
    case 2: {  // a row of stacks on one foot
      let cell = fract((x + 1.0) * 3.0) - 0.5;
      let top = tall * (0.82 + 0.18 * fract(h.x * 7.0 + floor((x + 1.0) * 3.0) * 0.618));
      return min(max(abs(cell) / 3.0 - 0.105, max(y - top, ax - 0.98)), max(ax - 1.05, y - 0.3 * tall));
    }
    case 3: {  // a mast, stayed and stepped
      let w = select(0.10, 0.035, y > 0.55 * tall);
      let deck = max(abs(y - 0.55 * tall) - 0.12, ax - 0.3);
      return min(max(ax - w, y - tall), deck);
    }
    case 4: {  // blocks of a city
      let step = floor((x + 1.0) * 2.0);
      let body = max(y - tall * (0.4 + 0.4 * fract(h.y * 5.0 + step * 0.618)), ax - 1.0);
      // Aerials on the roofs.
      let bay = fract((x + 1.0) * 2.0) - 0.2 - 0.6 * fract(h.x * 11.0 + step * 0.41);
      return min(body, max(max(abs(bay) * 0.5 - 0.035, ax - 1.0),
                           y - tall * (0.6 + 0.4 * fract(h.z * 7.0 + step * 0.73))));
    }
    case 5: {  // a wall on arches
      let bay = abs(fract((x + 1.0) * 2.5) - 0.5) / 2.5;
      let arch = min(max(bay - 0.13, y - 0.62 * tall), length(vec2f(bay, y - 0.62 * tall)) - 0.13);
      return max(max(y - tall, ax - 1.02), -arch);
    }
    case 6: {  // broken pillars
      let i = floor((x + 1.0) * 2.5);
      let c = fract((x + 1.0) * 2.5) - 0.5;
      let top = tall * (0.35 + 0.65 * fract(h.z * 9.0 + i * 0.618)) + c * 0.7;
      return max(abs(c) / 2.5 - 0.13, max(y - top, ax - 1.0));
    }
    default: {  // a spire
      return max(ax - 0.75 * (1.0 - y / tall) - 0.03, y - tall);
    }
  }
}

fn building_kind(pick: f32) -> i32 {
  let bits = u32(paint.land_near.w);
  let n = max(countOneBits(bits), 1u);
  var left = min(u32(pick * f32(n)), n - 1u);
  for (var k = 0u; k < 8u; k++) {
    if ((bits & (1u << k)) != 0u) {
      if (left == 0u) {
        return i32(k);
      }
      left -= 1u;
    }
  }
  return 7;
}

// What is built on the range `k`: its cover in w, its windows' light in rgb.
fn built(az: f32, el: f32, foot: f32, k: f32, px: f32) -> vec4f {
  var out = vec4f(0.0);
  let cells = select(29.0, 47.0, k > 0.5);
  let u = fract(az / kTurn) * cells;
  for (var o = -1; o <= 1; o++) {
    let i = (floor(u) + f32(o) + cells) % cells;
    let h = hash4(vec3u(u32(i), u32(k) + 3u, u32(paint.ground.w) + 5u));
    let g = hash4(vec3u(u32(i), u32(k) + 31u, u32(paint.ground.w) + 5u));
    
    let kind = building_kind(g.x);
    let high = paint.land.z * mix(0.35, 1.0, h.x * h.x) * mix(0.55, 1.0, k);
    var across = high * mix(0.32, 0.62, h.y);
    if (kind == 0) { across = high * 0.85; }
    if (kind == 1) { across = high * 0.25; }
    if (kind == 2 || kind == 5 || kind == 6) { across = high * mix(0.8, 1.6, h.y); }
    if (kind == 3 || kind == 7) { across = high * 0.16; }
    let x = (u - floor(u) - f32(o) - (0.25 + 0.5 * h.z)) * kTurn / cells / across;
    let y = (el - foot + 0.3 * paint.land.x) / across;
        let tall = high / across;
    let edge = px / across;
    if (abs(x) > 1.2 + edge || y > 1.1 * tall + 1.0 + edge) {
      continue;
    }
    // Built where the noise says a town is, so it stands in groups with land between.
    let ring = vec2f(sin(i / cells * kTurn), cos(i / cells * kTurn));
    let town = lumps(vec3f(ring * 0.23 + 0.5, paint.ground.w * 0.17 + 0.3)).x;
    if (town > 0.18 + 0.64 * paint.land.w) {
      continue;
    }
    let e = building(kind, x, y, tall, g);
    let cover = 1.0 - smoothstep(-0.7 * edge, 0.7 * edge, e);
    if (cover > out.w) {
      var win = vec3f(0.0);
      if (paint.land_far.w > 0.0 && e < -0.05 && kind > 1 && kind != 3) {
        let grid = vec2f(x, y) * across / vec2f(0.0075, 0.0095);
        let cell = floor(grid + 400.0);
        let on = fract(grid) - 0.5;
        let w = hash4(vec3u(vec2u(cell), u32(i) + 91u));
        let soft = clamp(0.0035 / px, 0.0, 1.0);
        if (w.x < 2.0 * paint.land_far.w * h.w * h.w && y > 0.15 * tall) {
          win = mix(vec3f(1.0, 0.62, 0.3), vec3f(0.95, 0.97, 1.0), step(0.72, w.y)) *
                (step(abs(on.x), 0.26) * step(abs(on.y), 0.3) * (0.35 + 0.65 * w.z) * soft);
        }
      }
      out = vec4f(win, cover);
    }
  }
  return out;
}

// The ground under the horizon along `d`: long folds of it, lit from the side.
fn ground_seen(d: vec3f, px: f32) -> vec3f {
  let far = 1.0 / max(-d.y, 0.004);
  let p = d.xz * far * paint.ground.y * 0.125;
  let l = normalize(paint.light.xz + vec2f(1e-4, 0.0)) * 0.05;
  let fp = px * far * far * paint.ground.y * 0.125;
  let wide = clamp(1.4 - 6.0 * fp, 0.0, 1.0);
  let fine = clamp(1.4 - 20.0 * fp, 0.0, 1.0);
  let a = lumps(vec3f(p, 0.2)).x - lumps(vec3f(p + l, 0.2)).x;
  let b = lumps(vec3f(p.yx * 3.0, 0.7)).x - lumps(vec3f((p + l * 0.35).yx * 3.0, 0.7)).x;
  let shade = 1.0 + paint.ground.x * (a * 7.0 * wide + b * 3.4 * fine);
  let haze = exp(-far * 0.045);
  return mix(0.8 * paint.land_near.rgb, paint.land_near.rgb * clamp(shade, 0.12, 3.0), haze);
}

// The three ranges' edges at `d`, and the nearest of them that hides everything behind it there:
// -1 none, -2 no land comes near.
struct Ranges {
  feet: vec3f,
  front: i32,
}
fn ranges(d: vec3f, el: f32, px: f32) -> Ranges {
  if (paint.land.x <= 0.0 || el > 1.4 * paint.land.x + 1.3 * paint.land.z + px) {
    return Ranges(vec3f(0.0), -2);
  }
  let az = atan2(d.x, d.z);
  var out = Ranges(vec3f(0.0), -1);
  for (var k = 2; k >= 0; k--) {
    out.feet[k] = range_at(az, f32(k));
    if (out.feet[k] - el >= px) {
      out.front = k;
      break;
    }
  }
  return out;
}

// The land and its buildings over `behind`; w: the share of `behind` they leave.
fn land_over(behind: vec3f, d: vec3f, el: f32, px: f32, light: vec3f, land: Ranges) -> vec4f {
  var c = behind;
  var left = 1.0;
  if (land.front == -2) {
    return vec4f(c, 1.0);
  }
  let az = atan2(d.x, d.z);
  for (var k = max(land.front, 0); k < 3; k++) {
    let foot = land.feet[k];
    if (el > foot + 1.05 * paint.land.z + 2.0 * px) {
      continue;
    }
    let near = f32(k) * 0.5;
    // What stands before the light is a black shape; across from it the light falls on its face.
    let faces = 0.5 - 0.5 * dot(vec2f(sin(az), cos(az)), normalize(paint.light.xz + vec2f(1e-4, 0.0)));
    var tone = mix(paint.land_far.rgb, paint.land_near.rgb, near) * mix(0.45, 1.5, faces * faces);
    if (k < 2 && k != land.front && paint.land.z > 0.0 && paint.land.w > 0.0) {
      let b = built(az, el, foot, f32(k), px);
      c = mix(c, tone * mix(0.3, 0.9, lumps(vec3f(az * 3.1, el * 5.0, 0.3)).x) + b.rgb, b.w);
      left *= 1.0 - b.w;
    }
    // The light behind the land creeps round its edge; what is built stays black.
    let rim = exp(-max(foot - el, 0.0) / (0.12 * paint.land.x + 0.004));
    tone += light * paint.ground.z * (0.25 + 0.75 * rim) * (1.0 - 0.5 * near);
        let seen = smoothstep(-px, px, foot - el);
    if (seen <= 0.0) {
      continue;
    }
    let deep = max(paint.land.x * paint.land.y, 0.05);
    let open_ground = select(0.0, smoothstep(0.0, deep, foot - el), k == 2);
    if (open_ground < 1.0) {
      let q = vec3f(sin(az), cos(az), el * 1.4) * 1.9 + f32(k) * 0.3;
      tone *= 0.7 + 0.6 * lumps(q).x;
      // Rock: its faces, seen by their slopes toward the light.
      if (paint.land.y > 0.4) {
        let r = vec3f(az * 1.3, el * 1.1, 0.37 * f32(k));
        let coarse = lumps(r).y - lumps(r + vec3f(0.012, 0.012, 0.0)).y;
        let fine = lumps(r.yxz * 3.7).y - lumps(r.yxz * 3.7 + vec3f(0.014, 0.014, 0.0)).y;
        tone *= clamp(1.0 + paint.land.y * (9.0 * coarse + 5.0 * fine), 0.08, 2.6);
      }
    }
    if (k == 2) {
      tone = mix(tone, ground_seen(d, px) + light * paint.ground.z * 0.3, open_ground);
    }
    c = mix(c, tone, seen);
    left *= 1.0 - seen;
  }
  return vec4f(c, left);
}

// ── The whole ──

struct Painted {
  colour: vec3f,
  sheet: i32,  // the sheet that shows most there; -1: none by three tenths, and what is behind
               // them is even but for its stars
}

// The land over what the sheets show, `sheet` the one that shows by `most`.
fn over_all(behind: vec3f, d: vec3f, el: f32, px: f32, light: vec3f, land: Ranges, sheet: i32,
            most: f32) -> Painted {
  let c = land_over(behind, d, el, px, light, land);
  return Painted(c.rgb, select(-1, sheet, most * c.w > 0.3));
}

fn painted(d: vec3f, px: f32) -> Painted {
  // What hangs in the void turns; the land and the weather do not.
  let turned = turn_by(paint.spin, d);
  let lamp = turn_by(paint.spin, paint.light.xyz);
  let el = asin(clamp(d.y, -1.0, 1.0));
    let light = lights(turned);
  let land = ranges(d, el, px);
  if (land.front >= 0) {
    return Painted(land_over(vec3f(0.0), d, el, px, light, land).rgb, -1);
  }
  // The sheets from the nearest back: what a thick one hides is never worked out.
  let gather = gathers(d);
  var over = vec3f(0.0);
  var through = 1.0;
  var most = 0.0;
  var sheet = -1;
  for (var i = kPaintLayers - 1; i >= 0; i--) {
    let s = paint.sheets[i];
    if (s.form.w <= 0.0) {
      continue;
    }
    let seen = sheet_seen(i, d, px, light, gather);
    over += seen.colour * (seen.cover * through);
    if (seen.cover * through > most) {
      most = seen.cover * through;
      sheet = i;
    }
    through *= 1.0 - seen.cover * (1.0 - s.lit.w);
    if (through < 0.004) {
      return over_all(over, d, el, px, light, land, sheet, most);
    }
  }
  let h = exp(-max(el, 0.0) / max(paint.zenith.w, 1e-3));
  var c = mix(paint.zenith.rgb, paint.horizon.rgb, h);
  if (paint.horizon.w > 0.0) {
    let n = lumps(vec3f(on_sheet(d, 1.5) * 0.09, 0.4)).x * 0.65 + lumps(vec3f(on_sheet(d, 1.5) * 0.23, 0.1)).x * 0.35;
    c *= 1.0 + paint.horizon.w * 2.4 * (n - 0.5);
  }
  c = mix(c, paint.below.rgb, 1.0 - exp(min(el, 0.0) / max(paint.below.w, 1e-3)));
    c += light;
  if (paint.light.w > 0.0) {
    c += stars(turned, px);
  }
  for (var k = 0; k < kPaintBalls; k++) {
    let b = ball(k, turned, px, lamp);
    c = mix(c, b.rgb, b.a);
  }
  if (paint.rocks.x > 0.0) {
    let few = rocks(turned, px, 15.0, 0.75 * paint.rocks.x, 0.45 * paint.rocks.y, 21u, lamp);
    c = mix(c, few.rgb, few.a);
    let big = rocks(turned, px, 6.0, paint.rocks.x, paint.rocks.y, 5u, lamp);
    c = mix(c, big.rgb, big.a);
  }
    return over_all(over + c * through, d, el, px, light, land, sheet, most);
}

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  let d = view_ray(frame, in.uv);
  let px = max(length(dpdx(d)), length(dpdy(d)));
  let sky = painted(d, px);
  var colour = shown(sky.colour);
  colour = local_fog(valley_fog(colour, in.uv, 1e30), in.uv, 1e30);
  if (frame.wet.w > 0.0) {
    colour += vec3f(0.85, 0.9, 1.0) * white_luminance() * frame.wet.w * mix(0.6, 1.4, max(d.y, 0.0));
  }
  var out: FragmentOut;
  out.colour = vec4f(min(colour, vec3f(60000.0)), 1.0);
  var before = d;
  if (sky.sheet >= 0) {
    before = seen_before(sky.sheet, d);
  }
  out.motion = vec4f(screen_motion(frame, vec4f(before, 0.0), in.position.xy), 0.0, 0.0);
  return out;
}

// THE SAME FOR WHAT MIRRORS THE SKY (render/wgsl/clouded_sky.wgsl): every direction over the
// horizon on a small square, nothing let through.
@fragment
fn fs_seen(in: VertexOut) -> @location(0) vec4f {
  let d = dome_dir(in.uv, 1.0);
  return vec4f(min(shown(painted(d, 0.02).colour), vec3f(60000.0)), 0.0);
}
