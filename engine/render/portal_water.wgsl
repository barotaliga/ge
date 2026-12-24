// A TELEPORTER'S WATER (render/portal_water.hpp, docs/rendering.md § Portal water): water that stands
// in its frame, drawn whole over the finished world: the room behind bent through it, the room before
// it and whoever stands there mirrored on it (render/wgsl/glass_rooms.wgsl), threads of light turning
// slowly in its depth, and drops that fly out of it and back.
//
//   vs_sheet, fs_sheet  the surface, a grid that stands out along the sheet's normal where the water
//                       swells, waves or reaches (engine/water/standing.hpp's field)
//   vs_drop, fs_drop    a drop, a small lens on the way `water::drop_at` gives
//
// Both write the picture and the depth outright: what is behind is read from a copy of the picture
// taken just before (portal_copy.wgsl; its fourth number is the depth).
//
// ge:summary A teleporter's standing water: bent view, mirror, threads of light, arms, drops
// ge:keywords render portal teleporter water wgsl refraction dispersion mirror volume threads
// ge:keywords motes meniscus displaced-grid drops lens
// ge:skill render water
// ge:test tests/render_portal_water_test.cpp
#include "render/wgsl/glass_rooms.wgsl"

struct Portal {
  hold: vec4f,    // where on the sheet the water leans to; z: this face's side of it (1 front, -1 back)
  size: vec4f,    // half the sheet, m; the share of a layer of `field` its cells fill
  cells: vec4u,   // across, up; its layer; its sheet
  front: vec4f,   // the front face's `across`, by which the field runs
}

struct Look {
  keep: vec4f,   // what half a metre of it lets through; w: how much of the light before it, it scatters
  thread: vec4f, // the threads' light, whites; w: the volume's depth, m
  mote: vec4f,   // the motes'; w: how far the view bends
  figure: vec4f,  // the mirror straight on where somebody stands in it
  more: vec4f,   // the mirror straight on; the ripples' steepness; how far apart the colours bend; time, s
}

struct Drop {
  leaves_at: vec4f,  // the sheet's frame, m; w: radius
  leaves: vec4f,     // m/s; w: s since it left (below 0: not yet)
  lands_at: vec4f,   // w: its life, s
  lands: vec4f,      // w: its portal
}

@group(2) @binding(0) var<storage, read> portals: array<Portal>;
@group(2) @binding(1) var<uniform> look: Look;
@group(2) @binding(2) var<storage, read> drops: array<Drop>;
@group(2) @binding(3) var field: texture_2d_array<f32>;  // height, its slopes, the lean
@group(2) @binding(4) var threads: texture_3d<f32>;      // threads, clouds, motes, finer threads
@group(2) @binding(5) var behind: texture_2d<f32>;       // the picture before the water; w: its depth
@group(2) @binding(6) var clamped: sampler;
@group(2) @binding(7) var repeated: sampler;

const kSteps = 12;
const kLeanIn = 0.5;     // of the way to the body's middle, for water that closes over it
const kRimHeld = 0.035;  // m: the frame holds the water's edge still

fn view_axis() -> vec4f {
  return vec4f(frame.view_proj[0].w, frame.view_proj[1].w, frame.view_proj[2].w, frame.view_proj[3].w);
}

fn field_at(p: Portal, place: vec2f) -> vec4f {
  let uv = clamp(place / p.size.xy * 0.5 + 0.5, vec2f(0.0), vec2f(1.0)) * p.size.zw;
  let half_texel = 0.5 / vec2f(textureDimensions(field));
  return textureSampleLevel(field, clamped, clamp(uv, half_texel, p.size.zw - half_texel), i32(p.cells.z), 0.0);
}

// How freely the water moves at `place`: 0 at the frame.
fn held(p: Portal, place: vec2f) -> f32 {
  let e = p.size.xy - abs(place);
  return smoothstep(0.0, kRimHeld, min(e.x, e.y));
}

struct SheetOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) place: vec2f,  // on the front's frame, before it leans
  @location(2) stands: f32,   // m out of this face
  @location(3) @interpolate(flat) portal: u32,
}

