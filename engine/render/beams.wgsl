// THE BEAMS DRAWN (render/beams.hpp): every segment of every beam's channel a ribbon facing the
// eye, its glowing sheath and white-hot core added over the picture, rippling along its length
// within a strike; and the BURNS they leave, a scorch's soot laid over the picture and a fresh
// one's ember glowing in it, in one blend (the colour added, the picture under it kept by alpha).
//
// - A RIBBON is the segment's own length and a ramp of `ramp_m` past each end; the ramps of two
//   segments meeting at a joint cross-fade (each falls as the other rises), so a channel's glow is
//   even along its length with no bead at a joint and no notch on the outside of a bend.
// - THE CRINKLE: the channel drawn in a ribbon is not its middle line but a kinked one, three
//   octaves of a closed form; each pixel measures its distance to it (across, over the slope), so
//   the finest detail costs no segment.
// - A COLD PATH (a channel the beam has left, `cool`) is one thin thread, violet to a dull rose.
// - THE SHEATH's width is metric but held to a fiftieth of the screen's height at most, so the
//   beam's root beside the eye glows round the core instead of fogging the view.
// - THE CORE is a Gaussian `core_m` across, at least about a pixel and a half wide (its light
//   kept as it widens: a far beam is a fainter line, never a gap), whitened toward its middle so
//   a bright core burns white and holds its colour at the rim. THE SHEATH falls off over
//   `glow_m`, a Gaussian over an exponential tail.
// - Both are softened where the ribbon nears what is behind it (the depth, read), so a beam
//   landing on a wall sinks into it instead of being cut by it.
// - A BURN's mask comes from the atlas the game handed the pass; its soot darkens what is there
//   (alpha), its ember adds a glow from white-yellow through orange to a dull red as it cools,
//   brightest in the mark's heart and in its cracks (the mask's relief), and never brighter on the
//   screen than kEmberKeys times the white the eye is adapted to.
// All light in cd/m^2 at the frame's pre-exposure, as every emissive surface is; or KEYED (a
// look's `core_keys`, `glow_keys`): that many times the white the eye is adapted to (the frame's
// `exposure()` divided out), so the beam is as bright on the screen by day as at night.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/mirror.wgsl"
#include "render/wgsl/room_probe.wgsl"

struct BeamLookGpu {
  core : vec4f,                 // rgb; the core's luminance at this frame's level (cd/m^2)
         glow : vec4f,          // rgb; the sheath's
                shape : vec4f,  // core width, sheath width (m), the shimmer, the shot's seed (0..1)
                        more
      : vec4f,  // the joints' ramp (m), 0; the core's and the sheath's brightness as the eye sees
                // it (keys; 0: core.w and glow.w)
        fine
      : vec4f,  // the crinkle either way (m), the beam's length (m), the strike's number, 0
}

struct BeamParams {
  info : vec4f,  // beams, segments, burn vertices, the frame's time (s)
         more
      : vec4f,  // the near plane (m), a fresh ember's luminance (cd/m^2), wet paint's mirror, 0
        looks : array<BeamLookGpu, 8>,
}

struct BeamSeg {
  a : vec4f,          // camera-relative start; its width share
      b : vec4f,      // camera-relative end; its width share
          c : vec4f,  // its glow share, distance along the beam at each end, the beam's index
                      // and, past the point, how cold it has gone (0: struck now)
}

struct BurnVert {
  at : vec4f,       // camera-relative position; its fade on a turned triangle
       uv : vec4f,  // the atlas's uv; the soot's darkness; the ember's luminance (cd/m^2)
            more
      : vec4f,  // the relief's share of its darkness (0: by its cover alone); the world's up in uv;
                // a hot burn's glow when fresh, whites (0: a scorch's, by its luminance)
        lit
      : vec4f,  // the light on it, in whites (a lightmap's 1 a surface as painted); paint (1: its
                // own colour, already in the light, laid over at the soot's opacity: blood; its
                // uv.w then how far it has spread, and its more the surface's normal and gloss)
}

@group(1) @binding(0) var<uniform> bp : BeamParams;
@group(1) @binding(1) var<storage, read> segs : array<BeamSeg>;
@group(1) @binding(2) var<storage, read> burns : array<BurnVert>;
@group(1) @binding(3) var scene_depth : texture_depth_2d;
@group(1) @binding(4) var burn_atlas : texture_2d<f32>;
// The room round the eye (render/room_probe.hpp), or a 1-texel blank cube.
@group(1) @binding(5) var room_probe : texture_cube<f32>;

