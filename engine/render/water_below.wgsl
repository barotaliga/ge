// THE WATER'S SURFACE FROM BELOW ("water.below", render/water.hpp; docs/water.md § Drawn):
// `fs_below` over the shared half (render/wgsl/water_surface.wgsl): the same surface seen from
// under it, the view refracted out through the surface within Snell's window, the world above read
// along the bent ray (the game's view up, else marched in screen space, else the sky's model),
// total internal reflection past it mirroring the water below (the mirror under the surface, else
// marched), weighed by the exact Fresnel terms for light leaving water; what the reflection finds
// is fogged over its own way through the water, and the share it lacks (nothing to mirror, the
// water's own light) goes out beside it for the view under water to fill with its veil.
//
// THE RIM: the Fresnel terms are taken per colour (blue bends most, so its window is the narrowest
// and the rim is fringed) and averaged over the normals the pixel cannot resolve (the slope
// variance its waves lose to the footprint), so a far or choppy rim fades into the mirror over a
// few degrees as it does on real water, while a near calm one stays sharp; the waves the pixel
// does resolve (the chop, the wakes) break it up. The light through the window is n^2 times the
// air's radiance: the whole hemisphere is gathered into its cone.
#include "render/wgsl/water_surface.wgsl"

// The view up's reach: the tangent, sine and cosine of 72 degrees off straight up, inside the 75
// degrees its square reaches along its sides (bsp/app/bsp_views.hpp's kUpFov).
const kUpRim = 3.0776835;
const kUpRimSin = 0.9510565;
const kUpRimCos = 0.3090170;

const kUpNear = 0.05;  // m: the view up's near plane (render/water.hpp's kWaterUpNear)

struct UpSeen {
  light: vec4f,
  far: f32,  // m from the view up's eye to what it sees there
}

// THE WORLD OVER THE WINDOW ALONG ONE BENT RAY: from `start` (m, relative to the level straight
// over the eye: where the ray leaves the surface) along `dir` (up, unit), marched against the view
// up's depth in steps that grow by two fifths, to the first point the ray passes behind what the
// view up sees there (within half as far again: a beam it passes under is not a wall; the first
// steps of a ray leaving the surface off to the side lie under the view's edge and are passed),
// halved down onto it, and the view up's light read there; alpha 0 where it reaches the sky. So a
// wall or a ceiling over the water is seen where it lies along the ray, not as if every ray left
// the surface straight over the eye: the deeper the eye, the further apart the rays leave the
// surface and the farther and smaller the world over it looks; rising, it comes closer as it
// should.
fn up_along(start: vec3f, dir: vec3f) -> UpSeen {
  let dims = vec2i(textureDimensions(up_depth));
  var lo = 0.0;
  var hi = -1.0;
  var s = 0.1;
  var held = false;  // the ray has come into the view up's square
  for (var i = 0; i < 26; i++) {
    let c = body.up_view_proj * vec4f(start + dir * s, 1.0);
    if (c.w > 1e-4) {
      let st = vec2f(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5);
      // Near the surface a ray leaving it off to the side is too low for the view up to hold
      // (it reaches 75 degrees off straight up): on until it comes in, and stop once it goes out.
      if (any(st < vec2f(0.0)) || any(st > vec2f(1.0))) {
        if (held) {
          break;
        }
        lo = s;
        s *= 1.4;
        continue;
      }
      held = true;
      let d = textureLoad(up_depth, clamp(vec2i(st * vec2f(dims)), vec2i(0), dims - 1), 0);
      let seen = kUpNear / max(d, 1e-9);  // m over the level of what the view up sees there
      if (d > 0.0 && c.w >= seen && c.w < 1.5 * seen + 0.25) {
        hi = s;
        break;
      }
    }
    lo = s;
    s *= 1.4;
  }
  var reach = lo;
  if (hi > 0.0) {
    for (var i = 0; i < 6; i++) {
      let mid = 0.5 * (lo + hi);
      let c = body.up_view_proj * vec4f(start + dir * mid, 1.0);
      let st = clamp(vec2f(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5), vec2f(0.0), vec2f(1.0));
      let d = textureLoad(up_depth, clamp(vec2i(st * vec2f(dims)), vec2i(0), dims - 1), 0);
      if (d > 0.0 && c.w >= kUpNear / d) {
        hi = mid;
      } else {
        lo = mid;
      }
    }
    reach = hi;
  }
  let met = start + dir * max(reach, 0.1);
  let c = body.up_view_proj * vec4f(met, 1.0);
  let st = clamp(vec2f(c.x / c.w * 0.5 + 0.5, 0.5 - c.y / c.w * 0.5), vec2f(0.0), vec2f(1.0));
  // As far as what is seen there stands, not as the ray went: one that passed behind it and met
  // nothing ends far out, and a room's wall read for it would drown in that way's fog.
  let d = textureLoad(up_depth, clamp(vec2i(st * vec2f(dims)), vec2i(0), dims - 1), 0);
  return UpSeen(textureSampleLevel(up_view, linear_clamp, st, 0.0),
                kUpNear / max(d, 1e-6) * length(met) / max(c.w, 1e-4));
}

