// SPRITES DRAWN (render/sprites.hpp): one quad a sprite, its corners off the right and up the
// CPU staged for it (every facing rule is the CPU's), its texels read from the atlas sharp or
// smooth (premultiplied, so an edge never darkens), cut out at half coverage (`fs_cutout`: depth
// and its own motion written) or laid premultiplied over the picture (`fs_blend`: an added
// sprite's alpha out is 0, so the same blend adds it; the motion target's reactive channel only).
// Lit as a thin card by the sun, the sky, its own ambient and the lamps
// (`lamps_on_card`; an added sprite takes none).
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/sprite_quad.wgsl"

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) last_rel: vec3f,
  @location(2) uv: vec2f,  // 0..1 across the frame, v down
  @location(3) @interpolate(flat) sprite: u32,
}

@vertex
fn vs_main(@builtin(vertex_index) vid: u32, @builtin(instance_index) k: u32) -> VertexOut {
  let s = sprites[k];
  let c = sprite_corner(s, vid);
  var out: VertexOut;
  out.uv = c.uv;
  out.sprite = k;
  if ((s.info.w & STAGE) != 0u) {
    out.rel = s.last.xyz;
    out.last_rel = s.last.xyz;
    out.position = vec4f(c.clip, 0.5, 1.0);
    return out;
  }
  out.rel = s.centre.xyz + c.along;
  out.last_rel = s.last.xyz + c.along;
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  return out;
}

fn srgb_decode(c: vec3f) -> vec3f {
  let lo = c / 12.92;
  let hi = pow((c + 0.055) / 1.055, vec3f(2.4));
  return select(hi, lo, c <= vec3f(0.04045));
}

// A texel: linear colour premultiplied by its coverage, and the coverage. A palette number is
// coloured first, so its neighbours are mixed as colours.
fn texel(p: vec2i, r: AtlasRect, table: u32) -> vec4f {
  let c = textureLoad(atlas, p, r.page, 0);
  if (r.numbers) {
    return vec4f(srgb_decode(unpack4x8unorm(colours[recoloured(number_of(c), table)]).rgb) * c.a, c.a);
  }
  return vec4f(srgb_decode(c.rgb) * c.a, c.a);
}

fn frame_at(uv: vec2f, s: Sprite) -> vec4f {
  let r = atlas_rect(s.info.x);
  let table = s.numbers.x;
  let lo = r.lo;
  let hi = lo + vec2i(r.size) - 1;
  let at = uv * r.size;
  if (s.info.z == 0u) {
    return texel(clamp(lo + vec2i(floor(at)), lo, hi), r, table);
  }
  let f = at - 0.5;
  let base = vec2i(floor(f));
  let w = f - floor(f);
  let p00 = clamp(lo + base, lo, hi);
  let p11 = clamp(lo + base + 1, lo, hi);
  let a = texel(p00, r, table);
  let b = texel(vec2i(p11.x, p00.y), r, table);
  let c = texel(vec2i(p00.x, p11.y), r, table);
  let e = texel(p11, r, table);
  return mix(mix(a, b, w.x), mix(c, e, w.x), w.y);
}

// The sprite's premultiplied colour, lit, and its coverage times its opacity.
fn shaded(in: VertexOut) -> vec4f {
  let s = sprites[in.sprite];
  let t = frame_at(in.uv, s);
  let to_eye = -normalize(in.rel);
  let y = in.rel.y + frame.eye.y;
  // The face turned to the eye, lit as a thin card: the sun through it half as well as on it.
  let sun = sun_light_open(y) * (0.5 + 0.5 * dot(to_eye, frame.sun.xyz)) * 0.5;
  // The lamps on it as the sun is, wherever it stands (a lamp lights a card indoors too); an
  // added sprite is light of its own and takes none.
  var lamps = vec3f(0.0);
  if (s.info.y != 2u) {
    lamps = lamps_on_card(in.rel, to_eye, in.position.xyz);
  }
  let light = s.light.y * (sun + sky_irradiance(to_eye)) + s.ambient.rgb + lamps;
  let c = t.rgb * s.colour.rgb * (light / PI + s.light.x * white_luminance());
  return vec4f(c, t.a) * s.colour.a;
}

struct FragmentOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,  // rg: the screen motion (uv), b: reactive
}

@fragment
fn fs_cutout(in: VertexOut) -> FragmentOut {
  let p = shaded(in);
  if (p.a < 0.5) {
    discard;
  }
  let uv = in.position.xy * frame.size.zw;
  var out: FragmentOut;
  out.colour = vec4f(haze(p.rgb / p.a, uv, length(in.rel)), 1.0);
  out.motion = vec4f(screen_motion(frame, vec4f(in.last_rel, 1.0), in.position.xy), 0.0, 0.0);
  return out;
}

@fragment
fn fs_blend(in: VertexOut) -> FragmentOut {
  let s = sprites[in.sprite];
  let p = shaded(in);
  let uv = in.position.xy * frame.size.zw;
  let dist = length(in.rel);
  var out: FragmentOut;
  if (s.info.y == 3u) {
    // Painted: whole or not there, as a cutout.
    if (p.a < 0.5) {
      discard;
    }
    let solid = p.rgb / p.a;
    out.colour = vec4f(solid, 1.0);
    if ((s.info.w & HAZED) != 0u) {
      out.colour = vec4f(haze(solid, uv, dist), 1.0);
    }
    out.motion = vec4f(0.0, 0.0, 1.0, 0.0);
    return out;
  }
  if ((s.info.w & HAZED) == 0u) {
    out.colour = vec4f(p.rgb, select(p.a, 0.0, s.info.y == 2u));
  } else if (s.info.y == 2u) {
    // Added light fades with the air and adds none of its own.
    out.colour = vec4f(haze(p.rgb, uv, dist) - haze(vec3f(0.0), uv, dist), 0.0);
  } else {
    // Over: the colour behind the haze, premultiplied by the coverage.
    let straight = select(vec3f(0.0), p.rgb / p.a, p.a > 1e-4);
    out.colour = vec4f(haze(straight, uv, dist) * p.a, p.a);
  }
  out.motion = vec4f(0.0, 0.0, min(p.a + max(max(out.colour.r, out.colour.g), out.colour.b), 1.0), 0.0);
  return out;
}

// A shadow: the picture behind, each pixel's read a little off by the pattern, darkened.
@fragment
fn fs_shadow(in: VertexOut) -> FragmentOut {
  let s = sprites[in.sprite];
  if (frame_at(in.uv, s).a * s.colour.a < 0.5) {
    discard;
  }
  let last = vec2f(textureDimensions(behind)) - 1.0;
  let from_px = vec2i(clamp(floor(in.position.xy) + shadow_offset(in.position.xy, s.info.w), vec2f(0.0), last));
  var out: FragmentOut;
  out.colour = vec4f(textureLoad(behind, from_px, 0).rgb * shadow.keep.rgb, 1.0);
  out.motion = vec4f(0.0, 0.0, 1.0, 0.0);
  return out;
}