const kEmberKeys = 0.7;
// A ribbon is softened over this far before what is behind it, m.
const kBeamSoft = 0.12;

const kBeamCorners = array<vec2f, 6>(vec2f(-1.0, -1.0), vec2f(1.0, -1.0), vec2f(1.0, 1.0),
                                     vec2f(-1.0, -1.0), vec2f(1.0, 1.0), vec2f(-1.0, 1.0));

struct BeamOut {
  @builtin(position) position : vec4f,
                                @location(0) ribbon : vec3f
      ,  // m along the segment from its start, m across, the half width
                                                      @location(1) @interpolate(flat) seg
      : vec4f,                       // its length, the ramp, metres a pixel, its index
        @location(2) along_s : f32,  // distance along the beam, m
                          @location(3) @interpolate(flat) light
      : vec2f,  // the core's and the sheath's brightness
}

@vertex fn
beam_vs(@builtin(vertex_index) vid
        : u32, @builtin(instance_index) iid
        : u32) -> BeamOut {
  var out : BeamOut;
  if (f32(iid) >= bp.info.y) {
    out.position = vec4f(2.0, 2.0, 2.0, 1.0);
    return out;
  }
  let s = segs[iid];
  let look = bp.looks[u32(s.c.w)];
  let c = kBeamCorners[vid];
  let d = s.b.xyz - s.a.xyz;
  let len = max(length(d), 1e-4);
  let along = d / len;
  let end = c.x * 0.5 + 0.5;  // 0 at the start, 1 at the end
  let base = mix(s.a.xyz, s.b.xyz, end);
  let to_eye = -normalize(base);
  var across = cross(along, to_eye);
  let al = length(across);
  across =
      select(across / max(al, 1e-6), normalize(cross(vec3f(0.0, 1.0, 0.0), to_eye)), al < 1e-4);
  let width = mix(s.a.w, s.b.w, end);
  // Metres a pixel here: the ribbon is at least a few pixels wide.
  let clip0 = frame.view_proj * vec4f(base, 1.0);
  let clip1 = frame.view_proj * vec4f(base + across, 1.0);
  let px = length((clip1.xy / clip1.w - clip0.xy / clip0.w) * frame.size.xy * 0.5);
  let m_px = 1.0 / max(px, 1e-4);
  // The sheath at its width, but never wider on the screen than a fiftieth of its height (a
  // beam's root by the eye would otherwise fog the view) nor narrower than three pixels.
  // A cold path is a thread: no sheath. Either way room for the crinkle beside it.
  let cold = fract(s.c.w) > 0.0;
  let sheath = max(min(look.shape.y * 0.5 * width, 0.02 * frame.size.y * m_px), 3.0 * m_px);
  let hw = select(sheath, max(look.shape.x, 2.0 * m_px), cold);
  let at_s = mix(s.c.y, s.c.z, end);
  let room = hw + look.fine.x * width * width * max(beam_pin(at_s, look.fine.y), select(0.35, 0.0, at_s < 0.1));
  let ramp = min(look.more.x, 0.45 * len);
  let x = select(len + ramp, -ramp, c.x < 0.0);
  let corner = s.a.xyz + along * x + across * (c.y * room);
  out.position = frame.view_proj * vec4f(corner, 1.0);
  out.ribbon = vec3f(x, c.y * room, hw);
  out.seg = vec4f(len, ramp, m_px, f32(iid));
  out.along_s = mix(s.c.y, s.c.z, (x / len));
  // Each in cd/m^2 at the pre-exposure, or keyed: so many whites as the eye now sees white.
  let absolute = frame.world.y / kSunLux;
  let keyed = 1.0 / max(exposure(), 1e-20);
  let core_l = select(look.core.w * absolute, look.more.z * keyed, look.more.z > 0.0);
  let glow_l = select(look.glow.w * absolute, look.more.w * keyed, look.more.w > 0.0);
  out.light = vec2f(core_l, glow_l);
  return out;
}

fn beam_hash(x : f32) -> f32 {
  let p = fract(x * 0.1031);
  let q = p * (p + 33.33);
  return fract(2.0 * q * q);
}

