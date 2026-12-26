// THE MAP LIT LIVE (bsp_living.hpp): the end of bsp.wgsl, the solid faces of the modern look lit
// by the living light (render/wgsl/relight.wgsl) in place of a lightmap. A face carries its sheet
// (RelightPlace), a brush model's (a door, a lift) the one it lies on while it rests. As it moves
// off, that light gives way to the brighter of its own lightmap and the light found off its sides
// (the room's and the map's lamps', `light_sides`), and the moment's lights, by the body its row
// of `movers` names.
//
// Only these entries reach any of it, so no other look's shader holds a word of it, and these hold
// nothing of the rebake, the cubes or the figures' own pass.
// Nearly every pixel is a wall's, which is lit by its sheet alone: the set `walls` draws those with
// no word of a mover's, a painted or a map-lit face's light in it, and the set without it draws
// those.
//
// ge:summary The brush world's faces lit by the living light: vs_living, fs_living, a mover's body
// ge:keywords bsp brush relight living-light vs_living fs_living world-shader mover-body bump
// ge:skill brush render

// A face's `box.w` in the living light's second vertex buffer: its sheet's first entry, kNoSheet a
// face with none, kMoverFace a brush model's that lies on no sheet where it rests.
const kMoverFace = -2;
// A curved face's, in the draw of the whole world: its triangles lie on a sheet each, which no
// shared vertex can say, so they are drawn after it from vertices of their own (instance 1).
const kCurveFace = -3;
// A face its map's material lights full (no lightmap in it: a coil, a sign): drawn as painted.
const kPaintedFace = -4;
// One the light leaves to its map (a lamp's own model): what the compile put on it, and no more.
const kMapLitFace = -5;
// A face the light knows nothing of (no sheet, a mover past the bodies a frame holds).
const kLostLight = 0.2;
// A glowing texel's own light, times its colour as painted.
const kLivingGlow = 1.5;
// The power a shown value is linear light by (living.cpp's kShown).
const kShownPower = 2.2;

struct LivingPlace {
  @location(12) cell: vec2f,
  @location(13) box: vec4i,
};
struct LivingIo {
  @invariant @builtin(position) clip: vec4f,
  @location(0) world: vec3f,
  @location(1) st: vec2f,
#if !walls
  @location(2) lm: vec2f,
#endif
  @location(3) nrm: vec3f,
  @location(4) @interpolate(flat) rect: vec4f,
  @location(5) @interpolate(flat) kind: u32,
#if !walls
  @location(7) @interpolate(flat) styles: u32,
  // A brush model's (bsp_living.cpp's mover_word): its body's number (-1: none), how much it is at
  // rest, and how much of its own lightmap holds where it is, 0..1.
  @location(9) @interpolate(flat) mover: vec3f,
#endif
  @location(8) highlight: f32,
  @location(12) cell: vec2f,
  @location(13) @interpolate(flat) box: vec4i,
};

@vertex
fn vs_living(v: VsIn, place: LivingPlace, @builtin(vertex_index) vi: u32,
             @builtin(instance_index) own: u32) -> LivingIo {
  // A curve's own vertices are numbered apart from the map's, which say what moves: they stay.
  var o = vs_modern_of(v, select(vi, 0u, own != 0u));
  let box = place.box;
#if walls
  if (mover_row != 0u || box.w == kCurveFace || box.w <= kPaintedFace) {
    o.clip = kClippedAway;
  }
  return LivingIo(o.clip, o.world, o.st, o.nrm, o.rect, o.kind, o.highlight, place.cell, box);
#else
  var mover = vec3f(-1.0, 0.0, 1.0);
  if (mover_row != 0u) {
    let word = u32(movers[mover_row].offset.w);
    mover = vec3f(f32(word >> 14u) - 1.0, f32((word >> 7u) & 127u) / 127.0,
                  f32(word & 127u) / 127.0);
  }
  return LivingIo(o.clip, o.world, o.st, o.lm, o.nrm, o.rect, o.kind, o.styles, mover,
                  o.highlight, place.cell, box);
#endif
}

#if !walls
// A bump on a brush model, whose light has no way of its own: brighter leaning up, darker down.
fn mover_lean(face: vec3f, n: vec3f) -> f32 {
  return clamp(1.0 + 0.6 * (n.y - face.y) - 0.5 * (1.0 - dot(face, n)), 0.4, 1.6);
}

#endif

// Light `e` as `lit_face` takes it, which lays what a material adds to its face (`finish_lit`): what
// it then shows is the colour times `e`, as the face's own is here.
fn painted_light(e: vec3f) -> vec3f {
  if (bsp.faces.w == 0.0) {
    return e;
  }
  let l = linear_to_srgb(max(e, vec3f(0.0))) / abs(bsp.faces.w);
  let lift = min(max(l.r, max(l.g, l.b)) / max(dot(l, kLuma), 1e-4), kColourLift);
  return l / select(1.0, max(lift, 1.0), bsp.faces.w < 0.0);
}

#if !walls
struct MoverLights {
  still: vec3f,        // the room's light and the map's lamps'
  guests: RelightSum,  // the moment's lights
}

