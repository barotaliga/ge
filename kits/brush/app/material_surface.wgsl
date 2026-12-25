// A STAGE LIT AS WHAT IT IS MADE OF (material_surface.hpp): the stage's picture with its normal,
// occlusion, roughness and metalness, under the light grid's light where the mesh stands.
//
// - THE DIFFUSE LIGHT is summed as the classic picture sums it a vertex, in display values, on the
//   pixel's own normal and dimmed in the corners by the occlusion: at a glance the mesh is as
//   bright as its neighbours in the game's own stages.
// - THE SHINE is worked out in light: a GGX highlight of the way the light comes from, and the room
//   mirrored, which here is the light from all round, brighter overhead and toward that way.
//
// ge:summary WGSL library: a material stage lit per pixel by its normal, roughness and metal
// ge:keywords material surface normal-map ggx highlight room-reflection grid-light metal wgsl
// ge:skill brush render
// ge:test tests/brush_material_surface_test.cpp

#include "render/wgsl/skin_material.wgsl"

#if surface
const kPi = 3.14159265;
// A dielectric's reflectance head on: paint, leather, wood.
const kPlainShine = 0.04;
// The share of the one-sided light that the room around sends back from every side.
const kRoomShare = 0.25;
// How much of the mirrored room paint, leather and wood show, by eye: no map here has a room drawn
// for them to mirror, and an even one lies over dark paint like milk.
const kPlainRoom = 0.4;

// The highlight's strength for light square to `l`: Trowbridge-Reitz with Smith's visibility and
// Schlick's Fresnel, n.l included.
fn surface_highlight(f0: vec3f, rough: f32, n: vec3f, v: vec3f, l: vec3f) -> vec3f {
  let nl = dot(n, l);
  if (nl <= 0.0) {
    return vec3f(0.0);
  }
  let nv = max(dot(n, v), 1e-3);
  let h = normalize(l + v);
  let nh = max(dot(n, h), 0.0);
  let a = rough * rough;
  let k = a * 0.5;
  let spread = nh * nh * (a * a - 1.0) + 1.0;
  let lobe = a * a / (kPi * spread * spread);
  let seen = 0.25 / ((nl * (1.0 - k) + k) * (nv * (1.0 - k) + k));
  let grazing = pow(1.0 - clamp(dot(v, h), 0.0, 1.0), 5.0);
  return (f0 + (1.0 - f0) * grazing) * (lobe * seen * nl);
}

// A display value's light, at most white and its hue kept: a grid's light is often past white,
// where the classic picture stops, and a highlight of it would bleach the whole mesh.
fn held_light(c: vec3f) -> vec3f {
  return as_light(c / max(max(c.r, max(c.g, c.b)), 1.0));
}

// `look`: the stage's texel, its alpha the occlusion; `feel`: the normal's x and y, the roughness
// and the metalness. The stage's colour, a display value before the frame's brightening.
// Every pixel of a draw takes this way or none does, so the derivatives are whole.
@diagnostic(off, derivative_uniformity)
fn surface_colour(in: VertexOut, look: vec4f, feel: vec4f) -> vec3f {
  let at = in.warp_at.xyz;  // the mesh's own frame, m
  let face = normalize(in.nrm);
  let n = skin_normal(skin_unpack(feel.rg), face, dpdx(at), dpdy(at), dpdx(in.uv0), dpdy(in.uv0));
  let rough = skin_rough(feel.b, dpdx(face), dpdy(face));
  let occ = look.a;
  let v = normalize(records[in.record].eye.xyz * records[in.record].warp_from.w - at);
  let l = records[in.record].morph.toward.xyz;
  let even = records[in.record].morph.ambient.xyz / 255.0;
  let way = max(records[in.record].morph.directed.xyz / 255.0, vec3f(0.0));

  let lit = look.rgb * min(even * occ + way * max(dot(n, l), 0.0), vec3f(1.0));
  let gain = frame.over.y;
  let f0 = mix(vec3f(kPlainShine), as_light(look.rgb), feel.a);
  let nv = max(dot(n, v), 1e-3);
  let sun = held_light(way * gain);
  // None of the highlight from behind the smooth surface, whatever the fine normal says.
  let over = clamp(1.0 + 4.0 * dot(face, l), 0.0, 1.0);
  let ray = reflect(-v, n);
  let room = (held_light(even * gain) + sun * (kRoomShare * (1.0 + dot(ray, l)))) *
             room_shape(dot(records[in.record].place[2].xyz, ray), rough);
  let edge = max(vec3f(1.0 - rough), f0) - f0;
  let mirrored = (f0 + edge * pow(1.0 - nv, 5.0)) * skin_seen(occ, rough, nv, ray, face) *
                 mix(kPlainRoom, 1.0, feel.a);
  let light = as_light(min(lit * gain, vec3f(1.0))) * (1.0 - feel.a) +
              sun * (kPi * over) * surface_highlight(f0, rough, n, v, l) + room * mirrored;
  return as_display(light) / gain;
}
#endif