// Smooth value noise along a line.
fn beam_noise(x : f32) -> f32 {
  let i = floor(x);
  let f = x - i;
  let u = f * f * (3.0 - 2.0 * f);
  return mix(beam_hash(i), beam_hash(i + 1.0), u);
}

// THE CRINKLE: how far the channel stands off its segment's line (-1..1) `s` metres along the
// beam, three octaves of kinks (straight between their corners, as a spark's steps are) down to a
// few centimetres, creeping within a strike and drawn anew by the next (`seed`).
// What it is and how fast it changes along the beam.
fn beam_kink(x : f32, rate : f32) -> vec2f {
  let i = floor(x);
  let a = beam_hash(i) * 2.0 - 1.0;
  let b = beam_hash(i + 1.0) * 2.0 - 1.0;
  return vec2f(mix(a, b, x - i), (b - a) * rate);
}
fn beam_crinkle(s : f32, seed : f32, t : f32) -> vec2f {
  return 0.55 * beam_kink(s * 3.1 + seed + t * 0.9, 3.1) +
         0.3 * beam_kink(s * 8.3 - seed - t * 2.3, 8.3) +
         0.15 * beam_kink(s * 21.0 + seed * 1.7 + t * 5.0, 21.0);
}
// How much of it there is: none at the gun and at the hit.
fn beam_pin(s : f32, length : f32) -> f32 {
  return min(1.0, min(s * 1.25, abs(length - s) * 3.0));
}

struct BeamFrag {
  @location(0) colour : vec4f,
                        @location(1) motion : vec4f,  // b only: the reactive mask
}

@fragment fn
beam_fs(in
        : BeamOut) -> BeamFrag {
  let s = segs[u32(in.seg.w)];
  let look = bp.looks[u32(s.c.w)];
  let len = in.seg.x;
  let ramp = max(in.seg.y, 1e-4);
  let x = in.ribbon.x;
  // The joints' cross-fade: up over the ramp round the start, down over the ramp round the end.
  let w_in = clamp(0.5 + x / (2.0 * ramp), 0.0, 1.0);
  let w_out = clamp(0.5 + (len - x) / (2.0 * ramp), 0.0, 1.0);
  let joint = min(w_in, w_out);
  let width = mix(s.a.w, s.b.w, clamp(x / len, 0.0, 1.0));
  let hw = in.ribbon.z;
  let t = bp.info.w;
  let cool = fract(s.c.w);
  // The strike this piece belongs to: the one before for a path gone cold.
  let seed = look.shape.w * 97.0 + (look.fine.z - ceil(cool)) * 17.3 + 40.0;
  // Its distance from the crinkled channel: across the ribbon, less where the channel stands, over
  // the slope it leans at, pinned at the gun and at the hit.
  let at_s = in.along_s;
  let pin = look.fine.x * width * width * beam_pin(at_s, look.fine.y);
  let kink = beam_crinkle(at_s, seed, t) * pin;
  let y = abs(in.ribbon.y - kink.x) / sqrt(1.0 + kink.y * kink.y);
  if (y > hw) {
    discard;
  }
  // The ripple along the beam inside a strike: two octaves running down it.
  let n = beam_noise(at_s * 5.0 - t * 37.0 + seed) * 0.65 +
          beam_noise(at_s * 13.0 + t * 61.0 + seed * 3.0) * 0.35;
  // The core: pinched and swollen along its length as a current's own field squeezes it; at least
  // a pixel and a half across, its light kept; and never wider on the screen than a two
  // hundred and fortieth of its height, its brightness kept, so the root by the eye reads as a line and not a
  // white blot.
  let core_hw = look.shape.x * 0.5 * width * (0.4 + 1.2 * n);
  let core_eff = clamp(core_hw, 0.75 * in.seg.z, max(0.0042 * frame.size.y, 0.75) * in.seg.z);
  let core_keep = min(core_hw / core_eff, 1.0);
  let cy = y / core_eff;
  let core = exp(-2.0 * cy * cy) * core_keep;
  let ripple = 1.0 + look.shape.z * (n - 0.5) * 1.6;
  let glow = s.c.x * joint * max(ripple, 0.0);
  let core_l = in.light.x;
  let glow_l = in.light.y;
  var c : vec3f;
  var seen : f32;
  if (cool > 0.0) {
    // A PATH IT LEFT: the air recombining, violet and then a dull rose, a thread as wide as the
    // core was and wider as it spreads.
    let ty = y / max(core_eff * (0.6 + 0.8 * cool), 1e-5);
    let thread = exp(-1.5 * ty * ty) * core_keep * (1.0 - cool) * (1.0 - cool);
    c = mix(vec3f(0.45, 0.3, 1.0), vec3f(0.9, 0.25, 0.35), cool) * (thread * 0.03 * core_l);
    seen = thread;
  } else {
    let gy = y / max(hw, 1e-5);
    let sheath = (exp(-5.0 * gy * gy) + 0.3 * exp(-3.5 * gy)) * max(1.0 - gy * gy, 0.0);
    // The core whitened as it brightens.
    let core_rgb = mix(look.core.rgb, vec3f(1.0), smoothstep(0.25, 0.9, core));
    c = core_rgb * (core * core_l) + look.glow.rgb * (sheath * glow_l);
    seen = core + sheath;
  }
  c *= glow;
  // Softened where it nears what is behind it.
  let d = textureLoad(scene_depth, vec2i(in.position.xy), 0);
  let behind = bp.more.x / max(d, 1e-7);
  let here = bp.more.x / max(in.position.z, 1e-7);
  // A finger past the hit runs a hair off its wall: not softened, or there would be nothing of it.
  let soft = clamp((behind - here) / select(kBeamSoft, 0.004, at_s > look.fine.y), 0.0, 1.0);
  c *= soft;
  var out : BeamFrag;
  // A half float's ceiling: past it the target holds infinity and the tone curve makes it black.
  out.colour = vec4f(min(c, vec3f(60000.0)), 0.0);
  out.motion = vec4f(0.0, 0.0, clamp(seen * glow * soft, 0.0, 1.0), 0.0);
  return out;
}

