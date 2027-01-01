// THE WATER'S LIGHT (render/water.hpp, render/water_stream.hpp): what a pixel of water shows,
// shared by the still bodies' surface and the moving water's (rivers, flow regions, curtains).
// The including shader binds `scene_colour` (the opaque frame's colour) and `scene_depth` (its
// depth, R32F) before including this, beside render/wgsl/frame.wgsl.
//
// Fresnel (Schlick at n = 1.333) between what the surface mirrors along the normal (the opaque
// scene marched in screen space through the depth copy, else the sky's own model) and the water
// seen into: the scene behind bent by the normal and dimmed over the view's path and the light's
// way down to the bed, over the light the water itself sends back; the sun's glitter (Beckmann
// over the slopes the pixel cannot resolve) and each lamp's; a body's glow; and foam, a white lit
// face over it all by its share.

#include "render/wgsl/clouded_sky.wgsl"

// The room round a roofed pool as SEEN (its walls, where nothing better is mirrored): its light
// on a face of a wall's albedo, not on a white one.
const kRoomAlbedo = 0.3;

// A body's optics, three bands (water/optics.hpp).
struct Optics {
  c: vec3f,         // beam attenuation, 1/m
  kd: vec3f,        // the daylight's diffuse attenuation, 1/m
  deep: vec3f,      // deep water's colour, pi Rrs
  emission: vec3f,  // its own glow
}

// Whether the water may mirror the finished screen (render/water.hpp's WaterQuality::screen), set by
// the fragment stage before it shades: off, `reflected_scene` and `glance_room` find nothing there,
// so what moves through the room is in no reflection. What is seen THROUGH the water is unchanged.
var<private> screen_mirrors: bool = true;

// The scene behind the surface at a pixel: its camera-relative position (infinitely far where
// nothing opaque was drawn: the sky).
fn scene_rel(pixel: vec2i, uv: vec2f) -> vec4f {
  let z = textureLoad(scene_depth, pixel, 0).r;
  if (z <= 0.0) {
    return vec4f(view_ray(frame, uv) * 1e6, 0.0);
  }
  let ndc = vec2f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
  let p = frame.inv_view_proj * vec4f(ndc, z, 1.0);
  return vec4f(p.xyz / p.w, 1.0);
}

// The opaque scene along the reflected ray `r` from the surface at `rel` (camera-relative): the
// march below, for a ray going up (one going down meets the water itself).
fn reflected_scene(rel: vec3f, r: vec3f, first: f32) -> vec4f {
  if (r.y <= 0.0 || !screen_mirrors) {
    return vec4f(0.0);
  }
  var hit = 0.0;
  return march_scene(rel, r, first, &hit);
}

// The opaque scene along any ray `r` from `rel` (camera-relative), by marching it in steps
// growing from `first` m across the depth copy: the colour where the ray first passes behind a
// surface, the crossing found by halving and kept where it lies on that surface (a ray passing
// behind a trunk goes on), and its weight (faded at the screen's top and bottom and the march's
// end; 0 where it leaves them or reaches only the sky, which the caller draws from the sky's own
// model); `hit` the way along the ray to the crossing, m.
fn march_scene(rel: vec3f, r: vec3f, first: f32, hit: ptr<function, f32>) -> vec4f {
  let size = vec2i(frame.size.xy);
  // A point's place on the screen is a line in its way along the ray.
  let c0 = frame.view_proj * vec4f(rel, 1.0);
  let cr = frame.view_proj * vec4f(r, 0.0);
  var step = first;
  var prev = 0.0;
  for (var i = 0; i < 48; i++) {
    let p = prev + step;
    let c = c0 + cr * p;
    if (c.w <= 0.0) {
      break;
    }
    let ndc = c.xyz / c.w;
    // Off the top or the bottom the march ends; off a side it goes on along the edge's column
    // (what lies just past the edge is most like the edge: no hole where the view is narrow).
    let uv = vec2f(clamp(ndc.x * 0.5 + 0.5, 0.0, 1.0), 0.5 - ndc.y * 0.5);
    if (uv.y < 0.0 || uv.y > 1.0) {
      break;
    }
    let pixel = clamp(vec2i(uv * frame.size.xy), vec2i(0), size - vec2i(1));
    let z = textureLoad(scene_depth, pixel, 0).r;
    if (z > ndc.z) {
      // Halve between the last point in front and this one behind, to where it crossed.
      var a = prev;
      var b = p;
      for (var k = 0; k < 6; k++) {
        let m = 0.5 * (a + b);
        let cm = c0 + cr * m;
        let um = clamp(vec2f(cm.x / cm.w * 0.5 + 0.5, 0.5 - cm.y / cm.w * 0.5), vec2f(0.0),
                       vec2f(1.0));
        let pm = clamp(vec2i(um * frame.size.xy), vec2i(0), size - vec2i(1));
        if (textureLoad(scene_depth, pm, 0).r > cm.z / cm.w) {
          b = m;
        } else {
          a = m;
        }
      }
      let cb = c0 + cr * b;
      let ub = clamp(vec2f(cb.x / cb.w * 0.5 + 0.5, 0.5 - cb.y / cb.w * 0.5), vec2f(0.0),
                     vec2f(1.0));
      let pb = clamp(vec2i(ub * frame.size.xy), vec2i(0), size - vec2i(1));
      // A hit where the crossing lies on the surface; else the ray passed behind something
      // thinner than the march saw (a trunk), and goes on.
      let far = length(rel + r * b);
      let gap = far - length(scene_rel(pb, ub).xyz);
      if (gap < max(0.04 * far, 0.5)) {
        let edge = min(ub.y, 1.0 - ub.y);
        let w = smoothstep(0.0, 0.06, edge) * (1.0 - smoothstep(36.0, 48.0, f32(i)));
        *hit = b;
        return vec4f(textureSampleLevel(scene_colour, linear_clamp, ub, 0.0).rgb, w);
      }
    }
    prev = p;
    step *= 1.15;
  }
  return vec4f(0.0);
}

