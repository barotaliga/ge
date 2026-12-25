// THE LIVING SHEET READ (render/water_sheet.hpp; docs/water.md § The living sheet): what a pixel, a
// vertex or a step of a shaft takes off the simulated surface: the slope the pixel's footprint
// resolves with the spread it cannot, the height, and the net of light under the water and over it.
// The including shader declares `body: WaterBody`, `sheets: texture_2d_array<f32>` (every sheet's
// pictures, their mips) and `sheet_sampler` (repeating, trilinear, anisotropic) before this.
//
// - INSIDE THE WINDOW round the eye the field itself is read: the sea with its walls, its wakes and
//   its rings. PAST IT (and on a body with no sheet of its own) the sea alone, which the torus
//   carries on for ever, a second read of it turned and scaled so the eye finds no tile. The light
//   too: past the window it is the sea's own net, or a ring would be thrown on the bed again every
//   ten metres.
// - A PIXEL reads one filtered tap a scale however many waves there are; what its footprint mixes
//   away is worked out from the sea's own spectrum and goes to the glitter.
//
// ge:summary The living water sheet read in WGSL: slope, lost variance, height, light net
// ge:keywords light_reaches roof tunnel
// ge:keywords water sheet read slope anisotropic bicubic net caustics dapple window rim variance
// ge:skill render water

const kSheetSide = 256.0;    // a picture's texels a side
const kSheetWindow = 0.92;   // the share of the window's half the field is read whole to
const kLayerFine = 0;
const kLayerWide = 1;
const kLayerRipple = 2;
const kLayerSea = 3;
const kLayerNet = 4;
const kLayerFar = 7;

#include "render/wgsl/water_net_slices.wgsl"

fn sheet_layer(l: i32) -> i32 {
  return i32(body.sheet.z) + l;
}

// How much a place reads the field itself at a scale of texels `dx` m: 1 inside the window.
fn in_window(xz: vec2f, dx: f32) -> f32 {
  if (body.sheet.w < 0.5) {
    return 0.0;
  }
  let e = abs(xz - body.sheet.xy) / (0.5 * dx * kSheetSide);
  return 1.0 - smoothstep(0.8, kSheetWindow, max(e.x, e.y));
}

fn sheet_tap(l: i32, dx: f32, xz: vec2f, px: vec2f, py: vec2f) -> vec4f {
  let s = 1.0 / (dx * kSheetSide);
  return textureSampleGrad(sheets, sheet_sampler, xz * s, sheet_layer(l), px * s, py * s);
}

// The same where a texel is wider than the pixel: the cubic B-spline by four taps, so a near wave
// is round and not a facet.
fn sheet_smooth(l: i32, dx: f32, xz: vec2f) -> vec4f {
  let p = xz / dx - 0.5;
  let i = floor(p);
  let f = p - i;
  let g = 1.0 - f;
  let w0 = g * g * g / 6.0;
  let w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0;
  let w3 = f * f * f / 6.0;
  let w2 = 1.0 - w0 - w1 - w3;
  let a = w0 + w1;
  let b = w2 + w3;
  let lo = (i - 0.5 + w1 / a) / kSheetSide;
  let hi = (i + 1.5 + w3 / b) / kSheetSide;
  let n = sheet_layer(l);
  return a.y * (a.x * textureSampleLevel(sheets, sheet_sampler, lo, n, 0.0) +
                b.x * textureSampleLevel(sheets, sheet_sampler, vec2f(hi.x, lo.y), n, 0.0)) +
         b.y * (a.x * textureSampleLevel(sheets, sheet_sampler, vec2f(lo.x, hi.y), n, 0.0) +
                b.x * textureSampleLevel(sheets, sheet_sampler, hi, n, 0.0));
}

// The slope variance of a band (its density a unit of ln k, its range of ln k) past `cut`.
fn band_past(band: vec3f, cut: f32) -> f32 {
  return band.x * clamp(band.z - max(cut, band.y), 0.0, max(band.z - band.y, 0.0));
}