struct BurnOut {
  @builtin(position) position : vec4f,
                                @location(0) uv : vec2f,
                                                  @location(1) look
      : vec4f,                    // the fade, the soot, the ember, the relief's share
        @location(2) up : vec2f,  // the world's up across the mark (its uv's units)
                          @location(3) lit : vec3f,  // the light on it, whites
                                             @location(4) @interpolate(flat) keys
      : f32,  // a hot burn's glow when fresh, whites; 0 a scorch's
        @location(5) @interpolate(flat) paint : f32,  // 1: paint (blood), its colour in `lit`
                                                @location(6) rel : vec3f
      ,  // camera-relative, m (paint's mirror)
}

@vertex fn
burn_vs(@builtin(vertex_index) vid
        : u32) -> BurnOut {
  var out : BurnOut;
  if (f32(vid) >= bp.info.z) {
    out.position = vec4f(2.0, 2.0, 2.0, 1.0);
    return out;
  }
  let v = burns[vid];
  out.position = frame.view_proj * vec4f(v.at.xyz, 1.0);
  out.uv = v.uv.xy;
  out.look = vec4f(v.at.w, v.uv.z, v.uv.w, v.more.x);
  out.up = v.more.yz;
  out.keys = v.more.w;
  out.lit = v.lit.rgb;
  out.paint = v.lit.w;
  out.rel = v.at.xyz;
  return out;
}

// A cooling ember's colour by its heat (1 fresh, 0 cold): yellow-white, orange, a dull red.
fn burn_ember(heat : f32) -> vec3f {
  let red = vec3f(0.55, 0.04, 0.0);
  let orange = vec3f(1.0, 0.32, 0.03);
  let white = vec3f(1.0, 0.78, 0.45);
  return select(mix(orange, white, (heat - 0.55) / 0.45), mix(red, orange, heat / 0.55),
                heat < 0.55);
}

