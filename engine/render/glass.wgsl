// GLASS (render/glass.hpp, docs/rendering.md § Glass): a window's pane drawn as what it is, a slab
// with two surfaces. Two draws a pane over the finished world:
//
//   fs_through  what the pane keeps of the light from behind it, multiplied into the picture
//   fs_light    what the pane itself sends the eye, added: the room mirrored by both surfaces, the
//               ground and painted parts lit by both rooms, dirt, broken rims, the lamps' glints
//
// The mirrored room comes from the cubes kept inside the panes (render/wgsl/glass_rooms.wgsl).
#include "render/wgsl/glass_rooms.wgsl"

@group(2) @binding(0) var coat_map: texture_2d<f32>;
@group(2) @binding(1) var form_map: texture_2d<f32>;
@group(2) @binding(2) var picture_sampler: sampler;

const kFree = 1000.0;
const kGround = 0.52;   // how much of what comes through ground glass scatters
const kSteepest = 0.6;  // glass/picture.hpp's

struct VertexOut {
  @builtin(position) position: vec4f,
  @location(0) rel: vec3f,
  @location(1) uv: vec2f,
  @location(2) place: vec2f,
  @location(3) @interpolate(flat) sheet: u32,
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32) -> VertexOut {
  let c = corners[i];
  let s = sheets[c.sheet];
  var out: VertexOut;
  out.rel = c.at - frame.eye.xyz;
  if (s.normal.w == 2.0) {
    // A window painted on a wall lies in the wall's own plane: its shine is drawn just before it.
    out.rel += s.normal.xyz * (0.002 + 0.0006 * length(out.rel));
  }
  out.position = frame.view_proj * vec4f(out.rel, 1.0);
  out.uv = vec2f(c.u, c.v);
  out.place = c.place;
  out.sheet = c.sheet;
  return out;
}

fn hash(p: vec2f) -> f32 {
  let q = fract(p * vec2f(0.1031, 0.1137));
  let r = q + dot(q, q.yx + 33.33);
  return fract((r.x + r.y) * r.x * 7.31);
}

fn noise(p: vec2f) -> f32 {
  let i = floor(p);
  let f = p - i;
  let u = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash(i), hash(i + vec2f(1.0, 0.0)), u.x),
             mix(hash(i + vec2f(0.0, 1.0)), hash(i + vec2f(1.0, 1.0)), u.x), u.y);
}

// How far the pane's surface leans from flat at `p` (m), as slopes: glass is drawn or rolled in one
// direction and lies in slow waves across it, which is what makes a mirrored lamp swim as one walks.
fn waver(p: vec2f, seed: f32) -> vec2f {
  let a = seed * 61.0;
  let bend = sin(p.y * 1.9 + a) + 0.6 * sin(p.y * 4.3 + 2.1 * a);
  return vec2f(0.60 * sin(p.x * 6.1 + bend + a) + 0.40 * sin(p.x * 13.7 - 1.7 * bend + 3.0 * a),
               0.45 * sin(p.y * 3.3 + 0.8 * sin(p.x * 2.7 + a) + a) + 0.2 * sin(p.y * 9.1 + p.x * 2.3));
}

// The share one surface between air and glass (n = 1.52) mirrors of unpolarised light that meets
// it at `cosine`.
fn mirrored(cosine: f32) -> f32 {
  let c = clamp(cosine, 0.0, 1.0);
  let t = sqrt(1.0 - (1.0 - c * c) / (1.52 * 1.52));  // the cosine inside
  let s = (c - 1.52 * t) / (c + 1.52 * t);
  let p = (1.52 * c - t) / (1.52 * c + t);
  return 0.5 * (s * s + p * p);
}

struct Rim {
  free: f32,    // m to the nearest broken length of the outline
  framed: f32,  // m to the nearest length set in a wall
  out: vec2f,   // toward that broken length, in the sheet's frame
}