// THE SHEET'S SLOPE at `xz` under a pixel whose sides are `dx`, `dy` m on the water, the gusts
// there `gust`: the slope and, in z, the variance it cannot resolve.
fn sheet_slope(xz: vec2f, dx: vec2f, dy: vec2f, gust: f32) -> vec3f {
  // Filtered half as wide again as the pixel: a glint that comes and goes between two pixels is
  // worse than one a little soft.
  let px = 1.5 * dx;
  let py = 1.5 * dy;
  let long = max(length(px), length(py));
  // What a pixel resolves: its short side, or an eighth of its long one (the filter's reach).
  let foot = max(min(length(px), length(py)), long / 8.0);
  var slope = vec2f(0.0);
  var sea = vec2f(0.0);  // the sea alone, where it is what is read
  let near = in_window(xz, body.cells.x);
  // Water drawn for less (no mirror and no march: the caller's `view.x`) reads a near wave by one tap
  // and has one of the two ripple tiles.
  let less = body.view.x < -0.5;
  if (foot < 6.0 * body.cells.x) {
    var c = vec4f(0.0);
    if (foot < 0.35 * body.cells.x && !less) {
      c = sheet_smooth(kLayerFine, body.cells.x, xz);
    } else {
      c = sheet_tap(kLayerFine, body.cells.x, xz, px, py);
    }
    slope += near * (c.xy - c.zw);
    sea += c.zw;
  }
  // The gusts raise and lay the wind's share of the sea.
  let chop = body.chop.x * max(body.chop.z - body.chop.y, 0.0);
  let wind = body.wind.x * max(body.wind.z - body.wind.y, 0.0);
  let raised = sqrt(mix(1.0, gust * gust, wind / max(chop + wind, 1e-9)));
  let wide = in_window(xz, body.cells.y);
  let w = sheet_tap(kLayerWide, body.cells.y, xz, px, py);
  if (near < 1.0 || raised != 1.0) {
    let ws = sheet_tap(kLayerSea, body.cells.y, xz, px, py);
    slope += wide * (w.yz - ws.xy);
    sea += ws.xy;
  } else {
    slope += w.yz;  // the whole of it by the one tap: nothing asks for the sea apart
  }
  // The ripples' tiles hold something only where the sea has waves of its own or rain falls on it.
  if (foot < 3.0 * body.cells.w && body.chop.x + body.wind.x + frame.mist.z * body.rough.w > 0.0) {
    sea += sheet_tap(kLayerRipple, body.cells.w, xz, px, py).zw;
    if (!less) {
      sea += sheet_tap(kLayerRipple, body.cells.z, xz, px, py).xy;
    }
  }
  // Past the window the same sea turned by about 37 degrees and drawn 1.31 times as wide, laid
  // half and half over it: two tiles that never line up.
  if (near < 1.0) {
    let turn = mat2x2f(0.8, 0.6, -0.6, 0.8);
    let back = transpose(turn);
    let s = 1.0 / 1.31;
    let q = turn * xz * s + vec2f(3.1, 7.7);
    let qx = turn * px * s;
    let qy = turn * py * s;
    var o = sheet_tap(kLayerSea, body.cells.y, q, qx, qy).xy;
    if (foot < 6.0 * body.cells.x) {
      o += sheet_tap(kLayerFine, body.cells.x, q, qx, qy).zw;
    }
    let far = 0.5 * (1.0 - near);
    sea = (sea * (1.0 - far) + back * o * far) / sqrt((1.0 - far) * (1.0 - far) + far * far);
  }
  slope += sea * raised;
  let cut = log(6.2831853 / (3.0 * max(foot, 1e-4)));
  let lost = band_past(body.chop.xyz, cut) + band_past(body.wind.xyz, cut) * gust * gust;
  return vec3f(slope, lost);
}

// The sheet's height at `xz`, over cells `s` m across: the wide scale's.
fn sheet_height(xz: vec2f, s: f32) -> f32 {
  let in = in_window(xz, body.cells.y);
  if (in <= 0.0) {
    return 0.0;
  }
  let lod = max(log2(1.5 * s / body.cells.y), 0.0);
  return in * textureSampleLevel(sheets, sheet_sampler, xz / (body.cells.y * kSheetSide),
                                 sheet_layer(kLayerWide), lod).x;
}

// How far inside the water's own outline a place is, m (negative past a wall); -1 far off.
fn sheet_inside(xz: vec2f) -> f32 {
  let in = in_window(xz, body.cells.y);
  let d = textureSampleLevel(sheets, sheet_sampler, xz / (body.cells.y * kSheetSide),
                             sheet_layer(kLayerWide), 0.0).w;
  return mix(-1.0, d, in);
}