// PAINT (blood): where it has spread to (the look's spread against the mask's arrival in blue), its
// own colour in the light it lies in, darker at its rim (the mask's relief over the middle); on a
// floor, the room mirrored in it by its gloss (the scene kept a frame, `paint_mirror`),
// by Fresnel (kPaintSheen head on, all of it at a graze) and the pass's strength (`bp.more.z`): a
// wet pool shows the room and the lights in it, a dried one none. Its vertex's look.w and up carry
// the surface's normal, its keys the gloss (paint has no relief, up nor glow of its own).
const kPaintFloorUp = 0.7;
// THE PAINT'S MARCH: what the last frame drew along the reflected ray `r` from `rel` (rgb, and
// in a the share it counts for; 0 where it meets nothing it may take). A pool lies under the feet
// of whoever stands in it, so the march starts in centimetre steps that lengthen with the square
// of the way out to kPaintReach, and takes a hit only where the ray passes behind what was drawn
// by less than kPaintThick: the shared helper's coarse first step (a fifth of a metre) passed over
// the boots standing in it and took the wall between the legs, so a pool showed streaks of the
// wall where the boots should stand.
const kPaintReach = 30.0;
const kPaintSteps = 48;
// What was drawn is taken this deep, the share fading from kPaintSure on: a ray just behind a
// boot standing in the pool mirrors the boot (its back, which the picture lacks, as its front), and
// a ray far behind a nearer thing (the wall seen past the legs) mirrors nothing there, rather than
// stretching the legs down the pool.
const kPaintSure = 0.08;
const kPaintThick = 0.3;
fn paint_mirror(rel : vec3f, r : vec3f) -> vec4f {
  let dims = vec2f(textureDimensions(mirror_last));
  if (dims.x < 2.0) {
    return vec4f(0.0);
  }
  var last = 0.01;
  for (var i = 1; i <= kPaintSteps; i++) {
    let f = f32(i) / f32(kPaintSteps);
    let s = max(kPaintReach * f * f, last + 0.01);
    let m = mirror_at(rel + r * s);
    if (m.w == 0.0 || any(m.xy < vec2f(0.0)) || any(m.xy > vec2f(1.0))) {
      return vec4f(0.0);
    }
    let seen = textureLoad(mirror_last, vec2i(m.xy * dims), 0).a;
    if (seen > 0.0 && m.z > seen) {
      let behind = m.z - seen;
      if (behind > max(kPaintThick, 1.5 * (s - last))) {
        return vec4f(0.0);  // behind something nearer: hidden, not mirrored
      }
      var a = last;
      var b = s;
      for (var h = 0; h < 6; h++) {
        let mid = 0.5 * (a + b);
        let mh = mirror_at(rel + r * mid);
        let sh =
            textureLoad(mirror_last, vec2i(clamp(mh.xy, vec2f(0.0), vec2f(0.9999)) * dims), 0).a;
        if (sh > 0.0 && mh.z > sh) {
          b = mid;
        } else {
          a = mid;
        }
      }
      let uv = clamp(mirror_at(rel + r * b).xy, vec2f(0.0), vec2f(1.0));
      let c = textureSampleLevel(mirror_last, linear_clamp, uv, 0.0).rgb;
      let edge = min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y));
      let share = smoothstep(0.0, 0.08, edge) * (1.0 - smoothstep(0.6, 1.0, b / kPaintReach)) *
                  (1.0 - smoothstep(kPaintSure, kPaintThick, behind - (s - last)));
      return vec4f(c, share);
    }
    last = s;
  }
  return vec4f(0.0);
}
// A wet pool's mirror head on: more than a still liquid's 2 %, the sheen of its film and its rim
// catching the room, so a pool seen from where a player stands reads as wet.
const kPaintSheen = 0.25;
// The room's light a pool shows where its mirror has nothing to show: a share of its light's
// brightest channel, grey (the pool's own colour taken out).
const kPaintRoom = 0.45;
fn paint_fs(in : BurnOut, m : vec4f, cover_in : f32) -> vec4f {
  let spread = in.look.z;
  let reached = smoothstep(m.b, m.b + 0.04, spread * 1.04);
  let a = in.look.y * cover_in * reached;
  if (a <= 0.002) {
    discard;
  }
  let rim = clamp(m.g * 2.0 - 1.0, 0.0, 1.0);
  var col = in.lit * (1.0 - 0.45 * rim) * white_luminance();
  let n = vec3f(in.look.w, in.up.x, in.up.y);
  let gloss = in.keys;
  if (bp.more.z > 0.0 && gloss > 0.01 && n.y > kPaintFloorUp) {
    let eye_dir = normalize(in.rel);
    let r = reflect(eye_dir, n);
    let seen = paint_mirror(in.rel, r);
    let cos_i = clamp(dot(n, -eye_dir), 0.0, 1.0);
    let fresnel = kPaintSheen + (1.0 - kPaintSheen) * pow(1.0 - cos_i, 5.0);
    // Where the march found nothing it may take (the ray off the kept picture, as it is above a
    // floor looked down on; the sky; hidden), the film still shines: the room's light it lies in,
    // its own colour taken out, so the pool keeps one sheen as the view turns rather than losing
    // its mirror whenever the ray leaves the screen.
    // Where the room round the eye is drawn (r_reflections_probe), the ray is marched on through it
    // and what it meets there stands in for the flat sheen.
    var room = vec3f(max(max(in.lit.r, in.lit.g), in.lit.b)) * kPaintRoom * white_luminance();
    if (seen.a < 0.999) {
      let cube = probe_along(room_probe, linear_clamp, in.rel, r, kPaintReach);
      room = mix(room, cube.rgb, cube.a);
    }
    let mirrored = mix(room, seen.rgb, seen.a);
    let k = clamp(bp.more.z * gloss * fresnel, 0.0, 1.0);
    col = mix(col, mirrored, k);
  }
  return vec4f(min(col * a, vec3f(60000.0)), 1.0 - a);
}

