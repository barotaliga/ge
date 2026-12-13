// A 46 MAP'S FRAME SHOWN AS IT IS MADE (kits/brush/app/material_lines.hpp): the debugging lines
// (triangle edges, normals) laid over the frame in one colour, over everything.
//
// ge:summary The debugging lines over a 46 map's frame: triangle edges and normals, one colour
// ge:keywords material lines r_showtris r_shownormals wireframe normals debug-view
// ge:skill brush render

struct Lines {
  clip: mat4x4f,  // map units to clip space
  colour: vec4f,
}

@group(0) @binding(0) var<uniform> lines: Lines;

@vertex
fn vs_main(@location(0) at: vec3f) -> @builtin(position) vec4f {
  return lines.clip * vec4f(at, 1.0);
}

@fragment
fn fs_main() -> @location(0) vec4f {
  return lines.colour;
}
