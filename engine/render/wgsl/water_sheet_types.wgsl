// THE LIVING SHEET'S UNIFORM AND ITS NUMBERS (render/water_sheet.hpp's `SheetStep`), shared by the
// passes that step a sheet, those that write its pictures and those that throw its light.
//
// ge:summary The water sheet's step uniform, its slabs and its texel helpers in WGSL
// ge:keywords water sheet uniform step slab cascade torus window texel shared
// ge:skill render water

const kN = 256u;          // a slab's texels a side
const kNf = 256.0;
const kSlab = 65536u;     // kN * kN
const kSheetRings = 48u;  // rings set off in one step (render/water_sheet.hpp's)

// A ring to set off: its place in the plan (m), its age at the step's end (s), its volume (m^3);
// its source's size, its shortest wave, a body's crater (m across, 0: none) and depth; its lean (x,
// z), the crater drawn out along it (m), 1 for a sharp edge.
struct SheetRing {
  at: vec4f,
  more: vec4f,
  lean: vec4f,
}

struct SheetStep {
  window: vec4f,  // the centre x, z (world m), the fine texel, the wide texel (m)
  clock: vec4f,   // the sea's clock (s, round kSeaRound), this step's dt, the water's pace, its depth (m)
  was: vec4f,     // the window's centre a step ago (x, z), 0, 0
  loss: vec4f,    // the waves' own damping (1/s), the viscosity (m^2/s), what a wall gives back,
                  // 1 where some of the water lies under a roof (plan_roofs)
  plan: vec4f,    // the walls' map: its corner x, z (world m), its texel (m), 0 no walls,
                  // 1 the map holds them all, 2 a part of them
  rain: vec4f,    // drops a m^2 a second, their mean size (mm), the rain's clock (s), 0
  sea: vec4f,     // the chop's slope variance a unit of ln k, its ln k range (lo, hi), the seed
  wind: vec4f,    // the wind's own: its slope variance a unit of ln k, its range (lo, hi), its heading
  ripple: vec4f,  // the two ripple tiles' texels (m), the stir (rms slope), the stir's clock
  light: vec4f,   // the key light's way down through the water (unit; y < 0), its softness
  lens: array<vec4f, 12>,  // a slice of the net each: texels the light moves a unit of slope, how
                           // many halvings the surface is eased by (water_net.wgsl), the texels
                           // it moves it by the sea's part alone, 1 where the slice is thrown
  info: vec4f,    // rings this step, the walls' pieces, the slabs a step writes (2: no ripples), 0
  rings: array<SheetRing, 48>,
}

const kGravity = 9.80665;
const kTension = 7.28e-5;    // surface tension over density, m^3/s^2
const kSeaRound = 256.0;     // s: every wave of the sea runs a whole number of turns in it

fn texel_of(c: vec2u) -> u32 {
  return (c.y & 255u) * kN + (c.x & 255u);
}

// The world place of texel `c` of a torus of texels `dx` m across, nearest the window's `centre`.
fn torus_place(c: vec2u, dx: f32, centre: vec2f) -> vec2f {
  let side = dx * kNf;
  let p = (vec2f(c) + 0.5) * dx - centre;
  return centre + p - side * round(p / side);
}

// The walls' map at a world place: the way to the nearest wall (x, z, m), how far inside the
// water the place is (m, negative past the wall), 1 where the map holds it.
fn plan_at(map: texture_2d<f32>, p: vec2f) -> vec4f {
  let size = vec2f(textureDimensions(map));
  let q = (p - step.plan.xy) / step.plan.z - 0.5;
  // Past a map that holds every wall there is no water; past one that does not, open water.
  if (step.plan.w < 0.5 || any(q < vec2f(0.0)) || any(q >= size - 1.0)) {
    return vec4f(0.0, 0.0, select(1e3, -1e3, step.plan.w == 1.0), 0.0);
  }
  let i = vec2i(floor(q));
  let f = q - floor(q);
  let a = textureLoad(map, i, 0);
  let b = textureLoad(map, i + vec2i(1, 0), 0);
  let c = textureLoad(map, i + vec2i(0, 1), 0);
  let d = textureLoad(map, i + vec2i(1, 1), 0);
  return vec4f(mix(mix(a, b, f.x), mix(c, d, f.x), f.y).xyz, 1.0);
}

// An integer hash of three words to four numbers from 0 up to 1, the same on every GPU.
fn sheet_hash(a: u32, b: u32, c: u32) -> vec4f {
  var h = vec4u(a, b, c, a ^ (b << 16u)) * 1664525u + 1013904223u;
  h.x += h.y * h.w;
  h.y += h.z * h.x;
  h.z += h.x * h.y;
  h.w += h.y * h.z;
  h ^= h >> vec4u(16u);
  h.x += h.y * h.w;
  h.y += h.z * h.x;
  h.z += h.x * h.y;
  h.w += h.y * h.z;
  return vec4f(h >> vec4u(8u)) * (1.0 / 16777216.0);
}

// A sheet's pictures, `kSheetLayers` layers of the sheets' texture one after another: the fine
// scale's slopes (whole x, z, the sea's alone x, z), the wide one's (the height, the slopes, how
// far inside the walls it is), the
// ripples' two tiles' slopes (the rain's rings on the second), the wide sea's slopes alone (and the
// water's roofs, render/water_plan.hpp), then
// the light net's twelve slices (render/wgsl/water_net_slices.wgsl) four to a layer, then the same
// of the sea alone from the first mip on, for past the window.
const kSheetLayers = 10u;
const kLayerFine = 0u;
const kLayerWide = 1u;
const kLayerRipple = 2u;
const kLayerSea = 3u;
const kLayerNet = 4u;
const kLayerFar = 7u;
