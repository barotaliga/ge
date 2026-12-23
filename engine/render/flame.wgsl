// THE FLAMES DRAWN (render/flame.hpp): one card a flame, facing the eye over the gas's own hull
// (the whole screen when the eye is inside it), and per pixel a few looks through the gas.
//
// A flame is mostly a SKIN: the fuel's gas and the air meet in a thin wrinkled sheet, and that sheet
// is where it burns, with a paler glow of hot soot filling what it wraps. So the gas is a field, how
// far inside the sheet a point is (`flame_field`), and between two looks along the ray the light is
// the integral of the sheet and the soot over the field's change, in closed form. The sheet stays a
// sharp bright edge however far apart the looks are, which is why so few of them do, and nothing
// is left for the resolve to average.
//
// Every wrinkle is read out of the frame's tileable noise in the gas's own frame: the moment it
// left the fuel. It climbs as it speeds up, puffing (render/flame.hpp § THE MOTION). Light is
// added to the picture; a big fire's smoky lanes hide a little of what is behind them. The motion
// target's reactive channel keeps the resolve to a couple of frames of it.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/blackbody.wgsl"

struct GpuFlame {
  base: vec4f,   // camera-relative base, m; the height at this level
  shape: vec4f,  // radius; the hottest gas, K; the core's luminance, cd/m^2 (negative: times a
                 // white face's under the scene's light); the seed's phase
  wind: vec4f,   // the tip's offset a metre of height (x, z); the puffs a second; the blue base
  bound: vec4f,  // the bounding sphere's camera-relative centre and radius
}

@group(1) @binding(0) var<uniform> flame_table: array<vec4f, kBlackbodyRows>;
@group(1) @binding(1) var<storage, read> flames: array<GpuFlame>;
@group(1) @binding(2) var scene_depth: texture_depth_2d;

const kFlameLooks = 9u;      // looks through the gas, near; a far flame takes fewer
const kFlameSheet = 0.07;    // the burning sheet's half width, of the field
const kFlameReactive = 0.5;  // the new frame's share of the resolve over the gas at most
const kFlameCover = 5.0;    // how much of what is behind it a bright gas hides (of its shown light^2)
const kFlameFilm = 0.5;      // how fast each primary saturates past white
const kFlameKnee = 0.4;      // the gas shows kFlameGlare x log2(1 + its light / this), in the
const kFlameGlare = 0.38;    // picture's units (white is about 1): every doubling a step brighter
const kFlameSmoky = 0.28;    // m: past this radius a fire carries lanes of soot

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) @interpolate(flat) id: u32,
  @location(1) @interpolate(flat) looks: u32,
}

const kFlameCorners = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0),
                                      vec2f(-1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, 1.0));

// The hull's radius about its leaning axis, and its foot and top, m.
fn flame_hull(f: GpuFlame) -> vec3f {
  return vec3f(f.shape.x * 1.75 + 0.05 * f.base.w, -0.1 * f.base.w, 1.36 * f.base.w);
}

// How far the axis has leaned at height `y` of the flame's, m a unit of wind.
fn flame_lean(f: GpuFlame, y: f32) -> f32 {
  return y * f.base.w * clamp(y, 0.0, 1.3);
}