// THE SAME FOR LITTLE (render/water.hpp's WaterQuality::reflect off): six long strides over the
// depth copy, the first thing the ray passes behind taken as what it meets. A ray that leaves the
// screen, or ends short, takes the last thing it stood in front of, which is most like what lies
// just past the edge: a still pool shows its room's walls and dark corners, never one flat tone.
// The weight is 0 only where that is the sky.
fn glance_scene(rel: vec3f, r: vec3f) -> vec4f {
  let size = vec2i(frame.size.xy);
  let c0 = frame.view_proj * vec4f(rel, 1.0);
  let cr = frame.view_proj * vec4f(r, 0.0);
  var step = max(0.04 * length(rel), 0.4);
  var p = 0.0;
  var at = vec2f(-1.0);
  for (var i = 0; i < 6; i++) {
    p += step;
    let c = c0 + cr * p;
    if (c.w <= 0.0) {
      break;
    }
    let uv = vec2f(clamp(0.5 + 0.5 * c.x / c.w, 0.0, 1.0), 0.5 - 0.5 * c.y / c.w);
    at = vec2f(uv.x, clamp(uv.y, 0.002, 0.998));
    if (uv.y < 0.0 || uv.y > 1.0) {
      break;
    }
    if (textureLoad(scene_depth, clamp(vec2i(uv * frame.size.xy), vec2i(0), size - 1), 0).r >
        c.z / c.w) {
      // Back by halves to where it went behind.
      var back = -0.5 * step;
      for (var k = 0; k < 4; k++) {
        let q = p + back;
        let cq = c0 + cr * q;
        let uq = clamp(vec2f(0.5 + 0.5 * cq.x / cq.w, 0.5 - 0.5 * cq.y / cq.w), vec2f(0.0),
                       vec2f(1.0));
        let z = textureLoad(scene_depth, clamp(vec2i(uq * frame.size.xy), vec2i(0), size - 1), 0).r;
        if (z > cq.z / cq.w) {
          p = q;
          at = uq;
        }
        back *= 0.5;
      }
      break;
    }
    step *= 1.9;
  }
  if (at.x < 0.0) {
    return vec4f(0.0);
  }
  let z = textureLoad(scene_depth, clamp(vec2i(at * frame.size.xy), vec2i(0), size - 1), 0).r;
  return vec4f(textureSampleLevel(scene_colour, linear_clamp, at, 0.0).rgb,
               select(0.0, 1.0, z > 0.0));
}

