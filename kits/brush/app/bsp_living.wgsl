// THE MAP LIT LIVE (bsp_living.hpp): the end of bsp.wgsl, the solid faces of the modern look lit
// by the living light (render/wgsl/relight.wgsl) in place of a lightmap. A face carries its sheet
// (RelightPlace). A brush model that moves (a door, a lift) keeps its own lightmap: no sheet lies
// on what moves, and its middle, between the jambs it closes on, sees none of the light its sides
// do. The moment's lights fall on it by the body its row of `movers` names.
//
// Only these entries reach any of it, so no other look's shader holds a word of it, and these hold
// nothing of the rebake, the cubes or the figures' own pass.
//
// ge:summary The brush world's faces lit by the living light: vs_living, fs_living, a mover's body
// ge:keywords bsp brush relight living-light vs_living fs_living world-shader mover-body bump
// ge:skill brush render

// A face's `box.w` in the living light's second vertex buffer: its sheet's first entry, kNoSheet a
// face with none, kMoverFace a brush model's (`box.x` the model).
const kMoverFace = -2;
// A curved face's, in the draw of the whole world: its triangles lie on a sheet each, which no
// shared vertex can say, so they are drawn after it from vertices of their own (instance 1).
const kCurveFace = -3;
// A face its map's material lights full (no lightmap in it: a coil, a sign): drawn as painted.
const kPaintedFace = -4;
// A face the light knows nothing of (no sheet, a mover past the bodies a frame holds).
const kLostLight = 0.2;
// A painted texture's roughness and shine where no enhanced surface says: a dry stone's.
const kPaintedRough = 0.75;
const kPaintedSpec = 0.3;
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
  @location(2) lm: vec2f,
  @location(3) nrm: vec3f,
  @location(4) @interpolate(flat) rect: vec4f,
  @location(5) @interpolate(flat) kind: u32,
  @location(7) @interpolate(flat) styles: u32,
  @location(8) highlight: f32,
  @location(12) cell: vec2f,
  @location(13) @interpolate(flat) box: vec4i,
};

@vertex
fn vs_living(v: VsIn, place: LivingPlace, @builtin(vertex_index) vi: u32,
             @builtin(instance_index) own: u32) -> LivingIo {
  // A curve's own vertices are numbered apart from the map's, which say what moves: they stay.
  var o = vs_modern_of(v, select(vi, 0u, own != 0u));
  var box = place.box;
  if (box.w == kCurveFace) {
    o.clip = kClippedAway;
  }
  if (box.w == kMoverFace) {
    box.x = i32(movers[u32(box.x)].offset.w) - 1;
  }
  return LivingIo(o.clip, o.world, o.st, o.lm, o.nrm, o.rect, o.kind, o.styles, o.highlight, place.cell, box);
}

// A bump on a brush model, whose light has no way of its own: brighter leaning up, darker down.
fn mover_lean(face: vec3f, n: vec3f) -> f32 {
  return clamp(1.0 + 0.6 * (n.y - face.y) - 0.5 * (1.0 - dot(face, n)), 0.4, 1.6);
}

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
  // A dark, rough stone shines less than a pale one: no grey veil over it.
  s.spec = kPaintedSpec * clamp(dot(f.albedo, vec3f(0.3, 0.6, 0.1)) * 12.0, 0.0, 1.0);
  s.rough = kPaintedRough;
  var n = f.nm;
  if (f.relief) {
    s.rough = clamp(f.gloss_rough, 0.05, 1.0);
  } else {
    n = relief_normal(f.ng, f.st, in.rect, f.k.lod, f.k.dx, f.k.dy, f.k.dpx, f.k.dpy,
                      bsp.info4.x);
  }
  if (io.box.w == kPaintedFace) {
    return modern_fogged(in, compose_modern(in, f, vec3f(1.0),
                                            f.albedo * (kLivingGlow * f.glow * f.k.white)));
  }
  let turn = fract(52.9829189 * fract(dot(in.clip.xy, vec2f(0.06711056, 0.00583715))));
  var sum = RelightSum(vec3f(kLostLight), vec3f());
  if (io.box.w >= 0) {
    sum = relight_surface(RelightPlace(io.cell, io.box), s, in.world, f.ng, n, v, turn);
  } else if (io.box.w == kMoverFace) {
    // What the map's compile put on it where it was built, its bumps shaded by the way they lean,
    // never less than the room before it gives the walls beside it, and the moment's lights.
    sum = RelightSum(pow(lightmap(io.lm, io.styles), vec3f(kShownPower)) * mover_lean(f.ng, n),
                     vec3f());
    if (io.box.x >= 0) {
      sum.diffuse = max(sum.diffuse, relight_room(relight.bodies[u32(io.box.x)], n));
      let guests = relight_body_lamps(u32(io.box.x), s, in.world, f.ng, n, v, turn);
      sum = RelightSum(sum.diffuse + guests.diffuse, guests.specular);
    }
    sum = relight_eye(sum);
  }
  let shown = relight.sizes_c.z * white_luminance();
  let e = sum.diffuse * f.cavity;
  var c = (f.albedo * e + sum.specular) * shown + f.albedo * (kLivingGlow * f.glow * f.k.white);
  c += room_in_face(in.world, f.ng, f.k.eye_dir, f.gloss_rough, f.relief, (in.marks & 8u) != 0u);
#if !dull
  c += finish_lit(in, f, e) * f.k.white;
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