@vertex
fn vs_sheet(@builtin(vertex_index) v: u32, @builtin(instance_index) i: u32) -> SheetOut {
  let p = portals[i];
  let s = sheets[p.cells.w];
  let cell = vec2u((v / 6u) % p.cells.x, (v / 6u) / p.cells.x);
  let k = v % 6u;
  let corner = vec2u(u32(k == 1u || k == 2u || k == 4u), u32(k == 2u || k == 4u || k == 5u));
  let share = vec2f(cell + corner) / vec2f(p.cells.xy);
  let place = (share * 2.0 - 1.0) * p.size.xy;
  let f = field_at(p, place);
  let free = held(p, place);
  let leant = mix(place, p.hold.xy, f.w * kLeanIn * free);
  let n = s.normal.xyz * p.hold.z;  // the front's
  var out: SheetOut;
  out.rel = s.middle.xyz - frame.eye.xyz + p.front.xyz * leant.x + s.up.xyz * leant.y + n * (f.x * free);
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  out.place = place;
  out.stands = f.x * free * p.hold.z;
  out.portal = i;
  return out;
}

struct Out {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

// The picture behind the water at `uv`, where it lies past `least` m along the view's middle; else at
// `safe`, whose pixel is this one's own.
fn seen_behind(uv: vec2f, safe: vec2f, least: f32) -> vec3f {
  let c = textureSampleLevel(behind, clamped, uv, 0.0);
  if (settings.mirror_at.y / max(c.a, 1e-7) > least) {
    return c.rgb;
  }
  return textureSampleLevel(behind, clamped, safe, 0.0).rgb;
}

fn screen_uv(rel: vec3f) -> vec3f {
  let clip = frame.view_proj * vec4f(rel, 1.0);
  return vec3f(clip.x / clip.w * 0.5 + 0.5, 0.5 - clip.y / clip.w * 0.5, clip.w);
}

// The small ripples between the field's cells, as slopes.
fn ripples(p: vec2f, t: f32) -> vec2f {
  var g = vec2f(0.0);
  g += vec2f(0.8, 0.6) * cos(dot(p, vec2f(17.0, 12.8)) + 2.3 * t);
  g += vec2f(-0.55, 0.83) * cos(dot(p, vec2f(-14.6, 22.1)) + 2.9 * t + 1.7);
  g += vec2f(0.96, -0.28) * cos(dot(p, vec2f(35.5, -10.4)) - 3.7 * t + 0.6) * 0.7;
  g += vec2f(0.2, 0.98) * cos(dot(p, vec2f(9.8, 48.0)) + 4.4 * t + 4.0) * 0.6;
  g += vec2f(-0.86, -0.5) * cos(dot(p, vec2f(-55.0, -32.0)) - 5.2 * t + 2.9) * 0.45;
  return g;
}

// THE THREADS: the volume is one slow whirl. Round it the pattern repeats a whole number of times, and
// outward it runs with the logarithm of the distance, so it falls inward for ever without winding up.
fn whirl(at: vec3f, half: vec2f, t: f32, pixel: f32) -> vec4f {
  let q = at.xy / sqrt(half * min(half.x, half.y));
  let r = length(q) + 0.02;
  let turn = atan2(q.y, q.x) / (2.0 * PI);
  let out = log(r);
  let c = vec3f(turn * 3.0 + out * 0.42 - t * 0.021, out * 0.58 + t * 0.040, at.z * 0.45 + turn);
  // The nearer the middle the finer the pattern: a pixel's own width in it says which texels to read.
  let level = log2(max(f32(textureDimensions(threads).x) * 0.7 * pixel / (r * min(half.x, half.y)), 1.0));
  let cloud = textureSampleLevel(threads, repeated, vec3f(turn * 1.0 + out * 0.30 - t * 0.012, out * 0.30 + t * 0.022, c.z + t * 0.011), level).g;
  let w = textureSampleLevel(threads, repeated, c + vec3f(0.0, 0.10 * cloud, 0.13 * cloud), level);
  return vec4f(w.r, cloud, w.b, r);
}

// The net of light waves throw: bright lines where two warped wave trains gather, 0..about 1.5.
fn light_net(at: vec2f, t: f32) -> f32 {
  var p = at;
  var sum = 0.0;
  var wide = 0.0055;
  for (var i = 0; i < 3; i++) {
    let s = t * (0.55 - 0.13 * f32(i));
    p += vec2f(cos(s - p.x) + sin(s + 1.3 * p.y), sin(s - p.y) + cos(s + 1.1 * p.x)) * 0.62;
    sum += wide / max(length(vec2f(sin(p.x + s), cos(p.y + s))) * 0.03, 0.003);
    p = p.yx * 1.18 + vec2f(1.7, 4.1);
  }
  let x = clamp(sum * 0.72, 0.0, 1.6);
  return x * x;
}

struct Volume {
  light: vec3f,
  veil: f32,  // how much of what is behind it hides
}

fn volume(p: Portal, place: vec2f, dir: vec3f, start: f32, t: f32, grain: f32, pixel: f32) -> Volume {
  let deep = look.thread.w;
  let step = deep / f32(kSteps);
  // Seen aslant, one step lies far along the sheet from the next: the pattern is read as wide as that,
  // or its threads would show once a step.
  let wide = max(pixel, 0.45 * step * length(dir.xy) / dir.z);
  var v = Volume(vec3f(0.0), 0.0);
  for (var i = 0; i < kSteps; i++) {
    let z = (f32(i) + 0.45 + 0.08 * grain) * step;
    let at = vec3f(place + dir.xy / dir.z * z, z - start);
    let over = abs(at.xy) / p.size.xy;
    let in_frame = 1.0 - smoothstep(0.80, 1.12, max(over.x, over.y));
    if (in_frame <= 0.0) {
      continue;
    }
    let w = whirl(at, p.size.xy, t, wide);
    let fade = in_frame * exp(-1.5 * z / deep) * smoothstep(0.0, 0.10, z);
    // Thin threads, gathered where the clouds are thick; between them the water is clear.
    let body = smoothstep(0.42, 0.85, w.y);
    let line = smoothstep(0.25, 0.95, w.x);
    let thread = line * line * (0.10 + 1.6 * body) * smoothstep(0.03, 0.30, w.w);
    let hue = mix(look.thread.rgb, look.mote.rgb, smoothstep(0.45, 1.0, w.y + 0.25 * sin(3.0 * w.w - 0.5 * t)));
    v.light += hue * (thread * fade * (1.0 + 0.8 * exp(-4.0 * w.w * w.w)));
    // Motes: grains of light carried round, each glinting in its own time.
    let glint = 0.5 + 0.5 * sin(t * 2.6 + 40.0 * w.y + 9.0 * z);
    v.light += look.mote.rgb * (w.z * w.z * fade * glint * 5.0);
    v.veil += fade * (0.02 * body + 0.05 * thread);
  }
  v.light /= f32(kSteps) / 5.0;
  v.veil = 1.0 - exp(-v.veil);
  return v;
}

fn water_mirror(cosine: f32) -> f32 {
  let c = clamp(1.0 - cosine, 0.0, 1.0);
  let c2 = c * c;
  return look.more.x + (0.94 - look.more.x) * c2 * c2 * c;
}

fn lamp_glints(at: vec3f, r: vec3f, n: vec3f, mirror: f32) -> vec3f {
  var light = vec3f(0.0);
  for (var i = 0; i < i32(settings.lamps); i++) {
    let l = lamps[i].at.xyz - at;
    let d2 = dot(l, l);
    let size = lamps[i].at.w;
    let wide = size * size / (2.0 * d2) + 4e-5;
    let miss = 1.0 - dot(normalize(l), r);
    let e = lamps[i].light.rgb * select(1.0, PI * white_luminance(), lamps[i].light.w > 0.5);
    light += e * (lamps[i].image.x * mirror * (exp(-miss / wide) + 0.02 * exp(-miss / (wide * 30.0 + 0.004))) / (size * size));
    light += e * look.keep.rgb * (0.10 * (0.4 + 0.6 * abs(dot(normalize(l), n))) / (PI * max(d2, 0.03)));
  }
  return light;
}

@fragment
fn fs_sheet(in: SheetOut) -> Out {
  let p = portals[in.portal];
  let s = sheets[p.cells.w];
  let t = look.more.w;
  let n0 = s.normal.xyz;
  let far = length(in.rel);
  let v = -in.rel / far;
  let f = field_at(p, in.place);
  let free = held(p, in.place);

  // THE SURFACE'S LEAN, along the front's frame.
  var slope = f.yz * free;
  let calm = 1.0 / (1.0 + 4.0 * dot(slope, slope));
  slope += ripples(in.place, t) * look.more.y * calm;
  // The water clings to its frame: it curls up toward it over the last centimetres.
  let e = p.size.xy - abs(in.place);
  let cling = exp(-max(e, vec2f(0.0)) / 0.012);
  let curl = sign(in.place) * cling * 1.1 * p.hold.z;
  slope += curl;
  let across = p.front.xyz;
  var n = normalize(n0 - (across * slope.x + s.up.xyz * slope.y) * p.hold.z);
  let facing = dot(n, v);
  if (facing < 0.0) {
    n = -n;  // the far side of an arm
  }
  let cosine = max(abs(facing), 0.03);

  // THE MIRROR, looked up from where the flat sheet lies under this pixel.
  let under = dot(s.middle.xyz - frame.eye.xyz, n0) / min(dot(in.rel, n0), -1e-3);
  let flat_rel = in.rel * under;
  let at = in.rel + frame.eye.xyz;
  let w = stood(s, at);
  var r = reflect(-v, n);
  let out_of = select(n0, n, in.stands > 0.05);
  r = normalize(r + out_of * max(0.04 - dot(r, out_of), 0.0));
  let texel = settings.pixel * settings.size * 0.6366;
  let slope_px = length(fwidth(n)) * settings.size * 0.6366;
  let level = clamp(log2(max(max(texel, slope_px), 1.0)), 0.0, settings.levels);
  let axis = dot(vec4f(flat_rel, 1.0), view_axis());
  var shown = room_met(s, w, flat_rel, r, in.position.xy, level, false);
  // Whoever stands before it is the clearest thing in this mirror: they waver by the long waves more
  // than by the small ones, and show stronger than the walls round them.
  let long_lean = (f.yz * free * 0.6 + (slope - f.yz * free) * 0.22) * p.hold.z;
  let smooth_n = normalize(n0 - across * long_lean.x - s.up.xyz * long_lean.y);
  var who = with_figures(s, vec4f(0.0), flat_rel, reflect(in.rel / far, smooth_n), axis);
  who *= 1.0 - smoothstep(0.5, 1.2, length(f.yz * free));  // no whole face fits on a crest
  shown = vec4f(shown.rgb * (1.0 - who.a) + who.rgb, 1.0);
  let bare = water_mirror(cosine);
  let mirror = mix(bare, max(bare, look.figure.x), who.a);

  // THE VIEW THROUGH: a ray bent in, and out again by a face that waves as this one does.
  let into = refract(-v, n, 1.0 / 1.333);
  let plain = refract(-v, n0, 1.0 / 1.333);
  let thick = max(s.middle.w, 0.08) + max(in.stands, 0.0);
  let uv0 = in.position.xy * frame.size.zw;
  let own = textureSampleLevel(behind, clamped, uv0, 0.0);
  let here = dot(vec4f(in.rel, 1.0), view_axis());
  let beyond = clamp((settings.mirror_at.y / max(own.a, 1e-7) / here - 1.0) * far, 0.0, 60.0);
  let bend = (into - plain) * look.mote.w;
  let exit = normalize(-v + bend);
  let reach = min(beyond, 0.35 + 0.65 * min(beyond, 4.0));
  let hit = in.rel + into * (thick * 0.6) + exit * max(reach - thick, 0.02);
  let uv1 = screen_uv(hit).xy;
  let shift = uv1 - uv0;
  let spread = look.more.z;
  let least = here * 0.99;
  let edge = smoothstep(vec2f(0.0), vec2f(0.04), uv1) * smoothstep(vec2f(0.0), vec2f(0.04), 1.0 - uv1);
  let on = edge.x * edge.y;
  var room = vec3f(seen_behind(uv0 + shift * on * (1.0 - spread), uv0, least).r,
                   seen_behind(uv0 + shift * on, uv0, least).g,
                   seen_behind(uv0 + shift * on * (1.0 + spread), uv0, least).b);

  // THE WATER ITSELF.
  let dir = vec3f(dot(plain + (into - plain) * 0.7, across), dot(plain + (into - plain) * 0.7, s.up.xyz), 0.0);
  let inward = max(-dot(into, n0), 0.25);
  let grain = fract(52.9829189 * fract(dot(floor(in.position.xy), vec2f(0.06711056, 0.00583715))));
  let magic = volume(p, in.place, vec3f(dir.xy, inward), max(in.stands, 0.0), t, grain, settings.pixel * far);
  let long_way = (0.5 + 1.4 * thick) / inward;
  let keep = pow(look.keep.rgb, vec3f(long_way));
  let white = white_luminance();
  let front = soft_light(w, n, max(settings.levels - 0.5, 0.0)).rgb;
  let back = soft_light(w, -n0, max(settings.levels - 0.5, 0.0)).rgb;
  let milk = (front * 0.6 + back * 0.6 + 0.02 * white) * look.keep.rgb * look.keep.w;

  // Where something stands in the water the surface climbs it in a bright line.
  let touch = exp(-max(beyond - thick, 0.0) / 0.03) * step(0.001, own.a) * smoothstep(0.0, 0.06, min(e.x, e.y)) *
              smoothstep(-0.5, 1.4, sin(dot(in.place, vec2f(23.0, 31.0)) + 1.3 * t) + sin(dot(in.place, vec2f(-41.0, 17.0)) - 1.9 * t));
  // Waves gather the light behind them as a lens does: brighter where the surface bellies out.
  let steep = clamp(length(f.yz * free), 0.0, 1.5);

  // The threads glow by the room they stand in: in a dark one they leave the mirror to be seen.
  let lit = dot(front + back, vec3f(0.2126, 0.7152, 0.0722)) / white;
  let glow = white * (0.40 + 0.90 * clamp(lit * 1.5, 0.0, 1.0)) * (1.0 + 0.8 * steep);
  // Two nets, one before the other, so they slide apart as the eye moves.
  let sunk = in.place + dir.xy / inward * 0.30;
  let net = light_net(sunk * 7.5 + slope * 3.0, t) * 0.65 +
            light_net((in.place + dir.xy / inward * 0.75).yx * 5.2 + 3.0, 0.8 * t) * 0.35;
  room *= 0.80 + 0.75 * net;
  var inside = room * keep * (1.0 - magic.veil) + milk * (1.0 + magic.veil) + magic.light * glow +
               (look.thread.rgb * glow * 0.10 + milk * 1.2) * net;
  inside += (look.thread.rgb * white * 0.5 + front * 0.4) * (0.35 * touch);
  inside += (look.thread.rgb * white * 0.10 + front * 0.25) * clamp(cling.x + cling.y, 0.0, 1.0);
  // Water that stands out of the sheet carries the light with it, brightest where it is seen
  // edge on: arms, crowns and jets are drawn by their rims.
  let rim = 1.0 - cosine;
  let raised = smoothstep(0.015, 0.16, abs(in.stands));
  inside += (look.thread.rgb * 1.5 + look.mote.rgb * 0.25) * glow * raised * (0.10 + 1.5 * rim * rim * rim) * (0.6 + 0.6 * net);
  var light = inside * (1.0 - mirror) + shown.rgb * mirror;
  light += lamp_glints(at, r, n, mirror);

  let fogged = local_fog_over(vec4f(light, 1.0), uv0, far);
  var out: Out;
  out.colour = vec4f(min(fogged.rgb, vec3f(60000.0)), 1.0);
  out.motion = vec4f(screen_motion(frame, vec4f(in.rel, 1.0), in.position.xy), 0.45, 0.0);
  return out;
}

struct DropOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) round: vec2f,
  @location(2) @interpolate(flat) portal: u32,
  @location(3) @interpolate(flat) along: vec3f,
}

