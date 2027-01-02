// PALETTE LIGHT in a shader (render/palette_light.hpp's twins) and the palette frame's own block: the
// eye, the light table, the rules. Included by every shader that draws into a palette frame.

struct PaletteView {
  view_proj: mat4x4f,  // from the eye, m
  eye: vec4f,
  look: vec4f,         // the way the eye looks, unit
  info: vec4u,         // width, height, the view's one row + 1 (0: none), the palette shown
  show: vec4u,         // the light table's rows
}
struct PaletteRule {
  lights: u32,
  steps: u32,
  first: u32,    // where its rows begin, bytes into `bytes`
  inverse: u32,
  scale: f32,
  pad0: u32,
  pad1: u32,
  pad2: u32,
}
struct PaletteTables {
  rules: array<PaletteRule, 4>,
  bytes: array<u32>,  // the light table, 256 a row, then the rules' rows
}

@group(0) @binding(0) var<uniform> pv: PaletteView;
@group(0) @binding(1) var<storage, read> tables: PaletteTables;

fn table_byte(at: u32) -> u32 {
  return (tables.bytes[at >> 2u] >> ((at & 3u) * 8u)) & 0xFFu;
}

fn light_row(rule: u32, light: u32, distance_m: f32) -> u32 {
  let r = tables.rules[rule & 3u];
  let d = max(distance_m, 1e-4);
  let step = select(r.scale * d, r.scale / d, r.inverse != 0u);
  return table_byte(r.first + min(light, r.lights - 1u) * r.steps + u32(min(step, f32(r.steps - 1u))));
}

fn lit_number(row: u32, number: u32) -> u32 {
  if (row >= pv.show.x) {
    return number;
  }
  return table_byte(row * 256u + number);
}

// The number drawn for `number`: through the view's one row, else the draw's (`row` its row + 1),
// else the rule's.
fn seen_number(number: u32, rule: u32, light: u32, row: u32, distance_m: f32) -> u32 {
  if (pv.info.z != 0u) {
    return lit_number(pv.info.z - 1u, number);
  }
  if (row != 0u) {
    return lit_number(row - 1u, number);
  }
  return lit_number(light_row(rule, light, distance_m), number);
}
