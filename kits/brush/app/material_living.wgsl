// A STAGE UNDER THE LIVING LIGHT (material_living.hpp): a mesh that stands in the map as one of the
// living light's figures (render/relight.hpp) has the stages the game lit from its light grid lit at
// the pixel instead, by the lamps that reach it, each with its shadow, and the room's light from six
// ways: as the engine's own models are (render/morph.wgsl).
//
// ge:summary WGSL library: a mesh's lit stage under the living light, plain or by its maps
// ge:keywords material living-light figure_light relight_body lamps item figure held-gun wgsl
// ge:skill brush render
// ge:test tests/brush_material_living_test.cpp

#if living
// Metres a map unit.
const kMapM = 0.025;

// Figure `who`'s light off the stage's `paint` (a display value) at the pixel, 1 the frame's white.
// `made`: `feel` holds its normal, roughness and metalness and `occ` its occlusion
// (material_surface.wgsl); else it is plain paint. The figure's number is the draw's, so the four
// pixels the slopes are taken over are on one.
@diagnostic(off, derivative_uniformity)
fn figure_light(in: VertexOut, who: u32, paint: vec3f, occ: f32, feel: vec4f, made: bool) -> vec3f {
  let eye = frame.eye.xzy * kMapM - in.at;
  let v = normalize(eye);
  // A cape or a flag is one sheet seen from both sides: the normal is the side's that is seen.
  let plane = cross(dpdx(in.at), dpdy(in.at));
  var face = normalize(in.way);
  if (dot(face, plane) * dot(plane, eye) < 0.0) {
    face = -face;
  }
  var albedo = as_light(clamp(paint, vec3f(0.0), vec3f(1.0)));
  var ember = vec3f(0.0);
  let burn = records[in.record].burn;
  if (any(burn.xyz > vec3f(0.0))) {
    let burnt = morph_burn(burn, albedo, in.warp_at.xyz, 0.0);
    albedo = burnt.albedo;
    ember = burnt.light;
  }
  let turn = relight_turn(in.clip.xy);
  let shown = relight.sizes_c.z;
#if surface
  if (made) {
    let n = skin_normal(skin_unpack(feel.rg), face, dpdx(in.at), dpdy(in.at), dpdx(in.uv0),
                        dpdy(in.uv0));
    let s = Surface(albedo, skin_rough(feel.b, dpdx(face), dpdy(face)), feel.a, 0.5, 0.0, 0.0);
    var lit = relight_body_lamps(who, s, in.at, face, n, v, turn);
    lit.diffuse += relight_room(relight.bodies[who], n) * ((1.0 - s.metal) * occ);
    lit = relight_eye_to(lit, 1.0);
    let ray = reflect(-v, n);
    let nv = max(dot(n, v), 1e-4);
    let room = relight_room(relight.bodies[who], ray) * env_brdf(surface_f0(s), s.rough, nv) *
               (skin_seen(occ, s.rough, nv, ray, face) * mix(kPlainRoom, 1.0, s.metal));
    return (albedo * lit.diffuse + lit.specular + room) * shown + ember;
  }
#endif
  var s = matte(albedo);
  s.rough = kFigureRough;
  s.spec = kFigureSpec * paint_gleam(albedo);
  let lit = relight_body(who, s, in.at, face, v, turn);
  return (albedo * lit.diffuse + lit.specular) * shown + ember;
}
#endif