@vertex
fn vs_drop(@builtin(vertex_index) k: u32, @builtin(instance_index) i: u32) -> DropOut {
  let d = drops[i];
  let life = d.lands_at.w;
  let x = d.leaves.w / life;
  var out: DropOut;
  if (x < 0.0 || x >= 1.0) {
    out.position = vec4f(0.0, 0.0, 0.0, -1.0);
    return out;
  }
  let p = portals[u32(d.lands.w)];
  let s = sheets[p.cells.w];
  let x2 = x * x;
  let x3 = x2 * x;
  let va = d.leaves.xyz * life;
  let vb = d.lands.xyz * life;
  let at = (2.0 * x3 - 3.0 * x2 + 1.0) * d.leaves_at.xyz + (x3 - 2.0 * x2 + x) * va +
           (3.0 * x2 - 2.0 * x3) * d.lands_at.xyz + (x3 - x2) * vb;
  let speed = ((6.0 * x2 - 6.0 * x) * (d.leaves_at.xyz - d.lands_at.xyz) + (3.0 * x2 - 4.0 * x + 1.0) * va +
               (3.0 * x2 - 2.0 * x) * vb) / life;
  let n = s.normal.xyz * p.hold.z;
  let side = sign(d.leaves.z);
  // Out of the face it leaves by: this portal's own middle is one face, the slab lies behind it.
  let base = s.middle.xyz - n * (s.middle.w * f32(side != p.hold.z) * p.hold.z);
  let rel = base - frame.eye.xyz + p.front.xyz * at.x + s.up.xyz * at.y + n * at.z;
  let fly = p.front.xyz * speed.x + s.up.xyz * speed.y + n * speed.z;
  let v = -normalize(rel);
  let flat_fly = fly - v * dot(fly, v);
  let run = length(flat_fly);
  let long_way = select(vec3f(0.0, 1.0, 0.0), flat_fly / max(run, 1e-4), run > 0.05);
  let y = normalize(long_way - v * dot(long_way, v));
  let xx = cross(y, v);
  let stretch = 1.0 + min(run * 0.30, 1.6);
  let size = d.leaves_at.w * (1.0 - smoothstep(0.93, 1.0, x)) * smoothstep(0.0, 0.05, x);
  let q = vec2f(f32(k == 1u || k == 2u || k == 4u), f32(k == 2u || k == 4u || k == 5u)) * 2.0 - 1.0;
  out.rel = rel + (xx * q.x / sqrt(stretch) + y * q.y * stretch) * size;
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  out.round = q;
  out.portal = u32(d.lands.w);
  out.along = y;
  return out;
}