fn rims(s: Sheet, p: vec2f) -> Rim {
  var r = Rim(100.0, 100.0, vec2f(0.0));
  for (var i = 0u; i < s.edges; i++) {
    let e = edges[s.first_edge + i];
    let free = e.z > kFree * 0.5;
    let b = vec2f(select(e.z, e.z - kFree, free), e.w);
    let ab = b - e.xy;
    let to = e.xy + ab * clamp(dot(p - e.xy, ab) / max(dot(ab, ab), 1e-8), 0.0, 1.0) - p;
    let d = length(to);
    if (free) {
      if (d < r.free) {
        r.free = d;
        r.out = to / max(d, 1e-5);
      }
    } else {
      r.framed = min(r.framed, d);
    }
  }
  return r;
}

// What both draws need to know of the point.
struct Pane {
  v: vec3f,         // toward the eye
  cosine: f32,
  form: vec4f,
  coat: vec4f,      // premultiplied
  paint: vec3f,     // the picture's own colour there
  etched: f32,
  dirt: f32,        // the share of the pane its dust and grime cover
  bevel: f32,       // 1 at a broken rim .. 0 where the pane's face is whole
  rim: Rim,
  through: vec3f,   // what the glass itself lets through
  mirror: f32,      // the first surface's mirror
}

fn surface(in: VertexOut, s: Sheet) -> Pane {
  var o: Pane;
  o.v = normalize(-in.rel);
  o.cosine = max(dot(o.v, s.normal.xyz), 0.02);
  o.form = textureSample(form_map, picture_sampler, in.uv);
  o.coat = textureSample(coat_map, picture_sampler, in.uv);
  o.paint = o.coat.rgb;
  o.coat = vec4f(o.coat.rgb * o.coat.a, o.coat.a);
  o.mirror = min(mirrored(o.cosine) * settings.reflect, 0.96);
  o.etched = select(o.form.b, 0.0, s.normal.w == 2.0);  // a painted window's: each piece's number
  o.rim = rims(s, in.place);
  // A slab's broken face curls away over its last centimetres, unevenly.
  let chip = noise(in.place * 23.0) * 0.7 + noise(in.place * 61.0) * 0.3;
  let width = clamp(s.middle.w * 0.35, 0.006, 0.035) * (0.45 + 1.1 * chip);
  o.bevel = (1.0 - smoothstep(0.25, 1.0, o.rim.free / width)) * step(o.rim.free, 50.0);
  // Dust runs with the picture's own streaks and gathers in the frame's corners, most at its foot.
  let grain = noise(in.place * vec2f(9.0, 5.0)) * 0.6 + noise(in.place * 37.0) * 0.4;
  let foot = 1.0 + 1.2 * smoothstep(0.3, -1.0, in.place.y / max(s.up.w, 0.01));
  let corner = exp(-o.rim.framed / (0.035 * (0.5 + grain))) * (0.35 + 0.5 * grain) * foot;
  o.dirt = settings.dirt * clamp(0.018 + corner * 0.55 + o.form.a * (0.05 + 0.07 * grain), 0.0, 0.7);
  // The way through: longer the more it slants, the glass's colour deeper with it.
  let inside = sqrt(1.0 - (1.0 - o.cosine * o.cosine) / (1.52 * 1.52));
  let path = (0.35 + 0.65 * clamp(s.middle.w / 0.2, 0.05, 1.0)) / inside;
  o.through = pow(s.tint.rgb, vec3f(path));
  return o;
}

// The share of what lies behind that the pane lets by.
fn passes(o: Pane, s: Sheet) -> vec3f {
  if (s.normal.w == 2.0) {
    // Glass painted on a wall: the picture stays, a little darker for what the pane turns away.
    return vec3f(1.0 - o.form.a * min(0.12 + o.mirror, 0.9));
  }
  let bare = (1.0 - o.coat.a) * (1.0 - o.etched * kGround) * (1.0 - o.dirt);
  let slab = o.through * (1.0 - o.mirror) * (1.0 - o.mirror) / (1.0 - o.mirror * o.mirror);
  if (s.normal.w == 1.0) {
    return slab * 0.22;
  }
  return slab * bare * (1.0 - 0.8 * o.bevel);
}

@fragment
fn fs_through(in: VertexOut) -> @location(0) vec4f {
  let s = sheets[in.sheet];
  return vec4f(passes(surface(in, s), s), 1.0);
}

struct LightOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
}

