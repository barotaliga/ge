// The living fog's records as the GPU holds them (render/living_fog.cpp writes them).
//
// ge:summary The living fog's GPU records: its frame block and a cell of the air
// ge:keywords living-fog wgsl types FogAir AirCell air-field
// ge:skill render
struct FogAir {
  grid: vec4u,   // froxels across, down, slices; the guests, by place
  volume: vec4u, // the volume across, down, the areas' slices before these; the frame's turn (0..3)
  look: vec4f,   // range (m), the history's share, this frame's depth in a slice (0..1), `live`
  law: vec4f,    // FlatFog's density (1/m), bias, alpha; one froxel's width a metre out
  tint: vec4f,   // the fog's own tint, of the lamps' and the rooms' light
  sky_tint: vec4f, // and of the sky's, times what lifts the sky as shown
  nudge: vec4f,  // this frame's place in a froxel, across and down (-0.5..0.5); how much banks thicken and thin it (0..1);
                 // how deep it lies over the eye (m)
  air_lo: vec4f, // the air's low corner (world m), its cell (m)
  air_n: vec4u,  // its cells each way; 1 with a map's air
  bank: vec4f,   // the banks' drift (tiles), one over their tile (1/m)
}

// relight/air.hpp's AirCell.
struct AirCell {
  lamps: array<u32, 3>,  // two a word, 0xffff none
  seen: u32,             // the first four lamps' shares
  more: u32,             // the last two's; the open sky's share; 0 in solid, 1 lent, 255 open
  wall_a: u32,           // to the walls toward -x +x -y +y, 1/64 cells
  wall_b: u32,           // toward -z +z
  room: u32,             // the room's light, rgb9e5
  room_way: u32,
  sky_way: u32,
}

// Where a cell keeps whether its ray `ray` of three reaches guest `g`: which of its two words, and
// the bit.
fn view_bit(g: u32, ray: u32) -> vec2u {
  return vec2u(g / 10u, 1u << (3u * (g % 10u) + ray));
}