@vertex
fn vs_main(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> VertexOut {
  var out: VertexOut;
  out.id = iid;
  let f = flames[iid];
  let b = f.bound;
  let corner = kFlameCorners[vid];
  let dist = length(b.xyz);
  // A pixel's size there: a flame a few dozen pixels wide needs no more than four looks.
  let wide = f.shape.x / dist * frame.size.y;
  out.looks = u32(clamp(3.0 + wide * 0.12, 4.0, f32(kFlameLooks)));
  if (dist < b.w * 1.2) {
    // The eye inside (or at) the gas: the whole screen, every pixel's ray tested.
    out.position = vec4f(corner, 0.5, 1.0);
    return out;
  }
  let hull = flame_hull(f);
  let to_eye = -b.xyz / dist;
  var side = cross(vec3f(0.0, 1.0, 0.0), to_eye);
  if (dot(side, side) < 1e-6) {
    side = vec3f(1.0, 0.0, 0.0);
  }
  let right = normalize(side);
  let up = cross(to_eye, right);
  // The hull seen from the eye: its lean drawn across, its height foreshortened, both grown by
  // how much nearer its near side is.
  let lean = flame_lean(f, 1.36) * f.wind.xy;
  let across = abs(dot(vec3f(lean.x, 0.0, lean.y), right));
  let level = length(vec2f(to_eye.x, to_eye.z));
  let half_h = 0.5 * (hull.z - hull.y);
  let big = dist / max(dist - hull.x - length(lean) * 0.5, 0.3 * dist);
  let w = (hull.x + 0.5 * across) * big;
  let h = (half_h * level + (hull.x + 0.5 * length(lean)) * abs(to_eye.y)) * big;
  let mid = f.base.xyz + vec3f(lean.x, hull.z + hull.y, lean.y) * 0.5;
  out.position = frame.view_proj * vec4f(mid + right * (corner.x * w) + up * (corner.y * h), 1.0);
  return out;
}

// The blackbody's colour times its brightness relative to the flame's hottest gas.
fn flame_colour(kelvin: f32, hottest: f32) -> vec3f {
  let x = blackbody_coord(kelvin);
  let i = u32(x);
  let y = blackbody_coord(hottest);
  let j = u32(y);
  let top = mix(flame_table[j].w, flame_table[min(j + 1u, 63u)].w, fract(y));
  // A cooling gas dims steeply; the eye's response is gentler than the radiance.
  let c = blackbody_mix(flame_table[i], flame_table[min(i + 1u, 63u)], fract(x), top);
  let rel = clamp(dot(c, vec3f(0.2126, 0.7152, 0.0722)), 1e-12, 1.0);
  return c * pow(rel, -0.55);
}

// The teardrop's radius at height `y` (of the flame's): rooted on the fuel two fifths as wide as
// its widest (a flame wraps the wick or the pitch it burns, never balancing on a point), widest an
// eighth up, a point at the tip.
fn flame_profile(y: f32) -> f32 {
  let root = 0.4 + 0.6 * sqrt(clamp(y / 0.12, 0.0, 1.0));
  return 1.05 * root * pow(clamp(1.0 - y, 0.0, 1.0), 0.6) * smoothstep(-0.06, 0.0, y);
}

// The puffs' phase at `t` (render/flame.hpp's flame_puff_phase): the rate a little unsteady.
fn flame_puff(hz: f32, t: f32, phase: f32) -> f32 {
  let c = hz * t;
  return c + 0.10 * sin(kTau * (0.37 * c + phase)) + 0.07 * sin(kTau * (0.61 * c + 1.7 * phase));
}

const kTau = 6.2831853;
const kTransit = 1.3;  // render/flame.hpp's kFlameTransit: puff cycles from the fuel to the tip

// How long ago the gas at height `y` (of the flame's) left the fuel, in transits: buoyant gas
// speeds up as the square root of its height, so its time of flight grows as sqrt(y) (eased at the
// fuel, where it starts at a crawl rather than at rest). 1 at the tip.
fn flame_age(y: f32) -> f32 {
  return (sqrt(max(y, 0.0) + 0.04) - 0.2) / (sqrt(1.04) - 0.2);
}

struct Gas {
  inside: f32,  // how far inside the burning sheet: 0 on it, 1 on the axis, below 0 in the air
  y: f32,       // the height it burns at, of the flame's
  soot: f32,    // how thick the glowing soot is, in streaks the flow drew out
  blue: f32,    // the blue base's share
}

// The gas at camera-relative `p`.
fn flame_field(f: GpuFlame, p: vec3f, t: f32) -> Gas {
  var g: Gas;
  let radius = f.shape.x;
  var q = p - f.base.xyz;
  let y = q.y / f.base.w;
  let hz = f.wind.z;
  let phase = f.shape.w;
  let yc = clamp(y, 0.0, 1.3);
  // When the gas here left the fuel: every motion below is read in the gas's own frame, so a
  // parcel keeps its eddies as it climbs and stretches as it speeds up.
  let born = t - flame_age(y) * kTransit / hz;
  let bend = q.y * yc;
  q = vec3f(q.x - f.wind.x * bend, q.y, q.z - f.wind.y * bend);
  // Air no eddy can bring the sheet to: nothing to look up.
  let reach = radius * (1.3 + 1.6 * yc * sqrt(yc));
  let axis = length(q.xz);
  g.y = y;
  if (axis > reach || y < -0.07 || y > 1.36) {
    g.inside = -1.0;
    return g;
  }
  // The rows of noise its eddies lie in: across in cells of a few radii, along the moment it left.
  // The noise's own cell is an eighth of its tile.
  let rise = vec3f(phase * 1.37, -born * hz * 0.17 + phase * 0.66, phase * 0.89);
  // A broad fire's eddies are no wider than a torch's twice over, so it parts into several tongues.
  let cell = radius / (1.0 + 2.6 * max(radius - 0.1, 0.0));
  let across = vec3f(q.x, 0.0, q.z) / (cell * 20.0);
  let slow = textureSampleLevel(cloud_noise, linear_repeat, across * 0.45 + rise * 0.5, 0.0).rg;
  let eddy = textureSampleLevel(cloud_noise, linear_repeat, across + rise + vec3f(0.37, 0.0, 0.61),
                                0.0).rg;
  // The fuel's sway carried up, wider the higher it is, and the eddies on it.
  let drift = (vec2f(slow.r, slow.g * 0.6 + eddy.r * 0.4) - vec2f(0.5, 0.45)) *
              (cell * (0.5 + 3.4 * yc * sqrt(yc)));
  let tear = (vec2f(eddy.r, eddy.g) - vec2f(0.5, 0.42)) * (cell * (0.35 + 2.2 * yc));
  let r = length(q.xz + drift + tear);
  // The puff this gas rode up in: its ring swells the body low down and, high up, pinches the
  // flame off between two puffs, so the top leaves as a pocket that rises and burns out.
  let puff = cos(kTau * flame_puff(hz, born, phase));
  let ye = y - (slow.r - 0.5) * 0.55 * yc;
  let swell = 1.0 + 0.16 * puff * smoothstep(0.05, 0.35, ye);
  let body = max(flame_profile(min(ye, 0.94)), 0.0) * swell * radius;
  let pinch = max(1.4 * (ye - 0.55) - 0.5 - 0.5 * puff, 0.0);
  let deep = 0.45 + 2.9 * yc;
  g.inside = min(1.0 - r / (body + 1e-5) - pinch * 2.2, (y + 0.07) * 7.0);
  g.y = ye;
  if (g.inside + 0.2 * deep < -0.3) {
    return g;
  }
  // Fingers: the sheet drawn up into tongues with clear air between them, deeper toward the tip.
  let fine = textureSampleLevel(cloud_noise, linear_repeat,
                                vec3f(across.x * 2.9, rise.y * 1.25, across.z * 2.9) +
                                  vec3f(phase, 0.21, 0.83), 0.0).rg;
  let finger = (0.62 * fine.g + 0.38 * fine.r) - 0.36;
  g.inside -= finger * deep;
  if (g.inside < -0.25) {
    return g;
  }
  let lick = textureSampleLevel(cloud_noise, linear_repeat,
                                vec3f(across.x * 5.0, rise.y * 1.6, across.z * 5.0) +
                                  vec3f(phase * 2.1, 0.0, 0.4), 0.0).r;
  let vein = smoothstep(0.36, 0.7, 0.55 * lick + 0.45 * fine.r);
  g.soot = mix(0.9, 0.06 + 2.1 * vein * vein, smoothstep(-0.05, 0.3, ye));
  g.blue = f.wind.w * (1.0 - smoothstep(0.0, 0.25, ye)) * smoothstep(-0.05, 0.02, y);
  return g;
}

// The integral of a bell of half width `w` about 0, from below up to `x`.
fn flame_bell(x: f32, w: f32) -> f32 {
  return w * tanh(x / w);
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,  // b only: the reactive mask
}

@fragment
fn fs_main(in: VertexOut) -> FragmentOut {
  let f = flames[in.id];
  let uv = in.position.xy * frame.size.zw;
  let d = view_ray(frame, uv);
  // The ray against the hull: a cylinder round the axis to where it has leaned by the tip's height,
  // widened by how far the bent axis strays from that line, between its foot and its top.
  let hull = flame_hull(f);
  let lean = f.wind.xy * f.base.w;
  let radius = hull.x + 0.3 * length(lean);
  let slope = f.wind.xy * 1.1;
  let o = -f.base.xyz;
  let a = d.xz - slope * d.y;
  let b = o.xz - slope * o.y;
  let aa = max(dot(a, a), 1e-9);
  let ab = dot(a, b);
  let disc = ab * ab - aa * (dot(b, b) - radius * radius);
  if (disc <= 0.0) {
    discard;
  }
  let root = sqrt(disc);
  let dy = select(d.y, 1e-6, abs(d.y) < 1e-6);
  let y0 = (hull.y - o.y) / dy;
  let y1 = (hull.z - o.y) / dy;
  let t0 = max(max((-ab - root) / aa, min(y0, y1)), 0.0);
  var t1 = min((-ab + root) / aa, max(y0, y1));
  // Stopped at what is in front: the scene's depth along this ray.
  let z = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  if (z > 0.0) {
    let w = frame.inv_view_proj * vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, z, 1.0);
    t1 = min(t1, length(w.xyz / w.w));
  }
  if (t1 <= t0) {
    discard;
  }
  let t = frame.time.x;
  let looks = in.looks;
  let ds = (t1 - t0) / f32(looks);
  var sum = vec3f(0.0);
  var smoke = 0.0;
  // A torch or smaller has a white-hot heart low in the gas. Far off that heart is a pixel or two
  // that the glow round it would drown, so it is drawn as wide as an eye sees it.
  let small = 1.0 - smoothstep(0.09, 0.15, f.shape.x);
  let far = 1.0 - smoothstep(8.0, 40.0, f.shape.x / length(f.bound.xyz) * frame.size.y);
  let heart = small * mix(1.6, 2.6, far);
  let skin = mix(0.4, 0.1, far);
  let smoky = clamp((f.shape.x - kFlameSmoky) * 3.0, 0.0, 1.0);
  var last = flame_field(f, d * t0, t);
  for (var k = 1u; k <= looks; k++) {
    let g = flame_field(f, d * (t0 + f32(k) * ds), t);
    let most = max(g.inside, last.inside);
    if (most > -0.35) {
      // The sheet's and the soot's share of this stretch, as if the field ran straight across it.
      let low = min(g.inside, last.inside);
      let run = max(most - low, 1e-3);
      let sheet = (flame_bell(most - 0.1, kFlameSheet) - flame_bell(low - 0.1, kFlameSheet)) / run;
      let fill = (max(most, 0.0) - max(low, 0.0)) / run;
      let y = 0.5 * (g.y + last.y);
      let deep = clamp(most, 0.0, 1.0);
      let up = clamp(y, 0.0, 1.25);
      let soot = 0.5 * (g.soot + last.soot);
      // The sheet is cooler than the soot it feeds; both cool as they climb.
      let fade = 1.0 - 0.33 * up;
      let hot = f.shape.y * fade * (0.8 + 0.2 * sqrt(deep));
      sum += flame_colour(f.shape.y * 0.8 * fade, f.shape.y) * (sheet * 0.55 * (0.35 + 0.65 * soot)) +
             flame_colour(hot, f.shape.y) * (fill * soot * (0.06 + 1.25 * deep) *
                                             (1.0 - 0.55 * smoothstep(0.35, 1.1, up))) +
             flame_colour(f.shape.y, f.shape.y) *
                 (fill * heart * smoothstep(skin, skin + 0.4, deep) * (1.0 - smoothstep(0.15, 0.8, up)));
      let b0 = 0.5 * (g.blue + last.blue);
      sum += vec3f(0.10, 0.22, 1.0) * (0.6 * b0 * sheet);
      smoke += smoky * fill * smoothstep(0.25, 0.9, up) * (1.0 - smoothstep(0.4, 0.85, soot));
    }
    last = g;
  }
  // Through the core's width the sum is about the core's luminance (a negative: that many white
  // faces' under the scene's own light, taken to cd/m^2).
  var core = f.shape.z;
  if (core < 0.0) {
    core = -core * white_luminance() * kSunLux / frame.world.y;
  }
  let nits = core * sum * ds / (1.2 * f.shape.x);
  // The eye's local adaptation to a bright source: the gas is shown on a log scale of its light
  // (its hue kept), so a core a thousand times the room reads yellow-white and its cooler rim and
  // tongues orange and red rather than all of it clipping to one white.
  let e = exposure();
  let shown = nits * (frame.world.y / kSunLux) * e;
  let peak = max(shown.r, max(shown.g, shown.b));
  let squeezed = kFlameGlare * log2(1.0 + peak / kFlameKnee);
  // And, as an eye or a film does with a source far past white, each primary saturates on its own:
  // the hottest gas runs from orange through yellow to white, its cooler rim stays orange.
  let film = 1.0 - exp(-shown * kFlameFilm);
  let bright = film / max(max(film.r, max(film.g, film.b)), 1e-6);
  // A small flame keeps that order however bright it stands against its room: its rim orange and
  // dim enough to stay so, its heart pale and then white, by the share of its own core's light.
  let share = max(nits.r, max(nits.g, nits.b)) / max(core, 1e-6);
  let pale = smoothstep(0.4, 2.6, share);
  let ember = mix(shown / max(peak, 1e-6), vec3f(1.0, 0.4, 0.05), 0.75);
  let hue = mix(bright, mix(ember * 0.32, vec3f(1.0, 0.84, 0.45), pale), small);
  let light = hue * squeezed / e;
  let lum = dot(light, vec3f(0.2126, 0.7152, 0.0722));
  let hide = 1.0 - exp(-1.6 * smoke * ds / f.shape.x);
  if (lum <= 1e-7 && hide <= 0.0) {
    discard;
  }
  var out: FragmentOut;
  // The gas adds to what is behind it, but where it is bright itself it hides that too: over a wall
  // lit nearly to white the sum would bleach the core to a pale pink.
  let own = max(hue.r, max(hue.g, hue.b)) * squeezed;
  let cover = 1.0 - exp(-kFlameCover * own * own);
  out.colour = vec4f(light, max(0.6 * hide, cover));
  // Reactive, but not wholly: the resolve keeps about two frames of history over the gas (its
  // motion is slow beside a frame) without smearing the fire.
  out.motion = vec4f(0.0, 0.0, kFlameReactive * clamp(lum * 4.0 + hide, 0.0, 1.0), 0.0);
  return out;
}
