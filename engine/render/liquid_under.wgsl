// THE VIEW FROM UNDER A BODY (render/liquid.hpp § Seen from below): one triangle over the screen
// when the eye is under a lava's level, drawn after the surfaces (a slime's is slime_under.wgsl). It is
// opaque, its melt's glow all round, cooler streaks rising through it; with a game's reach a thick
// light-red glowing goo the eye sees a few metres into, under a ceiling of opaque melt.
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/liquid_body.wgsl"

struct UnderOut {
  @builtin(position) position: vec4f,
}

@vertex
fn vs_under(@builtin(vertex_index) vid: u32) -> UnderOut {
  let p = vec2f(f32((vid << 1u) & 2u), f32(vid & 2u));
  var out: UnderOut;
  out.position = vec4f(p * 2.0 - 1.0, 0.0, 1.0);
  return out;
}

fn luma(c: vec3f) -> f32 {
  return dot(c, vec3f(0.2126, 0.7152, 0.0722));
}

// The camera-relative direction through the screen's point `uv`.
fn ray_at(uv: vec2f) -> vec3f {
  let ndc = vec2f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
  let p = frame.inv_view_proj * vec4f(ndc, 0.5, 1.0);
  return normalize(p.xyz / p.w);
}

// The scene copy where the camera-relative point `rel` lands on the screen (none off it).
fn scene_toward(rel: vec3f) -> vec4f {
  let clip = frame.view_proj * vec4f(rel, 1.0);
  if (clip.w <= 1e-4) {
    return vec4f(0.0);
  }
  let uv = vec2f(clip.x / clip.w * 0.5 + 0.5, 0.5 - clip.y / clip.w * 0.5);
  if (any(uv < vec2f(0.0)) || any(uv >= vec2f(1.0))) {
    return vec4f(0.0);
  }
  let edge = min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y));
  return vec4f(textureLoad(scene_colour, vec2i(uv * frame.size.xy), 0).rgb,
               smoothstep(0.0, 0.08, edge));
}

// The melt's luminance against a white face's, all round the eye.
const kUnderKey = 0.6;
// A game's goo: its colour at a luminance of 1 (a light red), each band's attenuation times the
// reach (red carries farthest: at the reach 55 % of the red is left, 37 % of the green), what is
// in it lit by its glow (1 + kGooLift times its tint). Its surface from below is the opaque melt.
const kGooTint = vec3f(1.0, 0.32, 0.22) / 0.4573;
const kGooBands = vec3f(0.6, 1.0, 1.2);
const kGooLift = 2.0;

@fragment
fn fs_under(in: UnderOut) -> FragmentOut {
  let t = frame.time.x;
  let uv0 = in.position.xy * frame.size.zw;
  var out: FragmentOut;
  out.motion = vec4f(0.0);
  let depth = max(body.info.x - frame.eye.y, 0.0);
  if (body.info.y < 0.5) {
    // LAVA: opaque, the melt's glow all round, cooler streaks rising through it, the eye keyed to
    // the melt below its white, so the tone curve's shoulder leaves it orange.
    let dir = ray_at(uv0);
    let q = vec2f(atan2(dir.x, dir.z) * 2.0, dir.y * 3.0);
    let swirl = fbm(q * 1.5 + vec2f(0.0, -t * 0.35));
    let streak = fbm(q * vec2f(2.5, 5.0) + vec2f(2.0 * swirl, -t * 0.8));
    let cool = smoothstep(0.35, 0.8, streak) * 180.0 + (1.0 - swirl) * 50.0;
    let core = body.lava0.x;
    let key = white_luminance() * kUnderKey / max(luma(glow_at(core)), 1e-6);
    let melt = glow_at(core - cool) * key;
    if (body.fx.w <= 0.0) {
      // What touches the eye shows through the first few centimetres of melt.
      let d = behind_distance(vec2i(in.position.xy), uv0);
      let through = exp(-d * 120.0);
      out.colour = vec4f(mix(melt, textureLoad(scene_colour, vec2i(in.position.xy), 0).rgb,
                             through), 1.0);
      return out;
    }
    // A GAME'S GOO (a reach set): a thick light-red glowing goo the eye sees a few metres into,
    // the scene through it reddened (red carries farthest), its glow the melt's, lightened.
    let uv = uv0 + 0.006 * vec2f(sin(t * 0.6 + uv0.y * 7.0), cos(t * 0.5 + uv0.x * 5.0));
    let pixel = vec2i(clamp(uv, vec2f(0.0), vec2f(0.9999)) * frame.size.xy);
    let gdir = ray_at(uv);
    let ts = select(1e9, depth / max(gdir.y, 1e-5), gdir.y > 1e-5);
    let path = min(behind_distance(pixel, uv), ts);
    // The goo's glow: the melt's key, lightened by its swirl, the cooler streaks only a shade.
    let shade = 0.8 + 0.25 * swirl - 0.15 * smoothstep(0.35, 0.8, streak);
    let goo = white_luminance() * kUnderKey * kGooTint * shade;
    let through = exp(-path * kGooBands / body.fx.w);
    // What is in the goo is lit by it: its walls reddened and brighter than the room leaves them.
    var beyond = textureLoad(scene_colour, pixel, 0).rgb * (1.0 + kGooLift * kGooTint);
    if (ts < 1e8 && path >= ts) {
      // The surface from below is the melt itself: opaque, churning, hell overhead.
      let q2 = vec2f(atan2(gdir.x, gdir.z) * 2.0, gdir.y * 3.0);
      let swirl2 = fbm(q2 * 1.5 + vec2f(0.0, -t * 0.35));
      let streak2 = fbm(q2 * vec2f(2.5, 5.0) + vec2f(2.0 * swirl2, -t * 0.8));
      let cool2 = smoothstep(0.35, 0.8, streak2) * 180.0 + (1.0 - swirl2) * 50.0;
      beyond = glow_at(core - cool2) * key;
    }
    out.colour = vec4f(beyond * through + goo * (1.0 - through), 1.0);
    return out;
  }
  out.colour = textureLoad(scene_colour, vec2i(in.position.xy), 0);
  return out;
}