@fragment fn burn_fs(in : BurnOut) -> @location(0) vec4f {
  let m = textureSampleLevel(burn_atlas, linear_clamp, in.uv, 0.0);
  let cover = m.a * in.look.x;
  if (cover <= 0.002) {
    discard;
  }
  // The ember: its heat its luminance over a fresh one's, hottest in the heart and the cracks.
  let heart = cover * cover;
  let crack = 0.6 + 0.8 * clamp(1.0 - m.g, 0.0, 1.0);
  let ember = in.look.z * heart * crack;
  let heat = clamp(in.look.z / max(bp.more.y, 1e-3), 0.0, 1.0);
  // Never brighter on the screen than kEmberKeys whites: by day an ember is as hot as it is, but
  // in a dark room at night the eye, opened to the dark, would see it swell into a blinding ball.
  var ember_l = min(ember * frame.world.y / kSunLux, kEmberKeys / max(exposure(), 1e-20));
  if (in.keys >
      0.0) {  // a hot burn KEYED: its heat times `keys` whites, as bright by day as at night
    ember_l = in.keys * ember / max(bp.more.y, 1e-3) / max(exposure(), 1e-20);
  }
  if (in.paint > 0.0) {  // PAINT (blood): its colour in the wall's light over what is there
    return paint_fs(in, m, cover);
  }
  let glow = burn_ember(heat) * ember_l;
  if (in.look.w <= 0.0) {  // a scorch: its soot by its cover
    return vec4f(min(glow, vec3f(60000.0)), 1.0 - in.look.y * cover);
  }
  // A HOLE, by its mask's relief as a height (-1 the hole's wall .. +1 its raised rim): darkest in
  // its heart, through the crater's wall; the rim and the round's dust lit from above, its upper
  // side catching the light and its lower side in shadow (the relief's slope along the world's
  // up); the bare metal of the rim a little of its own pale grey in the light it stands in. The
  // wall's own picture stays under all of it, so no part is one flat colour.
  let relief = m.g * 2.0 - 1.0;
  let crater = clamp((0.45 - relief) / 1.45, 0.0, 1.0);
  let dims = vec2f(textureDimensions(burn_atlas));
  let up = in.up / max(length(in.up), 1e-4) * (1.5 / dims);
  let above = textureSampleLevel(burn_atlas, linear_clamp, in.uv + up, 0.0).g;
  let below = textureSampleLevel(burn_atlas, linear_clamp, in.uv - up, 0.0).g;
  let facing = clamp((below - above) * 6.0, -1.0, 1.0);  // +1 turned to the light from above
  let rim = clamp(relief, 0.0, 1.0) * cover;
  var keep = 1.0 - in.look.y * cover * (0.12 + 0.88 * pow(crater, 1.3));
  // The rim: a ring of bare, paler metal all round, brighter still where it faces the light.
  keep *= 1.0 + (1.1 * rim + 0.8 * facing * cover) * (1.0 - crater * 0.8);
  let bare = vec3f(0.62, 0.6, 0.57) * (rim * (0.6 + 0.4 * max(facing, 0.0))) * 0.22 * in.lit *
             white_luminance();
  // A warm dark down the hole, the depth's own.
  let deep = vec3f(0.035, 0.026, 0.02) * pow(crater, 3.0) * cover * in.lit * white_luminance();
  return vec4f(min(glow + bare + deep, vec3f(60000.0)), max(keep, 0.0));
}