// What a glance finds of the room along `r`, `walls` where it finds only sky or nothing, for a
// surface the eye meets at `cos_v`. Looking down into the water, where it mirrors a fiftieth to a
// twentieth, the ray climbs out over the picture's top edge: what stands there is taken as met, in
// one look instead of six.
fn glance_room(rel: vec3f, r: vec3f, cos_v: f32, walls: vec3f) -> vec3f {
  if (!screen_mirrors) {
    return walls;
  }
  let shows = smoothstep(0.035, 0.06, fresnel(cos_v));
  var room = vec3f(0.0);
  if (shows < 1.0) {
    let c0 = frame.view_proj * vec4f(rel, 1.0);
    let cr = frame.view_proj * vec4f(r, 0.0);
    let p = (c0.w - c0.y) / (cr.y - cr.w);
    let c = c0 + cr * max(p, 0.0);
    // One that climbs back past the eye never crosses it: the edge over the pixel's own column.
    let x = select(c0.x / c0.w, c.x / c.w, p > 0.0 && c.w > 0.0);
    let at = vec2f(clamp(0.5 + 0.5 * x, 0.0, 1.0), 0.002);
    room = textureSampleLevel(scene_colour, linear_clamp, at, 0.0).rgb;
  }
  if (shows > 0.0) {
    let met = glance_scene(rel, r);
    room = mix(room, mix(walls, met.rgb, met.a), shows);
  }
  return room;
}

// Smith's share of the facets a ray at `cos_t` to the mean surface sees past the others, for
// Beckmann's slopes of mean square `mss` (the rational fit): nearly all from overhead, few at a
// graze, where the facets hide each other.
fn smith_g1(cos_t: f32, mss: f32) -> f32 {
  let c = clamp(cos_t, 1e-4, 1.0);
  let a = c / (sqrt(mss) * sqrt(1.0 - c * c) + 1e-6);
  if (a >= 1.6) {
    return 1.0;
  }
  return (3.535 * a + 2.181 * a * a) / (1.0 + 2.276 * a + 2.577 * a * a);
}

// Beckmann's distribution of the facets' normals for a mean square slope `mss`.
fn beckmann(cos_h: f32, mss: f32) -> f32 {
  let c2 = max(cos_h * cos_h, 1e-4);
  let tan2 = (1.0 - c2) / c2;
  return exp(-tan2 / mss) / (PI * mss * c2 * c2);
}

fn fresnel(cos_t: f32) -> f32 {
  let f = 1.0 - clamp(cos_t, 0.0, 1.0);
  return 0.02 + 0.98 * f * f * f * f * f;
}

// The colour of a pixel of water before the haze: its normal `n`, its camera-relative place
// `rel`, its world plan place `xz`, its fragment `position` (the pixel, and its depth for the
// lamps' cluster), the surface's level over the bed under it, the slope variance the pixel cannot
// resolve (`lost`), how far the normal bends the view in, the body's optics, and the foam's share.
fn shade_water(n: vec3f, rel: vec3f, xz: vec2f, position: vec3f, level: f32, lost: f32,
               refract: f32, o: Optics, foam: f32) -> vec3f {
  return shade_water_roofed(n, rel, xz, position, level, lost, refract, o, foam, 1.0, vec3f(0.0));
}

// The same under a roof (a cave's pool): the surface sees the sky through `open` of its dome and
// the room's own light, `room` of a white face's, over the rest; the sun and the sky light the
// water by `open`, the room by its own.
fn shade_water_roofed(n: vec3f, rel: vec3f, xz: vec2f, position: vec3f, level: f32, lost: f32,
                      refract: f32, o: Optics, foam: f32, open: f32, room_share: vec3f) -> vec3f {
  return shade_water_lit(n, rel, xz, position, level, lost, refract, o, foam, open, room_share,
                         open, vec4f(0.0), 1.0, 1.0);
}