fn net_taps(q: vec2f, layer: i32, lod: f32) -> vec4f {
  let at = q / (body.cells.x * kSheetSide);
  // The sea's own net is there while something runs on a water wider than its window; else the
  // one net holds nothing else.
  let near = select(1.0, in_window(q, body.cells.x), body.chop.w > 0.5);
  var v = vec4f(0.0);
  if (near > 0.0) {
    v = near * textureSampleLevel(sheets, sheet_sampler, at, sheet_layer(kLayerNet + layer), lod);
  }
  if (near < 1.0) {
    v += (1.0 - near) * textureSampleLevel(sheets, sheet_sampler, at,
                                           sheet_layer(kLayerFar + layer), max(lod, 1.0));
  }
  return v;
}

// THE NET at a place `q` of the surface the light crossed: between two slices from `first`, by one
// tap where both lie in one layer.
fn net_between(q: vec2f, first: i32, count: i32, at: f32, lod: f32) -> f32 {
  let f = clamp(at, 0.0, f32(count) - 1.001);
  let i = first + i32(f);
  let v = net_taps(q, i >> 2, lod);
  if (at < 0.0) {
    // Nearer the surface than the first slice: the light not yet gathered.
    return mix(1.0, v[i & 3], clamp(1.0 + 0.5 * at, 0.0, 1.0));
  }
  var next = v[(i + 1) & 3];
  if ((i & 3) == 3) {
    next = net_taps(q, (i + 1) >> 2, lod).x;
  }
  return mix(v[i & 3], next, fract(f));
}

// The light on a point `depth` m under the surface over the mean there (1), seen at `foot` m a
// pixel, blurred `soft` m wide.
fn net_under(xz: vec2f, depth: f32, foot: f32, soft: f32) -> f32 {
  if (depth <= 0.0) {
    return 1.0;
  }
  let q = xz + body.key.xz / min(body.key.y, -0.2) * depth;
  let lod = log2(max(foot, soft) / body.cells.x);
  let at = log2(depth / kNetFirst) / log2(kNetGrow);
  return net_between(q, 0, i32(kNetDepths), at, max(lod, 0.0));
}

// The light a shaft carries at a point `depth` m under the surface, over the mean: one slice of the
// net all the way down, so a shaft is one straight beam from the crest that made it, and its bright
// core squared, as what the eye picks out of lit water is the beams and not the shade between.
const kShaftSlice = 3;
fn net_shaft(xz: vec2f, depth: f32, foot: f32) -> f32 {
  let q = xz + body.key.xz / min(body.key.y, -0.2) * depth;
  let v = net_taps(q, 0, log2(max(foot, 0.05 + 0.01 * depth) / body.cells.x))[kShaftSlice];
  return min(v * v, 6.0) - 0.8;
}

// The same for the light the water throws up, on its way `up` (unit), `height` m over it.
fn net_over(q: vec2f, height: f32, foot: f32) -> f32 {
  let at = log2(max(height, 1e-3) / kNetLow) / log2(kNetClimb);
  return net_between(q, i32(kNetDepths), i32(kNetHeights), at,
                     max(log2(max(foot, 1e-4) / body.cells.x), 0.0));
}

// HOW MUCH OF THE KEY LIGHT COMES TO A POINT `depth` m under the surface: all of it where its way up
// to the surface runs through water, none where a roof stands in it (a flooded tunnel, the dark under
// a shelf), easing over a hand's width. `steps` places on the way are looked at.
fn light_reaches(xz: vec2f, depth: f32, steps: i32) -> f32 {
  if (body.sheet.w < 1.5 || depth <= 0.0) {
    return 1.0;  // no roof stands in this water
  }
  let lean = body.key.xz / min(body.key.y, -0.2);
  let side = body.cells.y * kSheetSide;
  var lit = 1.0;
  for (var i = 0; i < steps; i++) {
    let down = depth * (f32(i) + 0.5) / f32(steps);
    let q = xz + lean * (depth - down);
    // How deep the water is open from the surface there, and where it begins again under a roof.
    let d = textureSampleLevel(sheets, sheet_sampler, q / side, sheet_layer(kLayerSea), 0.0).zw;
    lit = min(lit, max(smoothstep(-0.15, 0.0, d.x - down), smoothstep(-0.15, 0.0, down - d.y)));
  }
  return mix(1.0, lit, in_window(xz, body.cells.y));
}

// How much of the light on a level face under the water is the key light's, the share the net moves
// about: the sun's own where it reaches the water, a room's lamps taken as one.
fn net_share(xz: vec2f, depth: f32) -> f32 {
  let left = exp(-body.kd.g * max(depth, 0.0));
  if (body.wind.w > 0.0) {
    return sun_share(body.info.x, xz) * body.sun.x * left;
  }
  return -body.wind.w * left;
}