@fragment
fn fs_drop(in: DropOut) -> Out {
  let r2 = dot(in.round, in.round);
  if (r2 > 1.0) {
    discard;
  }
  let v = -normalize(in.rel);
  let xx = cross(in.along, v);
  let n = normalize(xx * in.round.x + in.along * in.round.y + v * sqrt(1.0 - r2));
  let s = sheets[portals[in.portal].cells.w];
  let w = stood(s, in.rel + frame.eye.xyz);
  let uv0 = in.position.xy * frame.size.zw;
  // A ball of water shows what is behind it upside down.
  let lens = (n - v * dot(n, v)) * 0.22 * length(in.rel);
  let uv1 = screen_uv(in.rel - lens).xy;
  let room = textureSampleLevel(behind, clamped, clamp(uv1, vec2f(0.001), vec2f(0.999)), 0.0).rgb;
  let level = max(settings.levels - 3.5, 0.0);
  let mirror = 0.03 + 0.55 * pow(1.0 - max(dot(n, v), 0.0), 5.0);
  let r = reflect(-v, n);
  let shown = soft_light(w, r, level);
  let white = white_luminance();
  // Light from above gathers at the foot of a drop, as in any lens; the water's own glow is in it too.
  let foot = smoothstep(0.1, 0.9, -dot(n, vec3f(0.0, 1.0, 0.0)));
  let glow = look.thread.rgb * white * (0.08 + 0.75 * foot * foot);
  let spark = soft_light(w, normalize(n + vec3f(0.0, 0.8, 0.0)), max(settings.levels - 2.0, 0.0)) * pow(max(n.y, 0.0), 6.0);
  var light = room * mix(vec3f(1.0), look.keep.rgb, 0.35) * (1.0 - mirror) + shown * mirror + glow + spark;
  light += lamp_glints(in.rel + frame.eye.xyz, r, n, mirror);
  let fogged = local_fog_over(vec4f(light, 1.0), uv0, length(in.rel));
  var out: Out;
  out.colour = vec4f(min(fogged.rgb, vec3f(60000.0)), 1.0);
  out.motion = vec4f(screen_motion(frame, vec4f(in.rel, 1.0), in.position.xy), 0.9, 0.0);
  return out;
}
