// THE ACID'S FIELD, what its step and its readers share (render/slime.hpp).
//
// The field is a torus of kSide x kSide cells of `window.z` metres laid on the world: a point of
// the plan reads the cell its place names, wherever the window stands, so moving the window moves
// nothing in it. Two pictures:
//   flow   r the surface's height over the level (m), g and b its velocity along x and z (m/s), a
//          the pigment with its edges gone (0..1), for the gas
//   stuff  r the reaction (0..: how fiercely it boils), g the froth, b the pigment (0..1, the
//          marbling), a the stain (blood, rust: what it dissolved)

const kSlimeContacts = 24;
const kSlimeBubbles = 16;

struct SlimeStep {
  window: vec4f,  // the window's corner x, z (m), a cell (m), cells a side
  was: vec4f,     // the corner a step before (m), the step (s), the field's clock (s)
  flow: vec4f,    // the waves' speed squared (m^2/s^2), the drag (1/s), the viscosity (m^2/s), stirring (m/s^2)
  fade: vec4f,    // how fast the reaction, the froth and the stain go (1/s); the pigment's renewal (1/s)
  info: vec4f,    // contacts held, 1: laid anew, the froth a reaction throws up (1/s), the pull to rest (1/s)
  at: array<vec4f, 24>,    // x, z (m), radius (m), the push down (m: + a crater, - a mound)
  moved: array<vec4f, 24>,  // vx, vz (m/s), how firmly it drags the stuff along (1/s), its boil (m/s)
  give: array<vec4f, 24>,  // the reaction, froth and stain it adds; 1: once, else a second
}

struct SlimeView {
  window: vec4f,  // the corner x, z (m), a cell (m), cells a side
  info: vec4f,    // bubbles held, the field's clock (s), the reach a frame's reads fade over (m),
                  // the most any of it reacts
  dome: array<vec4f, 16>,  // x, z (m), radius (m), 0..1 how far grown
  skin: array<vec4f, 16>,  // its film's thinness 0..1, s since it burst (< 0: whole), its hash, full radius
}