const kFlush = 0.01;  // m over the level still flush with it: what the depth's rounding may move it

struct BelowOut {
  @location(0) colour: vec4f,  // the surface's light, its distance from the eye (m)
  @location(1) veil: vec4f,    // the share of it the water's own light fills
}

@fragment
fn fs_below(in: VertexOut) -> BelowOut {
  let px = dpdx(in.xz);
  let py = dpdy(in.xz);
  if (any(in.xz < body.box.xy) || any(in.xz > body.box.zw)) {
    discard;
    return BelowOut();
  }
  let cells = vec2f(textureDimensions(shore));
  let on_box = (in.xz - body.box.xy) / max(body.box.zw - body.box.xy, vec2f(1e-3));
  if (textureLoad(shore, vec2i(clamp(on_box * cells, vec2f(0.0), cells - 1.0)), 0).r < 0.5) {
    discard;
    return BelowOut();
  }
  let t = frame.time.x;
  let sl = surface_slope(in.xz, t, px, py);
  let n = normalize(vec3f(-sl.x, 1.0, -sl.y));  // up, out of the water
  let dist = length(in.rel);
  let d = in.rel / dist;  // the eye's ray, up toward the surface
  let uv = in.position.xy * frame.size.zw;
  // A CEILING FLUSH WITH THE LEVEL: the waves lift the surface to either side of it, and the depth
  // test alone would show torn patches of the one through the other. What stands no higher than
  // the level at rest is under the water, however a trough dips.
  let behind = scene_rel(vec2i(in.position.xy), uv);
  if (behind.w > 0.5 && behind.y + frame.eye.y < body.info.x + kFlush + 0.0005 * dist) {
    discard;
    return BelowOut();
  }
  let cos_i = clamp(dot(d, n), 0.0, 1.0);
  // Half the slope variance lost to the footprint tilts the normal in the plane of incidence.
  // With no window (WaterQuality::window off) the surface mirrors the water below at every angle.
  let shut = body.c.w > 0.5;
  let refl3 = select(fresnel_exit_rough(cos_i, sqrt(0.5 * sl.z)), vec3f(1.0), shut);
  let refl = refl3.g;
  let room = white_luminance() * room_at(in.xz, body.emission.w);
  let open = body.rough.w;

  // OUT THROUGH THE WINDOW: the ray bent away from the normal by Snell's law; past the critical
  // angle (where only the rough rim's tilted normals let light through) the ray out grazes the
  // surface along the eye's bearing.
  var above = vec3f(0.0);
  if (refl3.r < 1.0) {
    var tr = refract(d, -n, kWaterEta.g);
    if (dot(tr, tr) < 1e-6) {
      tr = normalize(d - n * dot(d, n) + n * 0.02);
    }
    let heaven = clouded_sky(normalize(vec3f(tr.x, max(tr.y, 0.01), tr.z)));
    // The game's pictures and the march stand in for one another by the pictures' share, which moves
    // only while they come or go (render/water_views.hpp).
    if (body.view.y < 1.0) {
      var hit = 0.0;
      let m = march_scene(in.rel, tr, max(0.02 * dist, 0.25), &hit);
      // Nearly level and found on no screen: the walls round the water, as a glance finds them
      // under a roof, else lit as the room is.
      var walls = room * kRoomAlbedo;
      if (m.a < 0.99 && open < 0.5) {
        let met = glance_scene(in.rel, tr);
        walls = mix(walls, met.rgb, met.a);
      }
      let sky = mix(room * kRoomAlbedo, heaven, open);
      let low = mix(walls, sky, open * smoothstep(0.05, 0.3, tr.y));
      above = mix(low, m.rgb, m.a);
    }
    if (body.view.y > 0.0) {
      // The game's view up, its camera on the surface straight over the eye: what the bent ray
      // meets, by the view's depth (`up_along`). A ray bent out nearer level than the view reaches
      // is read at its rim along the same bearing (the walls at the waterline are much like those
      // just over them), so the window's last ring is never a hole. Where the view up shows a sky
      // face the sky itself is there, however roofed the pool as a whole.
      var up_ray = tr;
      let across = length(tr.xz);
      if (across > kUpRim * max(tr.y, 0.0) && across > 1e-5) {
        up_ray = vec3f(tr.x / across * kUpRimSin, kUpRimCos, tr.z / across * kUpRimSin);
      }
      let world = up_along(in.rel + vec3f(0.0, frame.eye.y - body.info.x, 0.0), up_ray);
      let u = relit_fog(world.light, world.far, uv, dist);
      above = mix(above, mix(heaven, u.rgb, u.a), body.view.y);
    }
  }

  // BACK DOWN: what the surface mirrors of the water below, fogged over its way through it: the
  // game's mirror, else the screen where the water may mirror it (WaterQuality::screen), else the
  // water's own light.
  var below = vec3f(0.0);
  var veil = refl;
  let r = reflect(d, -n);
  let mirror = select(0.0, body.sun.w, body.view.x > 1.5);
  let c = body.c.rgb * select(1.0, kShutFog, shut);
  if (mirror < 1.0 && body.deep.w < 0.5) {
    var hit = 0.0;
    let m = march_scene(in.rel, r, max(0.02 * dist, 0.25), &hit);
    if (m.a > 0.0) {
      let through = exp(-c * hit);
      below = m.rgb * m.a * through;
      veil = refl * (1.0 - m.a * dot(through, vec3f(0.2126, 0.7152, 0.0722)));
    }
  }
  if (mirror > 0.0) {
    var leg = 0.0;
    let m = mirror_along(in.rel, normalize(vec3f(r.x, min(r.y, -0.01), r.z)), uv, dist, &leg);
    // With no window the edge row's map stands in for an image that falls off the picture.
    let found = select(max(m.a, 0.0), 1.0, shut && m.a == -1.0);
    let through = exp(-c * leg);
    below = mix(below, m.rgb * found * through, mirror);
    veil = mix(veil, refl * (1.0 - found * dot(through, vec3f(0.2126, 0.7152, 0.0722))), mirror);
  }
  if (shut) {
    below += shut_light(in.xz, d, px, py, room) * (0.5 + 0.5 * veil);
  }
  var out: BelowOut;
  out.colour = vec4f(above * (1.0 - refl3) * (kWaterEta.g * kWaterEta.g) + below * refl3, dist);
  out.veil = vec4f(veil, 0.0, 0.0, 0.0);
  return out;
}
