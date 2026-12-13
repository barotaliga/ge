// EVERY PICTURE A 46 MAP'S FRAME HOLDS, AS A SHEET (kits/brush/app/material_sheet.hpp): a cell
// an instance, the picture bound for it drawn over its rectangle, or black.
//
// ge:summary The sheet of a 46 map's pictures: a cell an instance, its picture or black
// ge:keywords material sheet r_showimages show-images pictures debug-view
// ge:skill brush render

struct Cell {
  rect: vec4f,  // left, top, right, bottom in clip space
  tint: vec4f,  // x: the share of the picture's colour shown
}

@group(0) @binding(0) var<storage, read> cells: array<Cell>;
@group(1) @binding(0) var picture: texture_2d<f32>;
@group(1) @binding(1) var picture_sampler: sampler;

struct Corner {
  @builtin(position) position: vec4f,
  @location(0) uv: vec2f,
  @location(1) @interpolate(flat) tint: f32,
}

@vertex
fn vs_main(@builtin(vertex_index) i: u32, @builtin(instance_index) n: u32) -> Corner {
  let corner = array<vec2f, 6>(vec2f(0.0, 0.0), vec2f(1.0, 0.0), vec2f(1.0, 1.0),
                               vec2f(0.0, 0.0), vec2f(1.0, 1.0), vec2f(0.0, 1.0))[i];
  let cell = cells[n];
  var out: Corner;
  out.position = vec4f(mix(cell.rect.x, cell.rect.z, corner.x),
                       mix(cell.rect.y, cell.rect.w, corner.y), 0.0, 1.0);
  out.uv = corner;
  out.tint = cell.tint.x;
  return out;
}

@fragment
fn fs_main(in: Corner) -> @location(0) vec4f {
  let seen = textureSampleLevel(picture, picture_sampler, in.uv, 0.0).rgb;
  return vec4f(seen * in.tint, 1.0);
}