fn mover_lights(k: u32, s: Surface, at: vec3f, face: vec3f, n: vec3f, v: vec3f,
                turn: f32) -> MoverLights {
  let b = relight.bodies[k];
  let high = clamp((at.y - b.place.x) * b.place.y, -1.0, 1.0);
  var still = RelightSum(relight_room(b, n), vec3f());
  var guests = RelightSum(vec3f(), vec3f());
  for (var i = 0u; i < 4u; i++) {
    let who = b.lamps[i];
    if (who == 0xffffu) {
      continue;
    }
    let three = unpack4x8unorm(b.seen[i]);
    let seen = mix(three.y, select(three.z, three.x, high < 0.0), abs(high));
    if (who < relight.info.z) {
      relight_lamp(&still, relight_lamps[who], seen * b.place.z, s, at, face, vec3f(), n, v,
                   turn);
    } else {
      relight_lamp(&guests, relight.guests[(who - relight.info.z) & 15u], seen, s, at, face, vec3f(), n,
                   v, turn);
    }
  }
  return MoverLights(still.diffuse, guests);
}
#endif

@fragment
fn fs_living(io: LivingIo) -> FsOut {
  let in = modern_frag(ModernIo(io.clip, io.world, io.st, vec2f(), io.nrm, io.rect, io.kind,
                                vec2f(-1.0), 0u, io.highlight));
  if (left_out(in, own_alpha(in), false)) {
    discard;
  }
  let f = modern_face(in);
  if (f.done) {
    return modern_fogged(in, f.out);
  }
  let v = -f.k.eye_dir;
  var s = matte(f.albedo);
  // Where no enhanced surface says, a painted texture's shine and roughness are a dry stone's.
  // A dark, rough stone shines less than a pale one: no grey veil over it.
  s.spec = 0.3 * saturate(dot(f.albedo, vec3f(3.6, 7.2, 1.2)));
  s.rough = 0.75;
  var n = f.nm;
  if (f.relief) {
    s.rough = clamp(f.gloss_rough, 0.05, 1.0);
  } else {
    n = relief_normal(f.ng, f.st, in.rect, f.k.lod, f.k.dx, f.k.dy, f.k.dpx, f.k.dpy,
                      bsp.info4.x);
  }
#if !walls
  if (io.box.w == kPaintedFace) {
    return modern_fogged(in, compose_modern(in, f, vec3f(1.0),
                                            f.albedo * (kLivingGlow * f.glow * f.k.white)));
  }
#endif
  let turn = fract(52.9829189 * fract(dot(in.clip.xy, vec2f(0.06711056, 0.00583715))));
  var sum = RelightSum(vec3f(kLostLight), vec3f());
#if walls
  if (io.box.w >= 0) {
    sum = relight_surface(RelightPlace(io.cell, io.box), s, in.world, f.ng, n, v, turn);
  }
#else
  let rests = select(0.0, io.mover.y, io.box.w >= 0);
  if (rests < 1.0) {
    // What the map's compile put on it where it was built, its bumps shaded by the way they lean,
    // never less than the walls beside it get here, and the moment's lights.
    sum = RelightSum(pow(lightmap(io.lm, io.styles), vec3f(kShownPower)) * mover_lean(f.ng, n),
                     vec3f());
    if (io.mover.x >= 0.0) {
      let lit = mover_lights(u32(io.mover.x), s, in.world, f.ng, n, v, turn);
      sum = RelightSum(max(sum.diffuse * io.mover.z, lit.still) + lit.guests.diffuse, lit.guests.specular);
    }
    sum = relight_eye(sum);
  }
  if (rests > 0.0) {
    let still = relight_surface(RelightPlace(io.cell, io.box), s, in.world, f.ng, n, v, turn);
    sum = RelightSum(mix(sum.diffuse, still.diffuse, rests), mix(sum.specular, still.specular, rests));
  }
#endif
  // A lamp's shine along the wall or ceiling it hangs on is a pale patch with no hue of the face's:
  // rough paint seen from low down hides it in its own bumps. A floor keeps its shine.
  sum.specular *= max(smoothstep(0.3, 1.0, dot(v, f.ng)), f.ng.y);
  let shown = relight.sizes_c.z * white_luminance();
  let e = sum.diffuse * f.cavity;
  var c = (f.albedo * e + sum.specular) * shown + f.albedo * (kLivingGlow * f.glow * f.k.white);
  c += room_in_face(in.world, f.ng, f.k.eye_dir, f.gloss_rough, f.relief, (in.marks & 8u) != 0u);
#if !dull
  c += finish_lit(in, f, painted_light(e * relight.sizes_c.z / bsp.info2.w)) * f.k.white;
#endif
  var out = f.out;
  out.colour = vec4f(c, 1.0);
  // A pixel whose light came out not a number or past a half float: black (compose_modern's guard).
  let bits = bitcast<vec3u>(c) & vec3u(0x7f800000u);
  if (any(bits == vec3u(0x7f800000u)) || any(abs(c) > vec3f(6e4))) {
    out.colour = vec4f(0.0, 0.0, 0.0, 1.0);
  }
  return modern_fogged(in, out);
}
