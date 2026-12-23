// THE MOMENT'S LIGHT ON A GAS ALREADY IN THE AIR (render/view.hpp's `GasLights`): what a blast, a
// muzzle's flash or a passing rocket sheds on smoke born before it. Worked out in the vertex
// stage, a puff or a length of trail at a time; with no light this frame nothing is.
//
// - `gas_light(at, wide, a, b)`: the light one lamp (its two rows) sheds at `at`, whites, softened
//   over a gas `wide` m across, so a flash inside a puff fills it and never blows it out.
//
// ge:summary A passing flash's light on smoke that already hangs in the air
// ge:keywords gas-lights gas_light smoke muzzle-flash blast-light puff trail relit
// ge:skill render

fn gas_light(at: vec3f, wide: f32, a: vec4f, b: vec4f) -> vec3f {
  let to = a.xyz - at;
  let d2 = dot(to, to);
  // Gone at its reach (b.w: one over its square), smoothly: engine/bake's fall-off.
  let q = d2 * b.w;
  let w = max(1.0 - q * q, 0.0);
  return b.rgb * (w * w / (d2 + max(a.w, 0.25 * wide * wide)));
}
