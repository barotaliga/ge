// THE ACID AS ITS PICTURES READ IT: the field round the eye (slime_types.wgsl), its marbling and
// colours, shared by the surface from above, the air over it and the view from under it. After
// frame.wgsl and liquid_body.wgsl.
#include "render/wgsl/slime_types.wgsl"

@group(2) @binding(0) var<uniform> slime: SlimeView;
@group(2) @binding(1) var slime_flow: texture_2d<f32>;
@group(2) @binding(2) var slime_stuff: texture_2d<f32>;

// How much of what a body did shows at plan point `p`: all inside the window, none past it, and
// none on a body of liquid whose field this is not (the marbling goes on over both).
fn slime_near(p: vec2f) -> f32 {
  let size = slime.window.z * slime.window.w;
  let rim = min(p - slime.window.xy, slime.window.xy + size - p);
  return smoothstep(0.0, slime.info.z, min(rim.x, rim.y)) * body.slime1.w;
}

fn slime_uv(p: vec2f) -> vec2f {
  return p / (slime.window.z * slime.window.w);
}

fn slime_flow_at(p: vec2f) -> vec4f {
  let f = textureSampleLevel(slime_flow, linear_repeat, slime_uv(p), 0.0);
  return vec4f(f.x * slime_near(p), f.yzw);
}

fn slime_stuff_at(p: vec2f) -> vec4f {
  let s = textureSampleLevel(slime_stuff, linear_repeat, slime_uv(p), 0.0);
  let k = slime_near(p);
  return vec4f(s.xy * k, s.z, s.w * k);
}

// The height smoothed over a cell and its slope (a quadratic B-spline's: no facets).
fn slime_height(p: vec2f) -> vec3f {
  let size = slime.window.z * slime.window.w;
  let e = slime.window.z;
  let uv = p / size;
  let o = e / size;
  let a = textureSampleLevel(slime_flow, linear_repeat, uv + vec2f(-o, -o) * 0.75, 0.0).x;
  let b = textureSampleLevel(slime_flow, linear_repeat, uv + vec2f(o, -o) * 0.75, 0.0).x;
  let c = textureSampleLevel(slime_flow, linear_repeat, uv + vec2f(-o, o) * 0.75, 0.0).x;
  let d = textureSampleLevel(slime_flow, linear_repeat, uv + vec2f(o, o) * 0.75, 0.0).x;
  let k = slime_near(p);
  return vec3f(0.25 * (a + b + c + d), (b + d - a - c) / (3.0 * e), (c + d - a - b) / (3.0 * e)) * k;
}

// THE MARBLING at plan point `p`, down to a finger's width: the field's own at three sizes, the
// finer ones the same turning stuff seen smaller, bent by the coarser and faded out where they are
// too fine to see. x: 0 the dark deep, 1 the bright thread; y: a vein, 1 along the seam between.
fn slime_marble(p: vec2f, foot: f32) -> vec2f {
  let m0 = textureSampleLevel(slime_stuff, linear_repeat, slime_uv(p), 0.0).b;
  let bend = vec2f(m0 - 0.5, 0.5 - m0) * 0.35;
  let turn = mat2x2f(0.8, 0.6, -0.6, 0.8);
  let k1 = 1.0 - smoothstep(0.012, 0.055, foot);
  let k2 = 1.0 - smoothstep(0.004, 0.018, foot);
  var m1 = 0.5;
  var m2 = 0.5;
  if (k1 > 0.0) {
    m1 = textureSampleLevel(slime_stuff, linear_repeat, slime_uv(turn * p * 3.1 + bend), 0.0).b;
  }
  if (k2 > 0.0) {
    m2 = textureSampleLevel(slime_stuff, linear_repeat,
                            slime_uv(turn * turn * p * 8.7 + bend * 2.0 + m1 * 0.5), 0.0).b;
  }
  let f = 0.5 + (m0 - 0.5) * 0.46 + (m1 - 0.5) * 0.6 * k1 + (m2 - 0.5) * 0.36 * k2;
  let seam = abs(f - 0.6);
  let sharp = 220.0 / (1.0 + 9000.0 * foot * foot);  // as wide as a pixel sees it, and as faint
  return vec2f(smoothstep(0.1, 1.0, f), exp(-seam * seam * sharp) * sqrt(sharp / 220.0));
}

// The pigment's own curls at plan point `p`, 0..1: the cheapest cloud there is, one read of a noise
// already made, and one that turns.
fn slime_curl(p: vec2f) -> f32 {
  return textureSampleLevel(slime_stuff, linear_repeat, slime_uv(p), 0.0).b;
}

// The same with its edges gone (the field keeps it so): what the gas is shaped by.
fn slime_soft_curl(p: vec2f) -> f32 {
  return textureSampleLevel(slime_flow, linear_repeat, slime_uv(p), 0.0).w;
}

// The marbling at its two coarser sizes alone: what hangs under the surface, which nothing shows
// sharply.
fn slime_marble_deep(p: vec2f, foot: f32) -> vec2f {
  let m0 = textureSampleLevel(slime_stuff, linear_repeat, slime_uv(p), 0.0).b;
  let k1 = 1.0 - smoothstep(0.012, 0.055, foot);
  var m1 = 0.5;
  if (k1 > 0.0) {
    let turn = mat2x2f(0.8, 0.6, -0.6, 0.8);
    m1 = textureSampleLevel(slime_stuff, linear_repeat,
                            slime_uv(turn * p * 3.1 + vec2f(m0 - 0.5, 0.5 - m0) * 0.35), 0.0).b;
  }
  let f = 0.5 + (m0 - 0.5) * 0.5 + (m1 - 0.5) * 0.75 * k1;
  let seam = abs(f - 0.6);
  let sharp = 160.0 / (1.0 + 9000.0 * foot * foot);
  return vec2f(smoothstep(0.1, 1.0, f), exp(-seam * seam * sharp) * sqrt(sharp / 220.0));
}

// ITS OWN COLOUR: the Kubelka-Munk reflectance of a thick layer of it.
fn slime_own() -> vec3f {
  let ks = body.absorb.rgb / max(body.scatter.rgb, vec3f(1e-4));
  return 1.0 + ks - sqrt(ks * ks + 2.0 * ks);
}

fn slime_luma(c: vec3f) -> f32 {
  return dot(c, vec3f(0.2126, 0.7152, 0.0722));
}

// How strongly it glows where the light on a level face is `lit` of a white one's: whole in a lit
// room, a glimmer in a dark one, where the same glow would read as a lamp under the pool.
fn slime_glows(lit: f32) -> f32 {
  return mix(0.15, 1.0, smoothstep(0.0, 0.5, lit));
}

// Its hue at a luminance of 1, and that hue run toward the pale yellow an acid boils at
// (`hue`: slime_hue's, worked out once a pixel).
fn slime_hue() -> vec3f {
  let own = slime_own() + body.glow.rgb / max(slime_luma(body.glow.rgb), 1.0) * 0.2;
  let c = pow(own / max(max(own.r, own.g), max(own.b, 1e-4)), vec3f(1.25));
  return c / max(slime_luma(c), 0.05);
}
fn slime_boil(hue: vec3f, x: f32) -> vec3f {
  let hot = vec3f(1.05, 1.08, 0.42);
  return mix(hue, hot, smoothstep(0.15, 1.3, x) * 0.8);
}

// What it dissolved: blood, thinning to a brown as the acid eats it.
const kStainFresh = vec3f(0.20, 0.006, 0.004);
const kStainEaten = vec3f(0.045, 0.016, 0.004);