@fragment
fn fs_light(in: VertexOut) -> LightOut {
  let s = sheets[in.sheet];
  let o = surface(in, s);
  let n0 = s.normal.xyz;
  let at = in.rel + frame.eye.xyz;
  let far = length(in.rel);
  let through = passes(o, s);
  let w = stood(s, at);
  let painted = s.normal.w == 2.0;
  let seed = s.u_way.w;

  // The surface's lean: its waves, what is carved in it, and the broken rim's curl.
  let carved = (o.form.rg - 0.5) * 2.0 * kSteepest;
  let waves = waver(in.place, seed) * settings.waver;
  var lean = -(carved.x * s.u_way.xyz + carved.y * s.v_way.xyz);
  lean += waves.x * s.across.xyz + waves.y * s.up.xyz;
  let shard = vec2f(noise(in.place * 41.0 + 7.0), noise(in.place * 41.0 + 91.0)) - 0.5;
  let curl = o.bevel * (o.rim.out * 0.9 + shard * 1.1);
  lean += curl.x * s.across.xyz + curl.y * s.up.xyz;
  if (s.normal.w == 1.0) {
    // A slab's broken side: shells and ridges, no flat of it larger than a thumb.
    let g = in.place * vec2f(17.0, 17.0);
    let shells = vec2f(noise(g + 3.0), noise(g + 47.0)) + 0.5 * vec2f(noise(g * 2.7), noise(g * 2.7 + 19.0)) - 0.75;
    lean += (shells.x * s.across.xyz + shells.y * s.up.xyz) * 0.9;
  }
  let n = normalize(n0 + lean);

  // THE MIRROR. The far surface's image is the same room looked at from beside the first one's, by
  // the slab's thickness and the slant: the doubled lamp every thick window shows.
  let texel = settings.pixel * settings.size * 0.6366;  // cube texels a pixel's turn covers
  let slope_px = length(fwidth(n)) * settings.size * 0.6366;
  let level = clamp(log2(max(max(texel, slope_px), 1.0)) + o.dirt * 2.0, 0.0, settings.levels);
  var r = reflect(-o.v, n);
  r = normalize(r + n0 * max(0.03 - dot(r, n0), 0.0));  // never back through the pane
  let axis = dot(vec4f(in.rel, 1.0), vec4f(frame.view_proj[0].w, frame.view_proj[1].w,
                                            frame.view_proj[2].w, frame.view_proj[3].w));
  let first = with_figures(s, room_met(s, w, in.rel, r, in.position.xy, level, false), in.rel, r, axis);
  // Inside a broken rim the light turns back whole, so its facets flash where the pane's face is clear.
  let glancing = max(min(mirrored(max(dot(o.v, n), 0.02)) * settings.reflect, 0.96),
                     0.55 * max(o.bevel, step(0.5, s.normal.w) * step(s.normal.w, 1.5)));
  let polish = (1.0 - o.etched) * (1.0 - o.dirt);
  var light = first.rgb * glancing * polish;
  var shown = glancing * polish * first.a;
  let second = glancing * (1.0 - glancing) * (1.0 - glancing);
  if (!painted) {
    let along = -o.v + n0 * o.cosine;  // the slant, over the pane
    let inside = sqrt(1.0 - (1.0 - o.cosine * o.cosine) / (1.52 * 1.52));
    let shift = along * (2.0 * s.middle.w / (1.52 * inside));
    // Drawn in one, the two faces wave nearly together: the second image lies close beside the first.
    let own = (waver(in.place * 1.13 + 5.0, seed + 0.37).x * settings.waver - waves.x) * 0.35;
    let both = waves.x * s.across.xyz + waves.y * s.up.xyz;
    let n2 = normalize(n0 + both + own * s.across.xyz + (lean - both) * 0.35);
    var r2 = reflect(-o.v, n2);
    r2 = normalize(r2 + n0 * max(0.03 - dot(r2, n0), 0.0));
    let back = with_figures(s, room_met(s, w, in.rel + shift, r2, in.position.xy, level + 0.5, true),
                            in.rel + shift, r2, axis);
    let clear = polish * (1.0 - o.coat.a);
    light += back.rgb * second * clear * o.through * o.through;
    shown += second * clear * back.a;
  }

  // WHAT SCATTERS: ground glass glows with what lies behind it and shines a little with what lies
  // before; paint and dust are lit by the room they face.
  let top = settings.levels;
  let turned = lean - dot(lean, n0) * n0;
  let front = soft_light(w, normalize(n0 + turned * (1.0 - 0.25 * o.etched)), max(top - 0.6 * o.etched, 0.0));
  if (painted) {
    // Each leaded piece takes the room at its own angle; the wall under it is the picture's.
    light += soft_light(w, r, max(top - 2.5, 0.0)) * (0.12 + glancing);
    light *= o.form.a;
    shown *= o.form.a;
    // LIT FROM BEHIND: day or a hall's lamps come through each piece in its deepened colour, one piece
    // more than the next, thinner in its middle than at its leads, stirring in the glass's waves.
    let piece = o.form.b;
    let thin = 1.0 - 0.7 * smoothstep(0.02, 0.35, length(carved));
    let deep = o.paint * mix(vec3f(1.0), o.paint / max(max(o.paint.r, max(o.paint.g, o.paint.b)), 1e-3), 0.6);
    let stir = 1.0 + 0.25 * clamp(dot(waves, vec2f(1.0, 0.7)) + dot(o.v, s.across.xyz) * (piece - 0.5), -1.0, 1.0);
    light += deep * (settings.mirror_at.z * white_luminance() * o.form.a * thin * stir * (0.7 + 0.6 * piece));
  } else {
    let behind = soft_light(w, normalize(-o.v + turned * 0.65), max(top - 1.0 - 1.8 * o.etched, 0.0));
    let ground = behind * o.through * 1.05 + front * 0.36 +
                 0.10 * vec3f(dot(front + behind, vec3f(0.2126, 0.7152, 0.0722)));  // the milk of it
    let lit = 1.0 - o.coat.a;
    light += ground * o.etched * kGround * lit * (1.0 - o.dirt);
    light += o.coat.rgb * (front * 0.95 + behind * 0.12) * (1.0 - o.dirt);
    light += vec3f(0.30, 0.27, 0.22) * (front * 0.7 + behind * 0.45) * o.dirt * lit;
    if (s.normal.w == 1.0) {
      // Light that entered by the faces leaves by the broken side, greened by all it went through.
      let green = pow(s.tint.rgb * vec3f(0.80, 0.97, 0.90), vec3f(2.4));
      let inner = soft_light(w, normalize(refract(-o.v, n, 0.66)), max(top - 3.0, 0.0));
      light += (inner * 1.6 + front * 0.35) * green;
    } else {
      let green = s.tint.rgb * vec3f(0.84, 0.98, 0.92);
      let inner = soft_light(w, normalize(refract(-o.v, n, 0.66) + n0 * 0.05), max(top - 3.0, 0.0));
      light += (inner * 1.5 + front * 0.4) * green * o.bevel * lit;
    }
  }

  // THE LAMPS' GLINTS: a shot's flash or a rocket seen in the pane, for what no kept room holds.
  for (var i = 0; i < i32(settings.lamps); i++) {
    let l = lamps[i].at.xyz - at;
    let d2 = dot(l, l);
    let size = lamps[i].at.w;
    if (dot(l, n0) <= 0.0) {
      continue;
    }
    let miss = 1.0 - dot(normalize(l), r);
    let wide = size * size / (2.0 * d2) + 2e-5;
    let seen = exp(-miss / wide) + 0.012 * exp(-miss / (wide * 40.0 + 0.002));
    let e = lamps[i].light.rgb * select(1.0, PI * white_luminance(), lamps[i].light.w > 0.5);
    light += e * (lamp_goes(lamps[i], l) * lamps[i].image.x * seen * (glancing + second) * polish / (size * size));
    light += e * (dot(normalize(l), n0) * lamp_lights(lamps[i], l, 0.02) / PI) *
             (o.etched * 0.4 + o.dirt * 0.25);
  }

  let gone = 1.0 - dot(through, vec3f(0.2126, 0.7152, 0.0722));
  let fogged = local_fog_over(vec4f(light, gone), in.position.xy * frame.size.zw, far);
  var out: LightOut;
  out.colour = vec4f(fogged.rgb, 0.0);
  // What the pane mirrors moves apart from the pane: the frames gathered over time let go of it.
  out.motion = vec4f(0.0, 0.0, clamp(shown * 0.8, 0.0, 0.5), 0.0);
  return out;
}
