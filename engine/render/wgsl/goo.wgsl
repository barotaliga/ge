// A SUBSTANCE LIT (render/goo.hpp): what a creature throws, shaded the same in the air, in its
// drops and where it lands. Included after frame.wgsl and blackbody.wgsl; the including shader's
// group 1 starts with this table.
//
// ge:summary Shared WGSL of the thrown substances: the table, the heat, the shade, a drop's ball
// ge:keywords render goo wgsl substance acid lava flesh void shade translucent gloss crust drop
// ge:keywords goo_shade goo_heat goo_dealt goo_room goo_drop
// ge:skill render

struct GooRow {
  body: vec3f,
  clear: f32,
  glow: vec3f,
  gloss: f32,
  heat: f32,
  dark: f32,
  grain: f32,
  broken: f32,  // 0 in the table; a shader's own: how much its glint is broken into spots, 0..1
}
struct GooTable {
  now: f32,
  pixel: f32,  // a pixel's size 1 m away, m
  pad: vec2f,
  kinds: array<GooRow, 8>,
  heat: array<vec4f, kBlackbodyRows>,
}
@group(1) @binding(0) var<uniform> goo: GooTable;

const kGooHotK = 2400.0;   // the temperature whose glow is kGooHotKeys
const kGooHotKeys = 9.0;   // whites the eye is adapted to

fn goo_dealt(seed: u32, salt: u32) -> f32 {
  var x = (seed ^ (salt * 2654435761u)) * 747796405u + 2891336453u;
  x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
  return f32(((x >> 22u) ^ x) & 0xffffu) / 65535.0;
}
fn goo_dealt3(seed: u32, salt: u32) -> vec3f {
  return vec3f(goo_dealt(seed, salt), goo_dealt(seed, salt + 1u), goo_dealt(seed, salt + 2u));
}

// The glow of something at `kelvin`, in the picture's units; the eye compresses it, so a dull red
// still shows.
fn goo_heat(kelvin: f32) -> vec3f {
  if (kelvin < kBlackbodyLoK) {
    return vec3f(0.0);
  }
  let c = blackbody_coord(kelvin);
  let i = u32(c);
  let g = blackbody_mix(goo.heat[i], goo.heat[min(i + 1u, kBlackbodyRows - 1u)], fract(c),
                        goo.heat[u32(blackbody_coord(kGooHotK))].w);
  return g * pow(max(max(g.r, max(g.g, g.b)), 1e-5), -0.6) * (kGooHotKeys * white_luminance());
}

// What a wet skin looking along `d` mirrors of the room, in the light there: a dim wall, a lit band
// over it, the ceiling dimmer, the floor below. The hard steps are what the eye reads as wet. A
// room is its walls, stone and rust far under white: only the lamp's own glint is white.
const kGooWalls = vec3f(0.27, 0.235, 0.19);
fn goo_room(d: vec3f) -> vec3f {
  return kGooWalls *
         (0.25 + 1.1 * smoothstep(0.15, 0.4, d.y) * (1.0 - 0.6 * smoothstep(0.62, 0.86, d.y)) +
          0.25 * smoothstep(0.15, 0.5, -d.y));
}

// The light on it: the irradiance over pi (a white face's luminance there), the way most of it
// comes from and how much of it does.
struct GooLit {
  light: vec3f,
  to: vec3f,
  share: f32,
}

// A substance's face: its normal, the way to the eye, where in its own noise it is, how thick it is
// behind there (m), and how molten a hot one still is (1 poured, 0 all crust). Premultiplied.
fn goo_shade(g: GooRow, n: vec3f, v: vec3f, seat: vec3f, thick: f32, lit: GooLit,
             molten: f32) -> vec4f {
  let nv = clamp(dot(n, v), 0.0, 1.0);
  let rim = 1.0 - nv;
  let fresnel = 0.04 + 0.96 * rim * rim * rim * rim * rim;
  let s = textureSampleLevel(cloud_noise, linear_repeat, seat * g.grain, 0.0).rg;
  let white = white_luminance();
  var a = 1.0 - exp(-thick / g.clear);
  // Light wraps round a clear body, and comes through it from behind.
  let soft = clamp(g.clear / 0.05, 0.0, 1.0);
  let direct = max((dot(n, lit.to) + 0.6 * soft) / (1.0 + 0.6 * soft), 0.0);
  let wide = 0.6 + 0.4 * n.y;
  let behind = pow(max(dot(-v, normalize(lit.to + 0.35 * n)), 0.0), 3.0) *
               exp(-thick / (3.0 * g.clear)) * soft;
  let own = g.body * (0.62 + 0.76 * s.r);
  var rgb = own * lit.light * (mix(wide, 1.7 * direct, lit.share) + 1.6 * behind) * a;
  // Its own light: from all through it, or a dark one's at its rim, drawn round it.
  let inner = a * (0.45 + 1.0 * s.g) * (1.0 - 0.45 * nv);
  let halo = pow(rim, 2.2) * (0.25 + 2.2 * smoothstep(0.42, 0.7, s.g));
  rgb = rgb * (1.0 - 0.9 * g.dark) + g.glow * (white * mix(inner, halo, g.dark));
  a = max(a, g.dark);
  // Its wet skin.
  let h = normalize(lit.to + v);
  let glint = pow(max(dot(n, h), 0.0), mix(14.0, 220.0, g.gloss)) * mix(0.3, 5.0, g.gloss) *
              (1.0 - g.broken);
  let mirrored = goo_room(reflect(-v, n)) * (0.05 * g.gloss + fresnel);
  let wet = g.gloss * (glint * lit.share + mirrored);
  rgb += lit.light * wet;
  a = max(a, min(fresnel * g.gloss, 1.0));
  if (g.heat > 0.0) {
    // The crust closes from where it is thick; the heat stays in its cracks.
    let t = textureSampleLevel(cloud_noise, linear_repeat, seat * (2.7 * g.grain) + s.rgr * 0.2,
                               0.0).r;
    let crack = 1.0 - smoothstep(0.0, 0.05 + 0.3 * molten * molten, abs(s.r - 0.5 + 0.35 * (t - 0.5)));
    let skin = mix(crack, 1.0, smoothstep(0.62, 1.0, molten));
    let k = g.heat * mix(0.4, 1.0, skin) * (0.58 + 0.42 * molten);
    rgb += goo_heat(k);
    a = 1.0;
  }
  return vec4f(min(rgb, vec3f(60000.0)), clamp(a, 0.0, 1.0));
}

// A FLYING DROP on its card: `q` over the card (-1..1, x along its flight), drawn out `long` times,
// `r` its radius in m, `ex` and `ey` the card's axes. No alpha past its edge.
fn goo_drop(g: GooRow, q: vec2f, long: f32, r: f32, ex: vec3f, ey: vec3f, e: vec3f, seat: vec3f,
            lit: GooLit, molten: f32) -> vec4f {
  // A tear: round at its head, drawn to a point behind.
  let wide = mix(1.0, sqrt(clamp(0.5 + 0.5 * q.x, 0.0, 1.0)) * 1.12, clamp(long - 1.0, 0.0, 1.0));
  let y = q.y / max(wide, 0.02);
  let r2 = q.x * q.x + y * y;
  if (r2 >= 1.0) {
    return vec4f(0.0);
  }
  let up = sqrt(1.0 - r2);
  let n = normalize(ex * (q.x / long) + ey * y + e * up);
  return goo_shade(g, n, e, seat + n * 0.05, 2.0 * r * up * wide, lit, molten) *
         (1.0 - smoothstep(0.75, 1.0, r2));
}