// The whole of it: the sun and the sky light the water itself by `day` (a courtyard's pool sees
// the sky overhead, but its walls keep most of the day off it); and a caller with a planar mirror
// hands in what it shows along the reflected ray (`mirror`: rgb, its weight in a; 0: march the
// screen instead) and the share of the sun's glitter it lets through (`sun_seen`: 0 where the
// mirror shows a wall where the sun would be); `bed_light` scales what is seen through the water
// (the caustics the surface throws on the bed: 1 none).
fn shade_water_lit(n: vec3f, rel: vec3f, xz: vec2f, position: vec3f, level: f32, lost: f32,
                   refract: f32, o: Optics, foam: f32, open: f32, room_share: vec3f, day: f32,
                   mirror: vec4f, sun_seen: f32, bed_light: f32) -> vec3f {
  let dist = length(rel);
  let v = -rel / dist;
  let cos_v = max(dot(n, v), 1e-3);
  let world_y = rel.y + frame.eye.y;

  // What the surface mirrors: the opaque scene along the reflected ray where the screen holds
  // it, else the sky (kept over the horizon).
  let r0 = reflect(-v, n);
  let r = normalize(vec3f(r0.x, max(r0.y, 0.01), r0.z));
  var met = vec4f(0.0);
  if (mirror.a < 1.0) {
    met = reflected_scene(rel, normalize(vec3f(r0.x, max(r0.y, 0.002), r0.z)),
                          max(0.02 * dist, 0.25));
  }
  let room = white_luminance() * room_share;
  var walls = room * kRoomAlbedo;
  if (max(met.a, mirror.a) < 0.99 && open < 0.5) {
    // Under a roof what the march missed is still the room: what a glance finds of it.
    walls = glance_room(rel, r, cos_v, walls);
  }
  let sky = mix(mix(mix(walls, clouded_sky(r), open), met.rgb, met.a), mirror.rgb, mirror.a);

  // Into the water: the scene behind the surface, bent by the normal.
  let size = vec2i(frame.size.xy);
  let pixel = vec2i(position.xy);
  let uv = position.xy * frame.size.zw;
  var behind = scene_rel(pixel, uv);
  var depth_view = max(length(behind.xyz) - dist, 0.0);
  let bend = n.xz * refract * min(depth_view, 4.0) / max(dist, 1.0);
  let uv2 = clamp(uv + bend, vec2f(0.0), vec2f(1.0));
  let pixel2 = clamp(vec2i(uv2 * frame.size.xy), vec2i(0), size - vec2i(1));
  let behind2 = scene_rel(pixel2, uv2);
  var at = uv;
  if (length(behind2.xyz) > dist) {
    behind = behind2;
    at = uv2;
    depth_view = max(length(behind2.xyz) - dist, 0.0);
  }
  let bed_depth = max(level - (behind.y + frame.eye.y), 0.0);
  let through = exp(-o.c * depth_view) * exp(-o.kd * bed_depth);
  let seen = textureSampleLevel(scene_colour, linear_clamp, at, 0.0).rgb * bed_light;
  let sun = sun_light(world_y, xz) * day;
  let light = sun * max(frame.sun.y, 0.0) + sky_irradiance(vec3f(0.0, 1.0, 0.0)) * day +
              room * PI;
  let mss = max(lost, 2e-4);
  // THE LAMPS on the water: each one's glitter over the slopes the pixel cannot resolve (a street
  // lamp's broken road of light across a lake at night), its light down into the water's own
  // colour, and on the foam; past what casts into its tiles.
  var lamp_glint = vec3f(0.0);
  var lamp_down = vec3f(0.0);
  var lamp_foam = vec3f(0.0);
  if (light_grid.info.x != 0u) {
    let cell = light_grid.cells[cluster_index(position)];
    for (var k = 0u; k < cell.y; k++) {
      var l: vec3f;
      let i = light_grid.refs[cell.x + k];
      var e = lamp_irradiance(i, rel, &l);
      if (all(e == vec3f(0.0))) {
        continue;  // out of its reach or its cone: nothing to shade nor shadow
      }
      e *= lamp_shadow(i, rel, n, position);
      let hl = normalize(l + v);
      // A lamp sits low over the water near the eye, both rays near a graze where the facets
      // hide each other (Smith's masking), which the far sun's glitter never needs.
      let masked = smith_g1(cos_v, mss) * smith_g1(dot(n, l), mss);
      lamp_glint += e * (fresnel(dot(v, hl)) * beckmann(dot(n, hl), mss) / (4.0 * cos_v) *
                         masked * step(0.0, dot(n, l)));
      lamp_down += e * max(l.y, 0.0);
      lamp_foam += e * max(dot(n, l), 0.0);
    }
  }
  let own = o.deep * (light + lamp_down) / PI;
  var into = seen * through + own * (1.0 - through);
  into += o.emission * (0.8 * frame.world.y / PI);

  // The sun's glitter over the slopes the pixel cannot resolve.
  let h = normalize(frame.sun.xyz + v);
  let glint = sun * fresnel(dot(v, h)) * beckmann(dot(n, h), mss) / (4.0 * cos_v) *
              step(0.0, frame.sun.y) * step(0.0, dot(n, frame.sun.xyz)) * sun_seen;

  // Fresnel, feathered to nothing in the last centimetres at the shore.
  let f = fresnel(cos_v) * smoothstep(0.0, 0.15, depth_view);
  let c = mix(into, sky, f) + (glint + lamp_glint) * smoothstep(0.0, 0.15, depth_view);
  // Foam: a white face lit by the sun on its normal, the sky by the day the water gets (none in a
  // hall, where a whole sky's blue glowed out of every splash), the room and the lamps.
  let lit = sun * max(dot(n, frame.sun.xyz), 0.0) + sky_irradiance(n) * day + room * PI + lamp_foam;
  return mix(c, 0.85 * lit / PI, clamp(foam, 0.0, 1.0));
}
