// A CLASSIC BSP MAP DRAWN (bsp_draw.hpp): its surfaces with their textures (the atlas, wrapped
// in each texture's rectangle: point-sampled at the footprint's mip in classic (unless
// `classic_filtered`) or v2's crisp mode, else filtered by hand, bilinear, between mips, up to four
// taps along a slant, as an atlas cannot wrap a sampler's filter; cut where the cover says
// see-through) and either the map's own LIGHTMAPS or REAL-TIME LIGHTS.
//
// - MODE 0, CLASSIC: the textures times the lightmaps (a luxel of 128 is the texture as it is),
//   the liquids drawn as their own warped textures, unlit, and the sky faces as two scrolling
//   layers of the sky texture.
// - MODE 1, V2: the liquids are not drawn here (our water, lava and slime bodies are), and the sky
//   faces write a MASK the fix-up pass turns into the cleared depth, so our sky and clouds fill
//   them (or, `info4.y` 1, draw the pack's scrolling sky as the classic does). Lit by the
//   lightmaps (`info.y` 0) or by the lights (`info.y` 1): every point light's
//   inverse square under a window that closes at its reach, its shadow from a cube of depth
//   (the nearest lights'), the sun through the sky faces with its own shadow map, the sky's light
//   by how open a point is to the zenith (a second map from straight overhead), a floor of
//   ambient light, and the texels that glow.
//
// THE RELIEF (v2, `info5.z` its strength: a scene with classic-enhance's maps, `surface`): each
// texel's own normal (tangent space, put on the face by its texture coordinates' world gradients,
// so no tangents are stored) lights it under the point lights, the sun and the sky; its roughness
// gives every point light a highlight (GGX, `info4.w` its strength); and its height is a depth (`info5.w` m)
// the texture is marched into along the eye's ray (parallax occlusion, within `info4.z` m of the
// eye) and a shade in its crevices on the room's light.
//
// A light's strength is in the lightmap's units (1: a white face in the open day, so the map's
// balance holds at any hour) or, for a glowing liquid's, physical (cd); `colour.w` says which.
//
// ge:summary A classic BSP map drawn: atlas textures, lightmaps or real-time lights, the sky mask
// ge:keywords bsp brush render atlas mip lightmap point-light cube-shadow sun-shadow zenith
// ge:keywords openness sky-mask classic v2 warp fullbright
// ge:keywords relief normal-map parallax-occlusion pom height-map roughness specular ggx
// ge:keywords cover cut-out alpha fence see-through
// ge:keywords entry-point pipeline-a-look fs_lit fs_modern fs_gl fs_soft shader-cut
// ge:skill bsp render
#include "render/wgsl/frame.wgsl"
#include "render/wgsl/capsules.wgsl"
#include "render/wgsl/mirror.wgsl"
#include "render/wgsl/room_probe.wgsl"
#include "render/wgsl/trace.wgsl"
#include "render/wgsl/through_water.wgsl"
#include "render/wgsl/relight.wgsl"
#include "render/wgsl/relight_body.wgsl"

// r_virtual_textures (atlas_pages.hpp): the atlas's texels read through its streamed pages, whose
// shader text (render/wgsl/virtual_texture.wgsl at group 3) the world adds after this one.
#feature vt
// r_raytrace (Options::raytrace): the shadows, reflections and bounce traced through the map's tree
// (group 1). Only the set of pipelines a traced frame is drawn through holds the walks: their
// stacks cost every pixel of a shader that holds them, taken or not (docs/perf.md).
#feature rays
#set rays = rays
// The modern look's solid faces, drawn apart from every other kind (bsp_draw.hpp's `p_solid`): the
// set's text has no sky, liquid or teleporter in it; with `clear`, a frame with no fog in it
// (Options::clear_air), no fog either; with `dull`, a map with no polished material in it
// (kKindFinish), no finish. The living light's (bsp_living.wgsl) come twice: with `walls` the faces
// that stay, without it those of brush models and the painted ones, drawn after them.
#feature solid
#feature clear
#feature dull
#feature walls
#set solid = solid
#set solid_clear = solid clear
#set solid_dull = solid dull
#set solid_dull_clear = solid dull clear
#set walls = solid walls
#set walls_clear = solid clear walls
#set walls_dull = solid dull walls
#set walls_dull_clear = solid dull clear walls

// WHAT EACH ENTRY MAY REACH, bytes of this text (`ge shader sizes`; make shaders-check holds
// them): about an eighth over what each reached when its line was written. An entry past its
// line grew: see that the growth is its own look's, then move the line. A look added to this
// shader moves no other look's line.
#budget vs_modern 6400
#budget vs_baked 6600
#budget vs_live 6600
#budget fs_lit 60300
#budget fs_modern 62000
#budget fs_modern_sky 47000
#budget fs_modern_plain 40000
#budget fs_over_modern 26800
#budget vs_gl 6800
#budget fs_gl 23300
#budget fs_over_gl 24300
#budget vs_soft 5900
#budget fs_soft 25800
#budget fs_over_soft 28600
#budget fs_ids 600
#budget fs_ids_over 1400
#budget fs_figure_at 8100
#budget fs_view_depth 5300
#budget vs_figures 300
#budget fs_figures 20600
#budget fs_figures_dry 20600
#budget fs_figures_half 19700
#budget fs_figures_half_dry 19700
#budget fs_rays 14000
#budget vs_living 6800
#budget fs_living 53500

struct Bsp {
  // mode (0 classic, 1 v2), lighting (0 lightmaps, 1 lights, 2 rebaked), lights, ambient
  info: vec4f,
  // time s, the cube face's size, the ortho map's size, the brightness
  info2: vec4f,
  // the classic sky texture's rectangle
  sky: vec4f,
  // v2's soft floor of light (minlight), the baked light's share as bounce (negative: the
  // rebake's bounce in its place, the share where the rebake has none), the sky's light
  // (r_skylight: the sun's and the open sky's in the rooms), the textures filtered (1) or crisp (0)
  info3: vec4f,
  // the bump's depth from the textures' luminance, m (r_bump); the pack's sky; the parallax's
  // reach, m; the relief's highlights' strength
  info4: vec4f,
  // the sky faces' pixels times these (bsp_fix.wgsl's veil); w the light a stage drawn at its full
  // colour shows at, the lightmaps' units (draw_data.hpp's Scene::full_light, Options::unlit)
  veil: vec4f,
  // x the glowing texels' share under the real-time lights (Options::glow); y 1 r_raytrace on, z
  // its rays a light, w the bodies in ray_bodies
  glow: vec4f,
  // the sun's map and the zenith's
  ortho: array<Job, 2>,
  // a lightmap layer's height in the atlas's uv, the layers, the relief's strength (0 off), the
  // parallax's depth, m
  info5: vec4f,
  // the light grid's corner, world m; its cell, m (0: no grid this frame)
  grid: vec4f,
  // the 64 light styles' levels now, four a vector
  styles: array<vec4f, 16>,
  // the moving casters as capsules (bsp_draw.hpp's kShadowCapsules): x how many, y 1 for the
  // casters' cubes' hard edges, z a second view's shadows (Options::view_shadows), w the share
  // of the bounce a figure's shadow dims (Options::fill_shadows); then each one's two ends, the
  // radius in the first's w
  capsule_info: vec4f,
  capsules: array<vec4f, 8>,
  // the moving casters along the sun: their atlas's last row's first tile (info.z 1: drawn)
  sun_caster: Job,
  // the map's sky box: x on (1), y half a texel in a face's own 0..1; z's bits: 1 its faces in the
  // game's palette read (the software look), 2 the sky stands behind all else (Options::sky_behind);
  // w the reflections' strength (Options::reflections, 0 none)
  sky_box: vec4f,
  // how opaque each liquid is (water, slime, lava, a teleporter's face): under 1, its faces are
  // drawn in the see-through pass (`fs_over_*`), a warped face not named for one as water
  liquid_alpha: vec4f,
  // the flat colours (Options::flat_walls and kin): rgb linear, w 1 on; the walls', the floors'
  // and the sky's (w -1: in a coarse view alone, `flat_sky`; -2: that, and
  // a sky played over the frame hides nothing behind it, `sky_set_back`)
  flat_wall: vec4f,
  flat_floor: vec4f,
  fast_sky: vec4f,
  // the sky box's turn this frame: the rows of the matrix that turns a direction back into the box;
  // the first row's w the GL look's wave clock, the second's the ripple's most, the third's 1 for
  // the teleporters' faces drawn as their warped pictures (r_teleports 0)
  sky_turn: array<vec4f, 3>,
  // the textures' detail: x the mip they are drawn from at the nearest (r_picmip), y 1 for every
  // solid face as painted (r_fullbright), 2 as under a white lightmap (Options::unlit), z 1 for a
  // level seen from above (Options::from_above: a face seen from behind left out), w 1 for the
  // figures' shadows on the lightmaps (Options::lightmap_shadows)
  detail: vec4f,
  // the classic look's light: x its scale (Options::classic_light: 1 the lightmap's 128 shows a
  // texel as painted, 255 twice as bright), y the light added to every luxel (Options::
  // classic_lift, the lightmap's 0 .. 1 units), z the filtered textures' most taps along a slant
  // (Options::anisotropy), w 1 the sky box read sharp (Options::crisp_sky)
  classic: vec4f,
  // the solid faces' textures: x their saturation (1 as painted), y 1 inverted; z the lightmaps'
  // saturation (1 as baked); w the dynamic lights' edge (Options::dlight_falloff: 0 straight to
  // their reach, 1 to 1.28 m short of it, 2 cut off 1.6 m short)
  paint: vec4f,
  // the casters seen from each light with their cube (casters.hpp's caster_cones), four a row of
  // their atlas: an axis and the cosine of its half-angle widened by the search's reach (2: none)
  caster_cones: array<vec4f, 64>,
  // the software look (bsp_draw.hpp's Options::software): x 1 on, y a style letter's share of the
  // 8.8 light, z 1 a luxel's light the brightest of its colours (else their mean), w unused
  soft: vec4f,
  // the GL look (bsp_draw.hpp's Options::gl_*): x the texels' gamma, y the luxels' gain, z their
  // cap (0 none), w flags: 1 no texel lights itself, 2 the mip nearest the footprint alone, 4 the
  // atlas holds the 3D card's own mips, 8 the liquids and the sky are cut on its grid, 16 its
  // textures' sides were stretched to powers of two
  gl: vec4f,
  // the liquids' faces: x 1 each at its own opacity where its map marks one (`own_alpha`), y the GL
  // look's texture prescale an unlit warped or see-through face takes back (0 none), z 1 the
  // see-through faces blended in the display's values, w not 0 the light multiplied in the
  // display's values under v2 (Options::painted_light): the light's gain (painted_gain), negative
  // for a luxel shown at its brightest colour's level (Options::software_brightest)
  faces: vec4f,
  // r_raytrace's moving bodies (GpuBsp::ray_bodies): each capsule's two ends, the radius in the
  // first's w; how many in glow.w
  ray_bodies: array<vec4f, 32>,
  // r_raytrace 3's bounce points (GpuBsp::bounce): three rows each, the point and its share (w),
  // its wall's normal, the light it took; how many in bounce_info.x; bounce_info.y 1 the map's
  // own light coloured in its lightmaps (a 46 map's), which the rebake keeps; bounce_info.z 1 the
  // rebake's direction carrying the sourced light's gain in its w (light_sources.hpp's
  // fold_source_gain: 128 + 32 log2 of it, a byte); bounce_info.w the sky in real time over the
  // rebaked light, its share (Options::sky_sun; 0 none)
  bounce: array<vec4f, 96>,
  bounce_info: vec4f,
  // The water the lights shine through (bsp_draw.hpp's Options::pools): x how many, then each
  // pool's plan and level (render/wgsl/through_water.wgsl's Pool). pool_info.y: the first of
  // the moment's lights in `lights`, the map's own before it; pool_info.z: 1 when
  // one of them lies in a pool's water; pool_info.w: the lights in `figure_lights`
  pool_info: vec4f,
  pools: array<Pool, kPoolsMost>,
  // r_raytrace's shadows at half resolution (bsp_draw.hpp's BspDraw::rays): for each of the
  // kRaySlots slots (three a row, xyz), 1 when the light in it is the one the slot held last frame
  // where it stood (its history kept), 0 when it is new or moved; [0].w the slots filled this
  // frame, [1].w 1 when the pass ran this frame (traced_half holds it).
  rays_keep: array<vec4f, 2>,
  // The map's lights that throw a figure's shadow this frame, two rows each (pool_info.w of them):
  // the light's place and reach; then its row in `lights`, its casters' cube's row, the nearest a
  // caster comes to it. Theirs alone, so a pixel never walks the frame's other lights for them.
  figure_lights: array<vec4f, 32>,
  // The box those shadows lie in (figure_cells.hpp): its corner; its cells a metre each way. In
  // w, a bit a light: those in a pool's water; those that reach one's.
  figure_corner: vec4f,
  figure_per_m: vec4f,
  // x 1 when a pass after the world's reads the faces' motion (Options::motion_read); y how many
  // lights in `dark` take light away (bsp_draw.hpp's DarkLight), two rows each: the place and reach;
  // what it takes of each colour at its middle, w 1 when it is a pool (`dark_left`).
  after: vec4f,
  dark: array<vec4f, 8>,
};

// A shadow map's camera: an origin, three axes (z the way it looks) and its reach: a point
// light's cube face (`info.x` 0; `o.w` its far) or an orthographic map (`info.x` 1; `o.w` its
// half width, `info.y` its half depth).
struct Job {
  o: vec4f,
  x: vec4f,
  y: vec4f,
  z: vec4f,
  info: vec4f,
};

struct Light {
  // world m; w: its reach, m
  pos: vec4f,
  // its strength (rgb, the flicker in it); w: 1 physical (cd), 0 lightmap units
  colour: vec4f,
  // x: its shadow's first layer (six a light), -1 none; y: its source's size^2, m^2; z: 1 a dynamic
  // light added to the lightmaps (colour its middle's light, pos.w its radius); w: an aimed
  // light's full-light cosine, or for a dynamic light 1 when it adds a share of the face's own
  // (under 0: an aimed one's full-light cosine, negated)
  info: vec4f,
  // xyz: the way an aimed light points; w: its cone's edge's cosine (-2: lit all round)
  spot: vec4f,
  // x: its moving casters' cube's row in their atlas (-1: none); y: its source's radius, m (how
  // soft its shadows are); z: 1 when it throws a figure's shadow (with a row: the share of them
  // shown, 0..1, as they fade in and out); w: the nearest a caster comes to
  // it, m (with a row)
  more: vec4f,
};

@group(2) @binding(0) var<uniform> bsp: Bsp;
@group(2) @binding(1) var atlas: texture_2d<f32>;
@group(2) @binding(2) var light_atlas: texture_2d<f32>;
@group(2) @binding(3) var light_sampler: sampler;
@group(2) @binding(4) var<storage, read> lights: array<Light>;
// The lights' shadow cubes, one a layer, its six sides three across and two down (world_lit).
@group(2) @binding(5) var cubes: texture_depth_2d_array;
@group(2) @binding(6) var shadow_cmp: sampler_comparison;
@group(2) @binding(7) var orthos: texture_depth_2d_array;
@group(2) @binding(8) var rebake_rgb: texture_2d<f32>;
@group(2) @binding(9) var rebake_dir: texture_2d<f32>;
// the animated textures' frames
@group(2) @binding(10) var<storage, read> frames: array<vec4f>;
// The brush models: a run of vertices (first, end), 1 hidden; the offset it is drawn at now and
// its turn about the map's origin before it (a quaternion, x y z w).
struct Mover {
  range: vec4u,
  offset: vec4f,
  rotation: vec4f,
};
// [0] the world's
@group(2) @binding(11) var<storage, read> movers: array<Mover>;
// The textures' relief in the atlas's places: the normal's x and y, the height, the roughness.
@group(2) @binding(12) var surface: texture_2d<f32>;
// the rebake's light bounced alone (rebake.hpp), or a 1 x 1 stand-in
@group(2) @binding(13) var rebake_bounce: texture_2d<f32>;
// how solid each texel is (Scene::cover), or a 1 x 1 stand-in
@group(2) @binding(14) var cover: texture_2d<f32>;
// THE LIGHT GRID (bsp_draw.hpp): each cell's first entry (the last the lists' end), then the
// lists of the lights that can reach the cell, in the lights' order
@group(2) @binding(15) var<storage, read> grid: array<u32>;
// The moving casters' cubes (bsp_draw.hpp's kCasterLights of them): one atlas in layer 0, a light's
// six faces a row, each face as the world's.
@group(2) @binding(16) var caster_cubes: texture_depth_2d_array;
// The map's sky box: six faces in an atlas three wide and two high (draw_data.hpp's
// Scene::sky_box), or a 1 x 1 stand-in unread.
@group(2) @binding(17) var sky_box: texture_2d<f32>;
// The room round the eye (render/room_probe.hpp, r_reflections_probe), or a 1-texel blank cube.
@group(2) @binding(18) var room_probe: texture_cube<f32>;
// The software look's palette indices (draw_data.hpp's Scene::palette_indices: an index / 255 a texel, in
// the atlas's places and mips) and its colourmap (Scene::colormap: 256 wide, row 0 the brightest).
@group(2) @binding(19) var palette_indices: texture_2d<f32>;
@group(2) @binding(20) var colormap: texture_2d<f32>;
// The software look's word a vertex (bsp_draw.hpp's soft_face_mips): its face's level in the low
// two bits, its face's number (from 1) above.
@group(2) @binding(21) var<storage, read> soft_mips: array<u32>;
// The software look's face numbers ("bsp.ids", fs_ids): the number of the face nearest at each
// pixel in r, where that face's run on the row starts in g (bsp_runs.wgsl), or a 1 x 1 blank.
@group(2) @binding(22) var face_ids: texture_2d<f32>;
// THE FIGURES' OWN PASS (bsp_draw.hpp's BspDraw::figure_at): where the figures' shadows over the
// lightmaps are worked out once a pixel, before the faces are shaded. "bsp.figures.at" writes each
// pixel's nearest face (`fs_figure_at`: its view depth, then its flat normal packed, 0 for none;
// `figure_face` reads the point back); "bsp.figures.half" (`fs_figures_half`) writes the light the
// figures hide there (lightmap units) from it at a pixel of each four, "bsp.figures"
// (`fs_figures`) at every pixel, from those where they agree (`figure_hidden` holds them in that
// pass); the faces' pass, tested equal to the first's depth, reads it back (`fs_modern`). A 1 x 1
// blank in the passes that write them.
@group(2) @binding(23) var figure_hidden: texture_2d<f32>;
@group(2) @binding(24) var figure_at: texture_2d<f32>;
// R_RAYTRACE'S SHADOWS AT HALF RESOLUTION ("bsp.rays", `fs_rays`; bsp_draw.hpp's BspDraw::rays):
// a texel for each 2 x 2 of the screen, the share of each of the first kRaySlots traced moving
// lights' sources it sees (`rays_pack`: three bytes a float in x and y), its view depth in z, 1 in
// w where it holds a face. The faces' pass reads it (`traced_half` at 25, `rays_read`); "bsp.rays"
// reads the last frame's (`rays_history` at 22) and the faces' points (`figure_at`). A 1 x 1
// blank elsewhere.
@group(2) @binding(25) var traced_half: texture_2d<f32>;
// bsp_draw.hpp's kGridX, kGridY, kGridZ and kGridCells
const kGridDims = vec3f(32.0, 16.0, 32.0);
const kGridCells = 16384u;

// figure_cells.hpp's kFigureCellsX, Y and Z, and where they start in `grid` (kFigureWordsAt).
const kFigureCellDims = vec3u(32u, 16u, 32u);
const kFigureCellsAt = 81921u;

// The lights of `figure_lights` whose figures could hide something at `p`, a bit each: 0 outside
// the box every such shadow lies in.
fn figure_cell(p: vec3f) -> u32 {
  let c = (p - bsp.figure_corner.xyz) * bsp.figure_per_m.xyz;
  if (any(c < vec3f()) || any(c >= vec3f(kFigureCellDims))) {
    return 0u;
  }
  let i = vec3u(c);
  let at = i.x + kFigureCellDims.x * (i.y + kFigureCellDims.y * i.z);
  return (grid[kFigureCellsAt + (at >> 1u)] >> (16u * (at & 1u))) & 0xffffu;
}

// figure_cells.hpp's kWaySide, and where the lights' ways start in `grid`: after the cells.
const kWaySide = 32u;
const kFigureWaysAt = 90113u;

// Whether a caster could stand between figure light `i` and a point `q` from it, `share` of its
// reach away: one that a search along the way could meet comes nearer the light than that.
fn figure_in_way(i: u32, q: vec3f, share: f32) -> bool {
  let c = cube_uv(q);
  let x = min(vec2u(c.xy * f32(kWaySide)), vec2u(kWaySide - 1u));
  let at = ((i * 6u + u32(c.z)) * kWaySide + x.y) * kWaySide + x.x;
  let nearest = (grid[kFigureWaysAt + (at >> 1u)] >> (16u * (at & 1u))) & 0xffffu;
  return nearest != 0xffffu && share * 65534.0 >= f32(nearest);
}

// The grid's cell `p` lies in, -1 outside it or with no grid.
fn grid_cell(p: vec3f) -> i32 {
  let c = floor((p - bsp.grid.xyz) / bsp.grid.w);
  if (bsp.grid.w > 0.0 && all(c >= vec3f()) && all(c < kGridDims)) {
    return i32(c.x + kGridDims.x * (c.y + kGridDims.y * c.z));
  }
  return -1;
}

// The largest colour the half-float target keeps short of infinity, with a margin.
const kMaxHalf = 60000.0;
// A map unit, m (bsp/map.hpp's kUnitM).
const kUnitM = 0.025;
// THE SEE-THROUGH PASS (bsp_draw.hpp's "bsp.liquids"): the liquids' faces blended over the world
// drawn, by their kind's `bsp.liquid_alpha`, after the fog; a look's `fs_over_*` entry.

const kSolid = 0u;
const kSky = 1u;
const kWater = 2u;
const kSlime = 3u;
const kLava = 4u;
const kWarp = 6u;
const kTele = 7u;
const kGlass = 8u;  // a window: two thirds opaque, drawn as painted
const kGlassThin = 9u;  // one third
const kWarpGlass = 10u;  // a warped face drawn as kWarp, two thirds opaque
const kWarpGlassThin = 11u;  // one third

struct VsIn {
  @location(0) pos: vec3f,
  @location(1) st: vec2f,
  @location(2) lm: vec2f,
  @location(3) nrm: vec3f,
  @location(4) rect: vec4f,
  @location(5) kind: u32,
  @location(6) lm2: vec2f,
  @location(7) styles: u32,
  @location(8) anim: u32,
};

// A FRAGMENT OF A FACE as every look's code reads it. A pipeline passes between its stages only
// what its look reads (`ModernIo`, `GlIo`, `SoftIo` below), so no vertex stage writes a value its
// fragment stage drops; what a look does not pass is 0 here.
struct Frag {
  clip: vec4f,
  world: vec3f,
  st: vec2f,
  lm: vec2f,
  nrm: vec3f,
  rect: vec4f,
  kind: u32,
  lm2: vec2f,
  styles: u32,
  // the software look's word for the face (`soft_mips`): its mip, its number above
  face: u32,
  // the GL look's ripple, worked out at the corner (texels; `gl_ripple`)
  ripple: vec2f,
  // its kind's marks above the kind (draw_data.hpp's kKindFinish, shifted down 8): 1 the texel's
  // alpha is the finish's brightness, not a glow; 2 the face shines; 4 its reflection is lit by
  // the map's light; 8 the face is hard (stone, metal), so traced reflections polish its floor
  // (`room_in_face`); 16 that picture runs along the face; 32 it is mixed over the face's own by
  // the corners' alpha (`blended`); from bit 6 up, its place in `frames` plus 1 (ten bits of it
  // under 32, that alpha above)
  marks: u32,
  // the material's highlight where its face shines (`highlight`), from its corners; where a second
  // picture is mixed over it, the corners' alpha
  highlight: f32,
};

struct ModernIo {
  @invariant @builtin(position) clip: vec4f,  // the figures' pass and the faces' meet depth
  @location(0) world: vec3f,
  @location(1) st: vec2f,
  @location(2) lm: vec2f,
  @location(3) nrm: vec3f,
  @location(4) @interpolate(flat) rect: vec4f,
  @location(5) @interpolate(flat) kind: u32,
  @location(6) lm2: vec2f,
  @location(7) @interpolate(flat) styles: u32,
  @location(8) highlight: f32,
};

struct GlIo {
  @builtin(position) clip: vec4f,
  @location(0) world: vec3f,
  @location(1) st: vec2f,
  @location(2) lm: vec2f,
  @location(3) nrm: vec3f,
  @location(4) @interpolate(flat) rect: vec4f,
  @location(5) @interpolate(flat) kind: u32,
  @location(6) lm2: vec2f,
  @location(7) @interpolate(flat) styles: u32,
  @location(8) ripple: vec2f,
};

struct SoftIo {
  @invariant @builtin(position) clip: vec4f,  // the face numbers' pass and the draw meet depth for depth
  @location(0) world: vec3f,
  @location(1) st: vec2f,
  @location(2) lm: vec2f,
  @location(3) nrm: vec3f,
  @location(4) @interpolate(flat) rect: vec4f,
  @location(5) @interpolate(flat) kind: u32,
  @location(6) lm2: vec2f,
  @location(7) @interpolate(flat) styles: u32,
  @location(8) @interpolate(flat) face: u32,
};

fn modern_frag(i: ModernIo) -> Frag {
#if solid
  let kind = kSolid;
#else
  let kind = i.kind & 0xffu;
#endif
#if dull
  let marks = 0u;
#else
  let marks = i.kind >> 8u;
#endif
  return Frag(i.clip, i.world, i.st, i.lm, i.nrm, i.rect, kind, i.lm2, i.styles, 0u,
              vec2f(), marks, i.highlight);
}

fn gl_frag(i: GlIo) -> Frag {
  return Frag(i.clip, i.world, i.st, i.lm, i.nrm, i.rect, i.kind & 0xffu, i.lm2, i.styles, 0u,
              i.ripple, i.kind >> 8u, 0.0);
}

fn soft_frag(i: SoftIo) -> Frag {
  return Frag(i.clip, i.world, i.st, i.lm, i.nrm, i.rect, i.kind & 0xffu, i.lm2, i.styles, i.face,
              vec2f(), i.kind >> 8u, 0.0);
}

// THE GL LOOK'S RIPPLE at a corner whose texels are `st`, at time `t`: each axis pushed by a sine
// of the other's texels over 8 plus the time, read from a table of 256 steps a turn (the step
// found by cutting the fraction off, toward zero), `bsp.sky_turn[1].w` texels at the most.
fn gl_ripple(st: vec2f, t: f32) -> vec2f {
  let turn = 256.0 / 6.2831853;
  let i = vec2i((st.yx * 0.125 + vec2f(t)) * turn) & vec2i(255);
  return bsp.sky_turn[1].w * sin(vec2f(i) * (6.2831853 / 256.0));
}

// The light styles: a texture's frame played at five a second, a style's level now.
const kFrameRate = 5.0;

fn style_level(id: u32) -> f32 {
  return bsp.styles[id >> 2u][id & 3u];
}

// The texture frame the vertex's brush model asks (its frame + 1; 0: on the clock; the top bit its
// alternate cycles), set by `moved`.
var<private> mover_frame: u32 = 0u;
// The vertex's brush model's turn (a quaternion), set by `moved`; its normal turns with it.
var<private> mover_turn: vec4f = vec4f(0.0, 0.0, 0.0, 1.0);
// The vertex's brush model (its row of `movers`; 0: the world's), set by `moved`.
var<private> mover_row: u32 = 0u;

// `v` turned by the unit quaternion `q`.
fn turned(q: vec4f, v: vec3f) -> vec3f {
  let t = 2.0 * cross(q.xyz, v);
  return v + q.w * t + cross(q.xyz, t);
}

// The vertex `vi` at `pos` where its brush model stands now; w 0 when the model is hidden.
fn moved(vi: u32, pos: vec3f) -> vec4f {
  let n = arrayLength(&movers);
  let world = movers[0].range;
  if (n < 2u || (vi >= world.x && vi < world.y)) {
    return vec4f(pos, 1.0);
  }
  for (var i = 1u; i < n; i++) {
    let m = movers[i];
    if (vi >= m.range.x && vi < m.range.y) {
      mover_frame = m.range.w;
      mover_turn = m.rotation;
      mover_row = i;
      return vec4f(turned(m.rotation, pos) + m.offset.xyz, select(1.0, 0.0, m.range.z != 0u));
    }
  }
  return vec4f(pos, 1.0);
}

// A vertex as every look draws it: where its brush model stands now, its texture's frame and
// flow. `face` and `ripple` are left 0 for the look that passes one.
fn vertex(v: VsIn, vi: u32) -> Frag {
  var o: Frag;
  let at = moved(vi, v.pos);
  o.clip = frame.view_proj * vec4f(at.xyz - frame.eye.xyz, 1.0);
  if (at.w < 0.5) {
    // outside the view: the triangle is clipped away
    o.clip = kClippedAway;
  }
  o.world = at.xyz;
  o.st = v.st;
  o.lm = v.lm;
  o.nrm = turned(mover_turn, v.nrm);
  o.rect = v.rect;
  o.face = 0u;
  // An animated texture's frame now, from its own place; the mover's top bit: its alternate cycle.
  var n = (v.anim >> 16u) & 127u;
  if (n > 0u) {
    var at = v.anim & 0xffffu;
    var own = v.anim >> 24u;
    let alt = frames[at - 1u];
    if (mover_frame >= 0x80000000u && alt.y > 0.5) {
      at = u32(alt.x);
      n = u32(alt.y);
      own = 0u;
    }
    // On the map's clock at its rate (the world's row's w; 0: kFrameRate), or the model's frame.
    let asked = mover_frame & 0x7fffffffu;
    let rate = select(kFrameRate, movers[0].offset.w, movers[0].offset.w > 0.0);
    let step = select(u32(max(bsp.info2.x, 0.0) * rate), asked - 1u, asked > 0u);
    o.rect = frames[at + (step + own) % n];
  }
  // A flowing texture (draw_data.hpp's kAnimFlowing): it slides toward -s, a warped liquid's half
  // a width a second, any other face's 1.6, a whole width at a time seamless.
  if ((v.anim & 0x800000u) != 0u) {
    let warp = v.kind == kWater || v.kind == kSlime || v.kind == kLava || v.kind == kWarp ||
               v.kind == kTele || v.kind == kWarpGlass || v.kind == kWarpGlassThin;
    let rate = select(1.6, 0.5, warp);
    o.st.x = o.st.x - o.rect.z * fract(max(bsp.info2.x, 0.0) * rate);
  }
  o.ripple = vec2f();
  o.kind = v.kind;
  o.lm2 = v.lm2;
  o.styles = v.styles;
  return o;
}

// THE VERTEX ENTRIES, one a look: the modern look's ("bsp.draw.lit", its depths, its liquids).
@vertex
fn vs_modern(v: VsIn, @builtin(vertex_index) vi: u32) -> ModernIo {
  return vs_modern_of(v, vi);
}
// Outside the view, whole triangles of it clipped away.
const kClippedAway = vec4f(2.0, 2.0, 2.0, 1.0);
// A sky the map plays itself hides nothing the map's visibility let through: in the frame's own
// view its faces stand behind all else, so a tower that rises through one is seen whole. A second
// view is drawn without that set, and the rooms past a sky's wall stay hidden in it. So does the
// sky of a game that drew its own last (`sky_box.z`'s 2), its faces past any map's far wall but
// before the clouds, which are not to fill it (clip.z is the near plane's distance: view.cpp).
const kSkyBehind = 1e-9;
const kSkyPastWallsM = 600.0;
fn sky_set_back(clip: vec4f, kind: u32) -> vec4f {
  var z = clip.z;
  if ((kind & 0xffu) == kSky && !second_view()) {
    if (bsp.fast_sky.w < -1.5) {
      z = clip.w * kSkyBehind;
    } else if ((u32(bsp.sky_box.z) & 2u) != 0u) {
      z *= clip.w / kSkyPastWallsM;
    }
  }
  return vec4f(clip.xy, z, clip.w);
}
fn vs_modern_of(v: VsIn, vi: u32) -> ModernIo {
  var o = vertex(v, vi);
  o.clip = sky_set_back(o.clip, v.kind);
  var lit = 0.0;
  if (((v.kind >> 8u) & 2u) != 0u) {
    lit = highlight(o.world, o.nrm);
  } else if (((v.kind >> 8u) & 32u) != 0u) {
    lit = f32(v.kind >> 24u) / 255.0;
  }
  return ModernIo(o.clip, o.world, o.st, o.lm, o.nrm, o.rect, o.kind, o.lm2, o.styles, lit);
}

// The modern look's faces parted by their light, each drawn by the shader that holds it alone: a
// solid face the rebake never reached (a door's, a lift's) is lit by the real-time lights
// (`vs_live` with fs_lit), every other by the light it carries (`vs_baked` with fs_modern). The
// real-time lights' code in the one shader cost every pixel of the map, taken or not.
fn live_face(v: VsIn) -> bool {
  return bsp.info.y > 1.5 && bsp.bounce_info.y < 0.5 && (v.kind & 0xffu) == kSolid && v.lm2.x < 0.0;
}
@vertex
fn vs_baked(v: VsIn, @builtin(vertex_index) vi: u32) -> ModernIo {
  var o = vs_modern_of(v, vi);
  if (live_face(v)) {
    o.clip = kClippedAway;
  }
  return o;
}
@vertex
fn vs_live(v: VsIn, @builtin(vertex_index) vi: u32) -> ModernIo {
  var o = vs_modern_of(v, vi);
  if (!live_face(v)) {
    o.clip = kClippedAway;
  }
  return o;
}

// The GL look's: the ripple of a liquid's corner with it, or the texel a sky's corner shows, when
// the scene has the look's grid.
@vertex
fn vs_gl(v: VsIn, @builtin(vertex_index) vi: u32) -> GlIo {
  var o = vertex(v, vi);
  // This look's renderers turned no see-through face's pictures: each holds the frame its map
  // gave it (the software renderer did turn them).
  let turns = (v.anim >> 16u) & 127u;
  if (turns > 0u && (o.kind == kGlass || o.kind == kGlassThin)) {
    o.rect = frames[(v.anim & 0xffffu) + (v.anim >> 24u) % turns];
  }
  var ripple = vec2f();
  if ((u32(bsp.gl.w) & 8u) != 0u) {
    if ((v.kind & 0xffu) == kSky) {
      ripple = sky_texel(o.world - frame.eye.xyz);
    } else {
      ripple = gl_ripple(v.st, bsp.sky_turn[0].w);
    }
  }
  return GlIo(sky_set_back(o.clip, v.kind), o.world, o.st, o.lm, o.nrm, o.rect, o.kind, o.lm2, o.styles, ripple);
}

// The software look's (and its face numbers' passes): the face's word with it.
@vertex
fn vs_soft(v: VsIn, @builtin(vertex_index) vi: u32) -> SoftIo {
  let o = vertex(v, vi);
  var face = 0u;
  if (bsp.soft.w > 0.5 && vi < arrayLength(&soft_mips)) {
    face = soft_mips[vi];
  }
  return SoftIo(sky_set_back(o.clip, v.kind), o.world, o.st, o.lm, o.nrm, o.rect, o.kind, o.lm2, o.styles, face);
}

// Whether both are finite numbers: tested on the bits (an exponent of all ones is an infinity or
// a NaN), which no compiler may fold away as it may `x != x`.
fn finite2(v: vec2f) -> bool {
  let e = vec2u(0x7f800000u);
  return all((bitcast<vec2u>(v) & e) != e);
}

// A solid face's texel (linear) as Options::saturation and invert repaint it: toward its
// luminance, then a negative of its sRGB value.
fn repainted(c: vec3f) -> vec3f {
  var o = mix(vec3f(dot(c, vec3f(0.2126, 0.7152, 0.0722))), c, bsp.paint.x);
  if (bsp.paint.y > 0.5) {
    o = srgb_to_linear(vec3f(1.0) - linear_to_srgb(clamp(o, vec3f(0.0), vec3f(1.0))));
  }
  return o;
}

// A texel of the texture atlas at mip `k` (`p` its place in that mip's texels). Under `vt`
// (r_virtual_textures, atlas_pages.hpp) the atlas is streamed: the virtual texture's own texel
// read (render/wgsl/virtual_texture.wgsl's vt_texel) finds the tile holding its page, or its
// nearest coarser page while it is not in, and marks the page as read; its atlas is sRGB
// (atlas_pages_desc), so the texel comes back linear as the whole atlas's does.
#if vt
fn atlas_texel(p: vec2i, k: i32) -> vec4f {
  return vt_texel(vec2u(max(p, vec2i(0))), u32(k));
}
#else
fn atlas_texel(p: vec2i, k: i32) -> vec4f {
  return textureLoad(atlas, p, k);
}
#endif

// The texel at `st` (texels of mip 0) of the texture at `rect`, at mip `lod`, wrapped.
fn texel(st: vec2f, rect: vec4f, lod: f32) -> vec4f {
  let k = u32(clamp(lod, 0.0, f32(textureNumLevels(atlas) - 1u)));
  return atlas_texel(wrapped_at(st, rect, k), i32(k));
}

// The cover there (Scene::cover): 1 with none.
fn cover_at(st: vec2f, rect: vec4f, lod: f32) -> f32 {
  if (textureDimensions(cover).x <= 1u) {
    return 1.0;
  }
  let k = u32(clamp(lod, 0.0, f32(textureNumLevels(cover) - 1u)));
  return textureLoad(cover, wrapped_at(st, rect, k), i32(k)).r;
}

// `st` at mip `k` of the texture at `rect`, wrapped: its texel's place in the atlas.
fn wrapped_at(st: vec2f, rect: vec4f, k: u32) -> vec2i {
  let s = f32(1u << k);
  let size = max(floor(rect.zw / s), vec2f(1.0));
  let t = floor(st / s);
  return vec2i(floor(rect.xy / s) + t - size * floor(t / size));
}

// The four texels about `st` (texels of mip 0) at mip `k` of the texture at `rect`: `lo` and `hi`
// their places in the atlas on each axis (the far ones wrapped), `f` the weight toward `hi`. One
// wrap a tap, not one a texel: the wrap divides, and a division is dear on a GPU.
struct Quad {
  lo: vec2i,
  hi: vec2i,
  f: vec2f,
};

fn quad_at(st: vec2f, rect: vec4f, k: u32) -> Quad {
  let s = f32(1u << k);
  let p = st / s - 0.5;
  let i = floor(p);
  let size = max(floor(rect.zw / s), vec2f(1.0));
  let w = i - size * floor(i / size);
  let o = floor(rect.xy / s);
  return Quad(vec2i(o + w), vec2i(o + select(w + 1.0, vec2f(0.0), w + 1.0 >= size)), p - i);
}

// `st` (texels of mip 0) at mip `k`, bilinear between its four nearest texels.
fn bilinear(st: vec2f, rect: vec4f, k: u32) -> vec4f {
  let q = quad_at(st, rect, k);
  let a = atlas_texel(q.lo, i32(k));
  let b = atlas_texel(vec2i(q.hi.x, q.lo.y), i32(k));
  let c = atlas_texel(vec2i(q.lo.x, q.hi.y), i32(k));
  let d = atlas_texel(q.hi, i32(k));
  return mix(mix(a, b, q.f.x), mix(c, d, q.f.x), q.f.y);
}

// A texel in the GL look's values: its colour in the display's values, raised to `bsp.gl.x`
// over the palette's 256 steps ((c + 1) / 256 to the power, to the nearest step).
fn gl_texel(c: vec4f) -> vec4f {
  let e = floor(linear_to_srgb(c.rgb) * 255.0 + 0.5);
  let g = floor(pow((e + 1.0) / 256.0, vec3f(bsp.gl.x)) * 255.0 + 0.5);
  return vec4f(clamp(g, vec3f(0.0), vec3f(255.0)) / 255.0, c.a);
}

// How many texels a side the 3D card held a texture of `size` in: each side the next power of two
// up (TextureSource::box_stretch), or as it is.
fn card_size(size: vec2f) -> vec2f {
  if ((u32(bsp.gl.w) & 20u) != 20u) {
    return size;
  }
  let below = max(vec2u(size), vec2u(1u)) - 1u;
  return vec2f(vec2u(1u) << (vec2u(32u) - countLeadingZeros(below)));
}

// THE GL LOOK'S FILTER (bsp.gl.w's 2): `st` bilinear inside the one mip nearest the pixel's
// footprint (its longer side), the texels' gamma applied first and blended in the display's
// values, as the 3D-card renderers filtered the textures they uploaded.
fn gl_filtered(face_st: vec2f, face_rect: vec4f, face_dx: vec2f, face_dy: vec2f) -> vec4f {
  // A texture the card held stretched is read, and its mip chosen, by the texels it had there.
  let held = card_size(face_rect.zw);
  let stretch = held / face_rect.zw;
  let st = face_st * stretch;
  let rect = vec4f(face_rect.xy, held);
  let dx = face_dx * stretch;
  let dy = face_dy * stretch;
  let big = max(length(dx), length(dy));
  let top = textureNumLevels(atlas) - 1u;
  let lod = clamp(max(log2(max(big, 1e-6)), bsp.detail.x), 0.0, f32(top));
  let k = u32(floor(lod + 0.5));
  let q = quad_at(st, rect, k);
  if ((u32(bsp.gl.w) & 4u) != 0u) {
    // The textures as the 3D card held them (Scene::box_row): the gamma in their texels already,
    // each mip the mean of the four texels above it.
    let row = vec2i(0, i32((textureDimensions(atlas).y / 2u) >> k));
    let ba = atlas_texel(q.lo + row, i32(k));
    let bb = atlas_texel(vec2i(q.hi.x, q.lo.y) + row, i32(k));
    let bc = atlas_texel(vec2i(q.lo.x, q.hi.y) + row, i32(k));
    let bd = atlas_texel(q.hi + row, i32(k));
    let top_row = mix(vec4f(linear_to_srgb(ba.rgb), ba.a), vec4f(linear_to_srgb(bb.rgb), bb.a), q.f.x);
    let low_row = mix(vec4f(linear_to_srgb(bc.rgb), bc.a), vec4f(linear_to_srgb(bd.rgb), bd.a), q.f.x);
    let be = mix(top_row, low_row, q.f.y);
    return vec4f(srgb_to_linear(be.rgb), be.a);
  }
  let a = gl_texel(atlas_texel(q.lo, i32(k)));
  let b = gl_texel(atlas_texel(vec2i(q.hi.x, q.lo.y), i32(k)));
  let c = gl_texel(atlas_texel(vec2i(q.lo.x, q.hi.y), i32(k)));
  let d = gl_texel(atlas_texel(q.hi, i32(k)));
  let e = mix(mix(a, b, q.f.x), mix(c, d, q.f.x), q.f.y);
  return vec4f(srgb_to_linear(e.rgb), e.a);
}

// `st` filtered over the pixel's footprint (`dx`, `dy`: its texels along the screen's axes):
// the mip by the footprint's minor axis over up to four taps along its major one, blended
// between the two mips about it.
fn filtered(st: vec2f, rect: vec4f, dx: vec2f, dy: vec2f) -> vec4f {
  let lx = length(dx);
  let ly = length(dy);
  let major = select(dy, dx, lx > ly);
  let big = max(lx, ly);
  let small = max(min(lx, ly), 1e-6);
  let taps = clamp(ceil(big / small), 1.0, clamp(bsp.classic.z, 1.0, 16.0));
  // 3, or 5 when a texture is upscaled
  let top = textureNumLevels(atlas) - 1u;
  let lod = clamp(max(log2(max(big / taps, 1e-6)), bsp.detail.x), 0.0, f32(top));
  let k0 = u32(floor(lod));
  let k1 = min(k0 + 1u, top);
  let fr = lod - floor(lod);
  var sum = vec4f();
  for (var i = 0; i < i32(taps); i++) {
    let q = st + major * ((f32(i) + 0.5) / taps - 0.5);
    var a = bilinear(q, rect, k0);
    // magnified (the mip clamped to 0): the next mip's share is exactly 0, so it is not read
    if (fr > 0.0) {
      a = mix(a, bilinear(q, rect, k1), fr);
    }
    sum += a;
  }
  return sum / taps;
}

// Where the sampler reads a quad whose four texels stand together in the atlas (`quad_whole`), the
// mip `size` texels: the point its weights blend them at. One filtered read in place of four.
fn quad_whole(q: Quad) -> bool {
  return all(q.hi == q.lo + vec2i(1));
}
fn quad_uv(q: Quad, size: vec2u) -> vec2f {
  return (vec2f(q.lo) + 0.5 + q.f) / vec2f(size);
}
// Mip `k`'s size of an atlas `size` texels at mip 0 (a power of two of texels a texture, so each
// halves whole). Worked out here, not asked of textureDimensions(atlas, k): `k` differs from pixel
// to pixel, and a software adapter answers a block of pixels with one's size, so the others read
// the atlas's empty corner: black blocks on the faces, most in a small picture.
fn mip_size(size: vec2u, k: u32) -> vec2u {
  return size >> vec2u(k);
}

// `bilinear` by the sampler (its weights of 8 bits), texel by texel only across the texture's own
// edge, where the wrap parts the four, and where the atlas is streamed.
fn sampled(st: vec2f, rect: vec4f, k: u32) -> vec4f {
#if vt
  return bilinear(st, rect, k);
#else
  let q = quad_at(st, rect, k);
  if (quad_whole(q)) {
    let size = mip_size(textureDimensions(atlas), k);
    return textureSampleLevel(atlas, light_sampler, quad_uv(q, size), f32(k));
  }
  return bilinear(st, rect, k);
#endif
}

// `filtered` with the sampler's reads: the modern look's (the GL look keeps its own exact ones).
fn filtered_fast(st: vec2f, rect: vec4f, dx: vec2f, dy: vec2f, most: f32) -> vec4f {
  let lx = length(dx);
  let ly = length(dy);
  let major = select(dy, dx, lx > ly);
  let big = max(lx, ly);
  let small = max(min(lx, ly), 1e-6);
  let taps = clamp(ceil(big / small), 1.0, most);
  let top = textureNumLevels(atlas) - 1u;
  let lod = clamp(max(log2(max(big / taps, 1e-6)), bsp.detail.x), 0.0, f32(top));
  let k0 = u32(floor(lod));
  let k1 = min(k0 + 1u, top);
  let fr = lod - floor(lod);
  var sum = vec4f();
  for (var i = 0; i < i32(taps); i++) {
    let q = st + major * ((f32(i) + 0.5) / taps - 0.5);
    var a = sampled(q, rect, k0);
    if (fr > 0.0) {
      a = mix(a, sampled(q, rect, k1), fr);
    }
    sum += a;
  }
  return sum / taps;
}

// The relief at `st` (texels of mip 0) at mip `k`, bilinear between its four nearest texels.
fn surf_bilinear(st: vec2f, rect: vec4f, k: u32) -> vec4f {
  let q = quad_at(st, rect, k);
  if (quad_whole(q)) {
    let size = mip_size(textureDimensions(surface), k);
    return textureSampleLevel(surface, light_sampler, quad_uv(q, size), f32(k));
  }
  let a = textureLoad(surface, q.lo, i32(k));
  let b = textureLoad(surface, vec2i(q.hi.x, q.lo.y), i32(k));
  let c = textureLoad(surface, vec2i(q.lo.x, q.hi.y), i32(k));
  let d = textureLoad(surface, q.hi, i32(k));
  return mix(mix(a, b, q.f.x), mix(c, d, q.f.x), q.f.y);
}

// The relief's height at `p` (texels of mip `k`, less half a texel) of the texture whose first texel's
// middle lies at `o` and whose size is `size`, `texel` one of them in the atlas's uv: one read by the
// sampler. In the texel that wraps to the texture's other side the height is held, not blended
// across: the march reads nothing finer there, and a tap needs no second way.
fn height_at(p: vec2f, size: vec2f, o: vec2f, texel: vec2f, k: f32) -> f32 {
  let w = p - size * floor(p / size);
  return textureSampleLevel(surface, light_sampler, (o + min(w, size - 1.0)) * texel, k).z;
}

// THE PARALLAX: `st` moved to where the eye's ray, entering the face there, first meets the
// texture's height field `depth` m deep (height 1 the face, 0 the deepest). `per` is the texture
// coordinates' step a metre of depth along the ray; the ray is marched in even steps, two a texel
// it crosses and at most `n` (fewer the more squarely the face is seen), and the crossing found
// between the last two. The texture's place at mip `k` is worked out once for every step.
fn parallax(st: vec2f, rect: vec4f, k: u32, per: vec2f, depth: f32, n: f32) -> vec2f {
  let reach = per * depth;
  let s = f32(1u << k);
  let size = max(floor(rect.zw / s), vec2f(1.0));
  let o = floor(rect.xy / s) + 0.5;
  let texel = 1.0 / vec2f(textureDimensions(surface, k));
  let mip = f32(k);
  let p = st / s - 0.5;
  // how far below the face the field is here
  var gap = 1.0 - height_at(p, size, o, texel, mip);
  if (gap <= 0.0) {
    return st;
  }
  // Two steps a texel the ray crosses (at mip k), at most `n`: a bilinear field holds no detail
  // finer than that, and a ray across a few texels needs few steps.
  let along = reach / s;
  let m = clamp(ceil(2.0 * length(along)), 1.0, n);
  let step = 1.0 / m;
  var d = 0.0;
  for (var i = 1.0; i <= m; i += 1.0) {
    let d1 = i * step;
    let gap1 = 1.0 - height_at(p + along * d1, size, o, texel, mip) - d1;
    if (gap1 <= 0.0) {
      return st + reach * mix(d, d1, gap / max(gap - gap1, 1e-5));
    }
    d = d1;
    gap = gap1;
  }
  return st + reach;
}

// THE HIGHLIGHT: GGX's specular for a light from `l` seen from `v` on normal `n` with `rough`
// (perceptual), times n.l, a dielectric's reflectance at normal incidence (0.04). `spread` is the
// light's size over twice its distance: a near flame or a lava pool's glow is no point, so its
// highlight is widened by it and dimmed to keep its energy (a sphere light's normalisation).
fn ggx(n: vec3f, l: vec3f, v: vec3f, rough: f32, spread: f32) -> f32 {
  let nl = dot(n, l);
  if (nl <= 0.0) {
    return 0.0;
  }
  let h = normalize(l + v);
  let nh = max(dot(n, h), 0.0);
  let nv = max(dot(n, v), 1e-3);
  let a0 = max(rough * rough, 0.002);
  let a = min(a0 + spread, 1.0);
  let a2 = a * a;
  let dd = nh * nh * (a2 - 1.0) + 1.0;
  let keep = a0 / a;
  let dist = a2 / (PI * dd * dd) * keep * keep;
  let kk = a * 0.5;
  let vis = 0.25 / ((nl * (1.0 - kk) + kk) * (nv * (1.0 - kk) + kk));
  // Schlick's Fresnel toward a grazing reflectance the roughness lowers: a rough painted wall
  // keeps no mirror at a glance.
  let f = 0.04 + (max(1.0 - rough, 0.04) - 0.04) * pow(1.0 - max(dot(h, v), 0.0), 5.0);
  return dist * vis * f * nl;
}

// THE TELEPORT'S MAGIC LIQUID (v2): a black ink marbled with grey, flowing UP the panel; motes
// rising and twinkling; a pale shimmer where it is seen edge on; the whole breathing slowly. No
// bright lanes run up it: thin vertical lines read as white seams scratched on the panel. Its own light, in a white face's units (hash12 seeds it).
fn t_noise(p: vec2f) -> f32 {
  let i = floor(p);
  let f = fract(p);
  let u = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash12(i), hash12(i + vec2f(1.0, 0.0)), u.x),
             mix(hash12(i + vec2f(0.0, 1.0)), hash12(i + vec2f(1.0, 1.0)), u.x), u.y);
}

fn t_fbm(p: vec2f) -> f32 {
  var sum = 0.0;
  var a = 0.5;
  var q = p;
  for (var i = 0; i < 5; i++) {
    sum += a * t_noise(q);
    q = mat2x2f(1.6, 1.2, -1.2, 1.6) * q;
    a *= 0.5;
  }
  return sum;
}

// A teleporter's face's light, the room's (draw_data.hpp's `tele_lit`): its style word's luxel
// bytes read as `lightmap` reads a luxel; lit full without the mark.
const kTeleGlowLeast = 0.3;

fn tele_light(styles: u32) -> vec3f {
  if (((styles >> 24u) & 1u) == 0u) {
    return vec3f(1.0);
  }
  let b = vec3f(f32(styles & 255u), f32((styles >> 8u) & 255u), f32((styles >> 16u) & 255u));
  // The field keeps a glow of its own, so a gate in a black alcove still reads as one, as a
  // model is never drawn darker than a least light.
  return max(b / 128.0, vec3f(kTeleGlowLeast));
}

fn teleport(world: vec3f, n: vec3f, eye_dir: vec3f, t: f32) -> vec3f {
  // The panel's own axes, m: across it and up.
  let across = normalize(vec3f(-n.z, 0.0, n.x) + vec3f(1e-4, 0.0, 0.0));
  let p = vec2f(dot(world, across), world.y);
  // The ink: black, smoke folded through it in thin grey wisps, warped twice and carried up.
  let up = vec2f(0.0, -0.35 * t);
  let w1 = vec2f(t_fbm(p * 1.1 + up), t_fbm(p * 1.1 + up + vec2f(5.2, 1.3)));
  let w2 = vec2f(t_fbm(p * 1.9 + 2.4 * w1 + 1.3 * up + vec2f(1.7, 9.2) + 0.05 * t),
                 t_fbm(p * 1.9 + 2.4 * w1 + 1.3 * up + vec2f(8.3, 2.8) - 0.05 * t));
  let m = t_fbm(p * 2.6 + 3.0 * w2 + up);
  let smoke = pow(max(1.0 - abs(2.0 * m - 1.0), 0.0), 9.0);
  let fine = pow(max(1.0 - abs(2.0 * t_fbm(p * 6.0 + 4.0 * w2 + 2.0 * up) - 1.0), 0.0), 14.0);
  var c = vec3f(0.003, 0.003, 0.005) + vec3f(0.025, 0.025, 0.03) * smoothstep(0.4, 0.8, w2.y);
  c += vec3f(0.09, 0.09, 0.1) * smoke + vec3f(0.3, 0.31, 0.36) * fine * smoke;
  // The motes: sparks in a few cells, rising and swaying, twinkling, each with a glow.
  let cp = vec2f(p.x * 6.0 + 0.3 * sin(p.y * 2.0 + t), p.y * 6.0 - 1.8 * t);
  let ci = floor(cp);
  let h = hash12(ci);
  let at = vec2f(hash12(ci + 17.0), hash12(ci + 31.0)) * 0.6 + 0.2;
  let r = length(fract(cp) - at);
  let twinkle = pow(max(0.5 + 0.5 * sin(5.0 * t + 40.0 * h), 0.0), 3.0);
  c += vec3f(1.0, 1.0, 1.1) * step(0.8, h) * (smoothstep(0.05, 0.0, r) * 3.0 + exp(-r * 18.0) * 0.4) *
       twinkle;
  // The rim, and the breath.
  c += vec3f(0.3, 0.31, 0.4) * pow(max(1.0 - abs(dot(n, eye_dir)), 0.0), 3.0);
  return c * (0.85 + 0.15 * sin(1.7 * t));
}

// The classic looks' dynamic lights on the lightmaps' light (the modern look's are
// `modern_dynamic_light`): each falls off in a straight line from its middle to nothing at its
// radius, whichever way the face faces, its distance measured as the classic renderers measured
// it on the face whose normal is `n` (`classic_reach`). One
// with a cube (`info.x` its first layer, `info.y` the cube's far: a moving caster over the
// lightmaps, bsp_draw.cpp's dynamic_cubes) lights only what its walls let it see. One marked
// `info.w` adds a share of `own`, the light the face holds already (DynamicLight::of_wall): a
// dark wall stays dark under it.
fn dynamic_light(p: vec3f, n: vec3f, own: vec3f) -> vec3f {
  var e = vec3f();
  let count = u32(bsp.info.z);
  for (var i = 0u; i < count; i++) {
    let l = lights[i];
    if (l.info.z < 0.5) {
      continue;
    }
    let d = length(p - l.pos.xyz);
    let r = classic_reach(p - l.pos.xyz, n);
    var f = max(1.0 - r / l.pos.w, 0.0);
    if (bsp.paint.w > 1.5) {  // Options::dlight_falloff 2: cut off kDlightHardM short of its reach
      f = select(0.0, f, l.pos.w - r >= 1.6);
    } else if (bsp.paint.w > 0.5) {  // 1: nothing kDlightSoftM short of it
      f = max(1.0 - r / max(l.pos.w - 1.28, 1e-3), 0.0);
    }
    if (l.info.x >= 0.0 && f > 0.0) {
      let q = p - l.pos.xyz;
      f *= world_lit(q / max(d, 1e-4), d / max(l.info.y, 1e-3) - 0.004, i32(l.info.x));
    }
    e += l.colour.rgb * f * select(vec3f(1.0), own, l.info.w > 0.5);
  }
  return e;
}

// How far a classic dynamic light reaches to a point `q` from it (m) on a face whose normal is `n`:
// its distance off the face's plane, plus its way across the face along the face's two axes (the
// two world axes least along the normal, as an axial face's texture lies), the longer of the two
// and half the shorter. So a light reaches less far across a wall than straight out from it, and
// a blast's light shrinks off the walls round it as the classic's did.
fn classic_reach(q: vec3f, n: vec3f) -> f32 {
  let off = dot(q, n);
  let a = q - n * off;
  let m = abs(n);
  var w = vec2f(abs(a.y), abs(a.z));
  if (m.y >= m.x && m.y >= m.z) {
    w = vec2f(abs(a.x), abs(a.z));
  } else if (m.z >= m.x && m.z >= m.y) {
    w = vec2f(abs(a.x), abs(a.y));
  }
  return abs(off) + max(w.x, w.y) + 0.5 * min(w.x, w.y);
}

// The modern look's dynamic lights: real light, not the classic straight line. Each falls off as
// the square of the distance from it (eased within kDlightCoreM of its middle, so it never grows
// without end), matches the classic's middle light at kDlightMatchM, and is let down smoothly to
// nothing at its reach; a face takes it by how squarely it faces the light (a floor under a blast
// bright, the far walls of a long room dim). A light with a cube lights only what its walls let
// it see, and one with a row of the moving casters' cube (`more.x`) throws the figures' shadows
// too, soft by its source's size; one marked `info.w` adds a share of `own`, as the classic's does.
const kDlightCoreM = 0.6;
const kDlightMatchM = 3.0;
fn modern_dynamic_light(p: vec3f, n: vec3f, own: vec3f, spin: vec2f, pixel: vec2f) -> vec3f {
  var e = vec3f();
  let count = u32(bsp.info.z);
  let dry = clear_of_pools(p);
#if rays
  // The traced slots' shadows from the half-resolution pass, where it ran (rays_taps).
  let taps = rays_taps(p, pixel);
  var slot = 0u;
  for (var i = u32(bsp.pool_info.y); i < count; i++) {
    let l = lights[i];
#else
  // Only the lights the grid lists for p's cell (every one of the moment's outside the grid), from
  // the last: the moment's stand after the map's own.
  let own_first = u32(bsp.pool_info.y);
  let cell = grid_cell(p);
  var first = own_first;
  var j = count;
  if (cell >= 0) {
    first = grid[cell];
    j = grid[cell + 1];
  }
  while (j > first) {
    j--;
    let i = select(j, grid[kGridCells + 1u + j], cell >= 0);
    if (i < own_first) {
      break;
    }
    // Its place alone first: most of a cell's lights end short of p, and reading a whole one costs.
    let at = lights[i].pos;
    if (dot(p - at.xyz, p - at.xyz) >= at.w * at.w) {
      continue;
    }
    let l = lights[i];
#endif
    if (l.info.z < 0.5) {
      continue;
    }
#if rays
    // Its slot (counted before anything below skips it: "bsp.rays" counts every one).
    var halved = false;
    var mine = 0u;
    if (rays_light(l)) {
      mine = slot;
      halved = taps.any && slot < kRaySlots;
      slot += 1u;
    }
#endif
    let q = p - l.pos.xyz;
    let d = length(q);
    let reach = max(l.pos.w, 1e-3);
    if (d >= reach) {
      continue;
    }
    let facing = max(dot(n, -q / max(d, 1e-4)), 0.0);
    let x = d / reach;
    let edge = clamp(1.0 - x * x * x * x, 0.0, 1.0);
    // The classic's light at kDlightMatchM, so a light keeps its strength where it matters most.
    let at_match = max(1.0 - kDlightMatchM / reach, 0.0);
    let core2 = kDlightCoreM * kDlightCoreM;
    var f = at_match * (kDlightMatchM * kDlightMatchM + core2) / (d * d + core2) * edge * edge *
            facing;
    if (l.info.w < 0.0) {  // an aimed lamp's cone
      f *= smoothstep(l.spot.w, -l.info.w, dot(q, l.spot.xyz) / max(d, 1e-4));
    }
    // Across a pool's surface: its share through, and the figures' shadows along the bent path.
    var w = Through(p, 1.0, false);
    if (!dry) {
      w = across_pools(l.pos.xyz, p);
    }
    f *= w.share;
    if ((l.info.x >= 0.0 || l.more.x >= 0.0) && f > 0.0) {
      // The walls' cube, and with a row of the moving casters' (more.x) the figures' shadows too
      // (a light with no walls' cube: theirs alone).
#if rays
      if (halved) {
        f *= rays_read(taps, mine);
      } else {
        f *= shadow_across(p, max(l.info.y, 1e-3), l, spin, w, true).y;
      }
#else
      f *= shadow_across(p, max(l.info.y, 1e-3), l, spin, w, true).y;
#endif
    }
    e += l.colour.rgb * f * select(vec3f(1.0), own, l.info.w > 0.5);
  }
#if rays
  e += bounce_light(p + n * 0.03, n);
#endif
  return e;
}

// V2's floor: no face darker than about `m`, a lit one nearly as it was (sqrt(e^2 + m^2)).
fn floor_light(e: vec3f, m: f32) -> vec3f {
  return sqrt(e * e + vec3f(m * m));
}

// The light the face's lightmaps give it now: each of its styles' layer times the style's level.
fn lightmap(lm: vec2f, styles: u32) -> vec3f {
  if (lm.x < -1.5) {  // a plain face the light step reached with none (draw_data.cpp, `unlit`)
    return vec3f(0.0);
  }
  if (lm.x < 0.0) {
    return vec3f(1.0);
  }
  var e = vec3f();
  for (var k = 0u; k < 4u; k++) {
    let id = (styles >> (8u * k)) & 255u;
    if (id == 255u) {
      break;
    }
    if (id < 64u) {
      let at = lm + vec2f(0.0, f32(k) * bsp.info5.x);
      e += textureSampleLevel(light_atlas, light_sampler, at, 0.0).rgb * style_level(id);
    }
  }
  return light_colour(e * (255.0 / 128.0));
}

// The same as the 3D-card renderers with a cap (`bsp.gl.z`) held it: each luxel clipped at `most`,
// then blended with its neighbours, so a dark luxel beside one past the cap darkens the whole way
// to it.
fn capped_lightmap(lm: vec2f, styles: u32, most: f32) -> vec3f {
  if (lm.x < 0.0) {
    return lightmap(lm, styles);
  }
  let size = vec2f(textureDimensions(light_atlas));
  let layer = i32(round(bsp.info5.x * size.y));
  let p = lm * size - 0.5;
  let at = vec2i(floor(p));
  let f = p - floor(p);
  var row: array<vec3f, 2>;
  for (var y = 0; y < 2; y++) {
    var luxel: array<vec3f, 2>;
    for (var x = 0; x < 2; x++) {
      var e = vec3f();
      for (var k = 0u; k < 4u; k++) {
        let id = (styles >> (8u * k)) & 255u;
        if (id == 255u) {
          break;
        }
        if (id < 64u) {
          e += textureLoad(light_atlas, at + vec2i(x, y + i32(k) * layer), 0).rgb * style_level(id);
        }
      }
      luxel[x] = min(light_colour(e * (255.0 / 128.0)), vec3f(most));
    }
    row[y] = mix(luxel[0], luxel[1], f.x);
  }
  return mix(row[0], row[1], f.y);
}

// Options::lightmap_saturation: the light `l` toward a grey of its brightest channel, 1 as it is
// (r_colored_lights 0: every light grey, the lightmaps' and the lights' added to them alike, as
// bright as the software renderers showed a coloured light).
fn light_colour(l: vec3f) -> vec3f {
  return mix(vec3f(max(max(l.r, l.g), l.b)), l, bsp.paint.z);
}

// THE SOFTWARE LOOK'S LIGHT (bsp_draw.hpp's Options::software): the luxel at `at` (the light
// atlas's texel) as a colourmap row in 8.8 fixed point, `extra` (8.8) added to its light: each style's
// byte times the style's level in whole letters times `bsp.soft.y`, summed, then
// (255 * 256 - light) >> 2, at least 64 (row 0 the brightest, 63 the darkest).
fn soft_luxel(at: vec2i, styles: u32, layer: i32, extra: i32) -> i32 {
  var light = extra;
  for (var k = 0u; k < 4u; k++) {
    let id = (styles >> (8u * k)) & 255u;
    if (id == 255u) {
      break;
    }
    if (id < 64u) {
      let c = vec3i(round(textureLoad(light_atlas, at + vec2i(0, i32(k) * layer), 0).rgb * 255.0));
      var b = (c.r + c.g + c.b + 1) / 3;
      if (bsp.soft.z > 0.5) {
        // the brightest of the three, a tie going to the blue
        b = c.b;
        if (c.r > c.g && c.r > c.b) {
          b = c.r;
        } else if (c.g > c.r && c.g > c.b) {
          b = c.g;
        }
      }
      let adj = i32(round(style_level(id) * 12.0)) * i32(bsp.soft.y);
      light += b * adj;
    }
  }
  return max((255 * 256 - max(light, 0)) >> 2u, 64);
}

// THE SOFTWARE LOOK'S TEXEL: the face's texel at `st` (texels of mip 0) at mip `k`, lit through the
// colourmap as the software renderers' surface blocks light it. A face's luxels sit every 16
// texels of mip 0 (luxel j at s = 16 j: draw_data.cpp's lightmap places), so a block of 16 >> k
// texels at mip k lies between four luxels: the light runs down its left and right edges by a
// sixteenth (an eighth, ...) of their difference a row, each step rounded down, and across a row
// from the right edge leftward the same way; the texel takes its row's high byte. `lm` is the
// face's light atlas uv here; `extra` the dynamic lights (8.8) on every luxel alike.
fn soft_texel(st: vec2f, rect: vec4f, k: u32, lm: vec2f, styles: u32, extra: i32) -> vec3f {
  let idx = i32(round(textureLoad(palette_indices, wrapped_at(st, rect, k), i32(k)).r * 255.0));
  var row = 63;
  if (lm.x >= 0.0) {
    let size = vec2f(textureDimensions(light_atlas));
    let layer = i32(round(bsp.info5.x * size.y));
    // the atlas texel of the luxel at s = t = 0 (a whole number: luxel j's centre is at s = 16 j)
    let origin = vec2i(round(lm * size - st / 16.0 - 0.5));
    let bs = 16 >> k;
    let shift = 4u - k;
    let u = vec2i(floor(st / f32(1u << k)));
    let blk = vec2i(floor(vec2f(u) / f32(bs)));
    let b = u - blk * bs;
    let a = origin + blk;
    let t00 = soft_luxel(a, styles, layer, extra);
    let t10 = soft_luxel(a + vec2i(1, 0), styles, layer, extra);
    let t01 = soft_luxel(a + vec2i(0, 1), styles, layer, extra);
    let t11 = soft_luxel(a + vec2i(1, 1), styles, layer, extra);
    let left = t00 + b.y * ((t01 - t00) >> shift);
    let right = t10 + b.y * ((t11 - t10) >> shift);
    let light = right + (bs - 1 - b.x) * ((left - right) >> shift);
    row = clamp(light >> 8u, 0, 63);
  }
  return textureLoad(colormap, vec2i(idx, row), 0).rgb;
}

// The colourmap's row of the palette as it is (draw_data.hpp's kPaletteRow).
const kPaletteRow = 64;
// The colourmap's first row of the game's blend table (draw_data.hpp's kBlendRow).
const kBlendRow = 65;

// The colourmap's first row of the palette's cells (palette_cells.hpp), and the cells' cube.
const kCellsRow = 321;
const kCells = 16;
const kCellsTop = 1.03;

fn soft_cell_texel(n: i32) -> vec4f {
  return textureLoad(colormap, vec2i(n & 255, kCellsRow + (n >> 8u)), 0);
}
fn soft_byte(t: vec4f) -> i32 { return i32(t.a * 255.0 + 0.5); }

// The palette index whose colour is nearest `c` (linear, as the colourmap loads), the first of
// equals: out of the few its cell of the colour cube keeps, or out of all past the cube.
fn soft_index(c: vec3f) -> i32 {
  let heads = 2 * kCells * kCells * kCells;
  var first = heads;
  var count = 256;
  if (all(c < vec3f(kCellsTop))) {
    let k = min(vec3i(sqrt(max(c, vec3f(0.0)) / kCellsTop) * f32(kCells)), vec3i(kCells - 1));
    let head = 2 * (k.x + kCells * (k.y + kCells * k.z));
    first += soft_byte(soft_cell_texel(head)) + 256 * soft_byte(soft_cell_texel(head + 1));
    count = soft_byte(soft_cell_texel(first));
    first++;
  }
  var best = 0;
  var least = 1e30;
  for (var i = 0; i < count; i++) {
    let t = soft_cell_texel(first + i);
    let d = t.rgb - c;
    let e = dot(d, d);
    if (e < least) {
      least = e;
      best = soft_byte(t);
    }
  }
  return best;
}

// Whether the game's colourmap carries a blend table (draw_data.hpp's kBlendRows).
fn soft_blends() -> bool {
  return textureDimensions(colormap).y >= u32(kBlendRow + 256);
}

// THE SOFTWARE LOOK'S SEE-THROUGH FACE: a face's colour `over` the frame's colour `behind` (both
// palette colours, linear) through the game's blend table, as its software renderer mixed two
// palette indices: a `thick` face two thirds its own colour, a thin one a third.
fn soft_blend(over: vec3f, behind: vec3f, thick: bool) -> vec3f {
  let s = soft_index(over);
  let b = soft_index(behind);
  let at = select(vec2i(s, kBlendRow + b), vec2i(b, kBlendRow + s), thick);
  return textureLoad(colormap, at, 0).rgb;
}

// THE SOFTWARE LOOK'S RIPPLE: a liquid's texel at `st` (texels of mip 0) as the software renderers
// drew it at time `t`: from mip 0 whatever the distance, unlit, each axis pushed by a wave over
// the other's whole texel, 8 + 8 sin over 128 texels a cycle, running 20 texels a second along the
// wave's table, the texture taken as 64 texels a side. Every liquid face counts from the same
// origin (one 128 texels a cycle behind 0), so the waves run on across the faces' seams.
fn soft_ripple(st: vec2f, rect: vec4f, t: f32) -> vec3f {
  return soft_ripple_at(vec2i(floor(st * 65536.0)), rect, t);
}

// The same from the texel in 16.16 fixed point (`soft_knots`: a liquid's texels step in spans of
// 16 pixels), the wave's push cut to a whole 65536th as the renderers' table held it.
fn soft_ripple_at(s: vec2i, rect: vec4f, t: f32) -> vec3f {
  let run = i32(floor(t * 20.0)) & 127;
  let at = ((s.yx >> vec2u(16u)) & vec2i(127)) + vec2i(run);
  let wave = vec2i((8.0 + 8.0 * sin(vec2f(at) * (6.2831853 / 128.0))) * 65536.0);
  let texel = ((s + wave) >> vec2u(16u)) & vec2i(63);
  let idx = i32(round(textureLoad(palette_indices, wrapped_at(vec2f(texel), rect, 0u), 0).r * 255.0));
  return textureLoad(colormap, vec2i(idx, kPaletteRow), 0).rgb;  // the palette's own colour
}

// How many screen pixels a texel of the face at `p` spans (the software look's mip scale): the
// view's pixels a map unit at p's depth (the larger of the two axes' scales), times the face's
// texture scale in the renderers' four steps: 1 for a texture at a texel a unit or more, 2 from
// 0.49, 3 from 0.32, else 4 (a texture stretched is read finer). The derivatives give the
// texture's texels a metre in the face's plane (`dx`, `dy` its texels along the screen's axes,
// `dpx`, `dpy` the world's).
fn soft_scale(p: vec3f, dx: vec2f, dy: vec2f, dpx: vec3f, dpy: vec3f, ng: vec3f) -> f32 {
  let vp = frame.view_proj;
  let z = max((vp * vec4f(p - frame.eye.xyz, 1.0)).w, 1e-4) / kUnitM;
  let xs = 0.5 * frame.size.x * length(vec3f(vp[0].x, vp[1].x, vp[2].x));
  let ys = 0.5 * frame.size.y * length(vec3f(vp[0].y, vp[1].y, vp[2].y));
  var adjust = 1.0;
  let r1 = cross(dpy, ng);
  let r2 = cross(ng, dpx);
  let det = dot(dpx, r1);
  if (abs(det) > 1e-14) {
    let gs = (dx.x * r1 + dy.x * r2) / det;
    let gt = (dx.y * r1 + dy.y * r2) / det;
    let len = 0.5 * (length(gs) + length(gt)) * kUnitM;
    adjust = select(select(select(1.0, 2.0, len < 0.99), 3.0, len < 0.49), 4.0, len < 0.32);
  }
  return max(xs, ys) / z * adjust;
}

// THE SOFTWARE LOOK'S SPANS: the software renderers find a face's texel exactly only every 8
// pixels along a row (a knot), as 16.16 fixed point in the mip's texels, and step in a straight
// line between knots by the difference shifted down 3 (rounded toward -inf). The knots count from
// where the face's run of pixels on the row starts (the face is the nearest from there to this
// pixel: `face_ids`); the run's last span, of 1 to 8 pixels, ends on a knot at its last pixel and
// steps by the difference divided by its pixels less one (rounded toward 0). `st` the texel at
// this pixel (mip 0), `q` its 1/w, `dsq` and `dq` the steps of st q and q a pixel right, `at` the
// pixel, `face` the face's number. With no face numbers the knots stand at whole multiples of 8.
fn soft_span(st: vec2f, q: f32, dsq: vec2f, dq: f32, at: vec2f, k: u32, face: u32) -> vec2f {
  let s = soft_knots(st, q, dsq, dq, at, k, face, 3u);
  let texel = vec2f(s >> vec2u(16u));
  return (texel + 0.5) * f32(1u << k);
}

// The same in spans of 1 << `bits` pixels (a liquid's are 16), as the texel at this pixel in
// 16.16 fixed point at level k.
fn soft_knots(st: vec2f, q: f32, dsq: vec2f, dq: f32, at: vec2f, k: u32, face: u32,
              bits: u32) -> vec2i {
  let run = soft_run(at, face, bits);
  let scale = 65536.0 / f32(1u << k);
  let a = f32(run.x);
  let n = f32(run.y);
  let q0 = q + a * dq;
  let q1 = q + (a + n) * dq;
  if (abs(q0) < 1e-12 || abs(q1) < 1e-12) {
    return vec2i(floor(st * scale));
  }
  let s0 = vec2i(floor((st * q + a * dsq) / q0 * scale));
  let s1 = vec2i(floor((st * q + (a + n) * dsq) / q1 * scale));
  let step = select((s1 - s0) / max(run.y, 1), (s1 - s0) >> vec2u(bits), run.z != 0);
  return s0 - run.x * step;
}

// The span of 1 << `bits` pixels that pixel `at` of `face` lies in: x its first knot, in pixels
// from this one (0 or less), y the pixels from there to the next knot, z 1 for a whole span (0: the
// run's last, whose knot is its last pixel).
fn soft_run(at: vec2f, face: u32, bits: u32) -> vec3i {
  let span = i32(1u << bits);
  let p = vec2i(floor(at));
  let size = vec2i(textureDimensions(face_ids));
  var x0 = p.x - (p.x & (span - 1));
  var count = span + 1;  // the pixels from x0 to the run's end, more than a span when it goes on
  let me = f32(face);
  if (size.x > 1 && all(p < size) && textureLoad(face_ids, p, 0).r == me) {
    let first = i32(textureLoad(face_ids, p, 0).g);  // the run's first pixel (bsp_runs.wgsl)
    x0 = first + ((p.x - first) & ~(span - 1));
    var end = p.x + 1;
    while (end <= x0 + span && end < size.x && textureLoad(face_ids, vec2i(end, p.y), 0).r == me) {
      end++;
    }
    count = end - x0;
  }
  return vec3i(x0 - p.x, select(span, count - 1, count <= span), select(0, 1, count > span));
}

// THE SOFTWARE LOOK'S MIP: the level a face's texels are read from, by how many screen pixels a
// texel spans where the face is nearest (`scale`): 0 from 1 up, 1 from 0.4, 2 from 0.2, else 3,
// never finer than r_picmip's.
fn soft_mip(scale: f32) -> u32 {
  var k = 3u;
  if (scale >= 1.0) {
    k = 0u;
  } else if (scale >= 0.4) {
    k = 1u;
  } else if (scale >= 0.2) {
    k = 2u;
  }
  return max(k, u32(max(bsp.detail.x, 0.0)));
}

// THE DIRECTIONAL SHADE (engine/bake/bake.hpp, `directional_scale`, restated): the rebaked
// irradiance's factor for the detailed normal `n` of a face whose flat normal is `ng`, under the
// light's mean direction `d` (its length the share from that way).
fn directional_scale(d: vec3f, n: vec3f, ng: vec3f) -> f32 {
  let a = max(dot(n, d) * 0.5 + 0.5, 0.0);
  let b = max(dot(ng, d) * 0.5 + 0.5, 0.05);
  return a / b;
}

// The texture's relief as a normal: its luminance taken as a height (`depth` m from black to
// white), the slope between the four texels round the pixel carried along the screen's axes (`dx`,
// `dy`: their texels) and turned into a normal by the surface gradient over the pixel's world
// steps (`dpx`, `dpy`), so no tangents are needed. Every wall with no relief map pays for this under
// the living light: four reads, where a look at each neighbour's own four is twelve.
fn relief_normal(ng: vec3f, st: vec2f, rect: vec4f, lod: f32, dx: vec2f, dy: vec2f, dpx: vec3f,
                 dpy: vec3f, depth: f32) -> vec3f {
  let r1 = cross(dpy, ng);
  let r2 = cross(ng, dpx);
  let det = dot(dpx, r1);
  if (depth <= 0.0 || abs(det) < 1e-12) {
    return ng;
  }
  // The level whose texel is nearest the pixel's own step.
  let k = i32(clamp(lod + 0.5, 0.0, f32(textureNumLevels(atlas) - 1u)));
  let q = quad_at(st, rect, u32(k));
  let p = vec4i(q.lo, q.hi);
  let h = kLuma * mat4x3f(atlas_texel(p.xy, k).rgb, atlas_texel(p.zy, k).rgb,
                          atlas_texel(p.xw, k).rgb, atlas_texel(p.zw, k).rgb);
  let slope = mix(h.yz - h.x, h.w - h.zy, q.f.yx) * depth * exp2(-f32(k));
  let along = mat2x3f(r1, r2) * (slope * mat2x2f(dx, dy));
  return normalize(abs(det) * ng - sign(det) * along);
}

// THE MAP'S SKY BOX seen along `d` (engine axes, y up): the face of the axis `d` is most along,
// read at the point `d` meets it. Each face, looked at along its axis D with its top edge toward U,
// has its right edge toward cross(U, D), as an eye inside the box sees it. The faces in the atlas:
// +x, -x, +y in the top row, -y, +z, -z in the bottom (draw_data.hpp's kSkyBoxLook and kSkyBoxUp).
fn sky_box_at(eye_d: vec3f) -> vec3f {
  let t = bsp.sky_turn;
  let d = vec3f(dot(t[0].xyz, eye_d), dot(t[1].xyz, eye_d), dot(t[2].xyz, eye_d));
  let a = abs(d);
  var f = 4u;
  var l = vec3f(0, 0, d.z);
  var u = vec3f(0, 1, 0);
  if (a.x >= max(a.y, a.z)) {
    f = 0u;
    l = vec3f(d.x, 0, 0);
  } else if (a.y >= a.z) {
    f = 2u;
    l = vec3f(0, d.y, 0);
    u = u.xzy;
  }
  let m = dot(l, vec3f(1));
  f += u32(m < 0);
  let i = vec2f(bsp.sky_box.y);
  let st = clamp(vec2f(dot(d, cross(u, sign(l))), -dot(d, u)) / abs(m) * 0.5 + 0.5, i, 1 - i);
  let size = vec2f(textureDimensions(sky_box));
  let flat = (u32(bsp.sky_box.z) & 1u) != 0u;  // the palette's faces, under the full colours'
  let uv = (vec2f(vec2u(f % 3, f / 3 + select(0u, 2u, flat))) + st) * size.x / (3.0 * size);
  if (flat || bsp.classic.w > 0.5) {  // sharp: the texel it falls in
    return textureLoad(sky_box, vec2i(min(floor(uv * size), size - 1.0)), 0).rgb;
  }
  return textureSampleLevel(sky_box, light_sampler, uv, 0).rgb;
}

// THE SOFTWARE LOOK'S SKY (Options::software, a map with no sky box): the sky texture's two
// layers as the software renderer lays them over the screen. The eye's way `d`, its height
// tripled, picks a point on a 128-texel tile: 378 texels along each of the map's flat axes per
// unit of the way, plus the sky's clock in texels (8 a second, the clock run modulo 512 s). There
// the near layer (the texture's left half) shows, moved a whole texel more each eighth of a
// second, where its index is not 0; the far layer (the right half) shows under it, still.
// Like a face's texels that point is found only at knots (`soft_run`, spans of 32 pixels) and
// stepped between them in 16.16 fixed point, and the way to a pixel is the one through its top left
// corner, not its middle.
fn soft_sky(d: vec3f, at: vec2f, face: u32) -> vec3f {
  let rect = bsp.sky;
  let t = bsp.info2.x;
  let sky_t = t - floor(t / 512.0) * 512.0;
  // The way at depth 1 through this pixel's corner, and how it moves a pixel to the right.
  let vp = frame.view_proj;
  let across = vec3f(vp[0].x, vp[1].x, vp[2].x);
  let up = vec3f(vp[0].y, vp[1].y, vp[2].y);
  let right = across / dot(across, across) * (2.0 / frame.size.x);
  let down = -up / dot(up, up) * (2.0 / frame.size.y);
  let way = d / dot(d, vec3f(vp[0].w, vp[1].w, vp[2].w)) - 0.5 * (right + down);
  let run = soft_run(at, face, 5u);
  let a = f32(run.x);
  let s0 = vec2i((vec2f(sky_t * 8.0) + sky_texel(way + a * right)) * 65536.0);
  let s1 = vec2i((vec2f(sky_t * 8.0) + sky_texel(way + (a + f32(run.y)) * right)) * 65536.0);
  let step = select((s1 - s0) / max(run.y, 1), (s1 - s0) >> vec2u(5u), run.z != 0);
  let c = ((s0 - run.x * step) >> vec2u(16u)) & vec2i(127);
  let shift = i32(floor(sky_t * 8.0));
  let near = rect.xy + vec2f((c + vec2i(shift)) & vec2i(127));
  let idx = i32(round(textureLoad(palette_indices, vec2i(near), 0).r * 255.0));
  if (idx != 0) {
    return atlas_texel(vec2i(near), 0).rgb;
  }
  return atlas_texel(vec2i(rect.xy + vec2f(f32(c.x + 128), f32(c.y))), 0).rgb;
}

// The sky's texel (its two layers' alike, before they scroll) seen along `d`, engine axes, any
// length.
fn sky_texel(d: vec3f) -> vec2f {
  return d.xz * (378.0 / max(length(vec3f(d.x, d.z, 3.0 * d.y)), 1e-6));
}

// THE CLASSIC SKY: a far layer and a near one over it (its texel 0 clear), scrolling 8 and 16
// texels a second over a flattened dome: a direction's texel is 378 times its level parts over its
// length with the height counted three times, so the clouds overhead are near and those at the
// horizon run off far (the 3D-card renderers' sky; the software look's own is `soft_sky`). In the
// GL look (`bsp.gl`) and the modern one each layer is filtered bilinear in the display's values
// (the GL look's gamma on each tap), and the near layer laid over by its filtered cover, a clear
// texel taking the far layer's colour; the classic look's software side reads each texel sharp.
// `uv` the direction's texel (`sky_texel`).
fn classic_sky(uv: vec2f) -> vec3f {
  // the GL look's own clock for it, when it has one
  let t = select(bsp.info2.x, bsp.sky_turn[0].w, (u32(bsp.gl.w) & 2u) != 0u);
  let half = vec4f(bsp.sky.x + bsp.sky.z * 0.5, bsp.sky.y, bsp.sky.z * 0.5, bsp.sky.w);
  let near = vec4f(bsp.sky.x, bsp.sky.y, bsp.sky.z * 0.5, bsp.sky.w);
  if (bsp.info.x > 0.5 || bsp.gl.x != 1.0 || (u32(bsp.gl.w) & 2u) != 0u) {
    let bq = quad_at(uv + vec2f(t * 8.0), half, 0u);
    let b00 = gl_texel(atlas_texel(bq.lo, 0)).rgb;
    let b10 = gl_texel(atlas_texel(vec2i(bq.hi.x, bq.lo.y), 0)).rgb;
    let b01 = gl_texel(atlas_texel(vec2i(bq.lo.x, bq.hi.y), 0)).rgb;
    let b11 = gl_texel(atlas_texel(bq.hi, 0)).rgb;
    let back = mix(mix(b00, b10, bq.f.x), mix(b01, b11, bq.f.x), bq.f.y);
    let fq = quad_at(uv + vec2f(t * 16.0), near, 0u);
    var colour = vec3f();
    var cover = 0.0;
    let at = array<vec2i, 4>(fq.lo, vec2i(fq.hi.x, fq.lo.y), vec2i(fq.lo.x, fq.hi.y), fq.hi);
    let w = array<f32, 4>((1.0 - fq.f.x) * (1.0 - fq.f.y), fq.f.x * (1.0 - fq.f.y),
                          (1.0 - fq.f.x) * fq.f.y, fq.f.x * fq.f.y);
    for (var i = 0; i < 4; i++) {
      let x = atlas_texel(at[i], 0);
      let clear = x.a > 0.002 && x.a < 0.006;
      colour += w[i] * select(gl_texel(x).rgb, back, clear);
      cover += select(w[i], 0.0, clear);
    }
    return srgb_to_linear(colour * cover + back * (1.0 - cover));
  }
  let back = texel(uv + vec2f(t * 8.0), half, 0.0);
  let front = texel(uv + vec2f(t * 16.0), near, 0.0);
  return select(front.rgb, back.rgb, front.a > 0.002 && front.a < 0.006);
}

// THE SOFT SHADOW OF A LIGHT THAT HAS A SIZE (percentage-closer soft shadows) for the moving
// casters: a blocker search over the part of their cube a light of radius `size` could be hidden by
// from the point, the mean depth of what blocks it, the penumbra that depth casts (a blocker near
// the point casts a sharp edge, one near the light a wide soft one: size * (d - d_blocker) /
// d_blocker), then that many directions compared. The search reads the casters' cube alone, so a
// point no figure stands before (most of them) pays for the search and no filter. The world's kept
// cube is one 2 x 2 compare, as for a light with no casters' cube. The taps are a Vogel disc in the
// directions round the point's, turned by a noise of the pixel and the frame (the resolve averages
// it), so a cube's seams are crossed with no special case.
const kSearchTaps = 8u;
const kFilterTaps = 12u;

// The face and uv a direction `q` (from the light) reads.
// The axes picked by comparisons rather than by an index into the vector, which a GPU may keep in
// memory rather than in registers: the same face and the same uv to the bit.
fn cube_uv(q: vec3f) -> vec3f {
  let a = abs(q);
  // The face's axis (m along it, s its sign) and the two after it in turn (x after z).
  var m = a.x;
  var s = q.x;
  var uv = q.yz;
  var f = 0.0;
  if (a.y > a.x && a.y >= a.z) {
    m = a.y;
    s = q.y;
    uv = q.zx;
    f = 2.0;
  } else if (a.z > a.x && a.z > a.y) {
    m = a.z;
    s = q.z;
    uv = q.xy;
    f = 4.0;
  }
  f += select(0.0, 1.0, s < 0.0);
  let u = uv.x / m;
  let v = uv.y / m;
  return vec3f(0.5 + 0.5 * u, 0.5 - 0.5 * v, f);
}

// Where face c.z of the casters' cube on row `row` holds c.xy in their atlas: kept half a texel
// inside the face, so a compare's 2 x 2 never reads the next face's tile.
fn caster_uv(c: vec3f, row: i32) -> vec2f {
  let dims = vec2f(textureDimensions(caster_cubes));
  let face = dims.x / 6.0;
  let half = 0.5 / face;
  let uv = clamp(c.xy, vec2f(half), vec2f(1.0 - half));
  return (vec2f(c.z, f32(row)) + uv) * face / dims;
}

// The nearest thing the casters' cube on row `row` saw along `q`, a share of the reach.
fn caster_nearest(q: vec3f, row: i32) -> f32 {
  let size = vec2f(textureDimensions(caster_cubes));
  return textureLoad(caster_cubes, vec2i(caster_uv(cube_uv(q), row) * size), 0, 0);
}

// The share lit along `q` at the point's own depth `ref_depth`, 2 x 2 compared: by the world's
// cube `base` / 6, its sides three across and two down on its layer (each read half a texel inside
// itself, as caster_uv's), and by the casters' cube on row `row`.
fn world_lit(q: vec3f, ref_depth: f32, base: i32) -> f32 {
  let c = cube_uv(q);
  let h = 1.5 / f32(textureDimensions(cubes).x);
  let v = floor(c.z / 3.0);
  let uv = (clamp(c.xy, vec2f(h), vec2f(1.0 - h)) + vec2f(c.z - 3.0 * v, v)) / vec2f(3, 2);
  return textureSampleCompareLevel(cubes, shadow_cmp, uv, base / 6, ref_depth);
}
fn caster_lit(q: vec3f, ref_depth: f32, row: i32) -> f32 {
  return textureSampleCompareLevel(caster_cubes, shadow_cmp, caster_uv(cube_uv(q), row), 0,
                                   ref_depth);
}

// The Vogel discs of 8 and 12 taps (tap i at radius sqrt((i + 0.5) / n), turned i times the
// golden angle), worked once here rather than a sine and a cosine a tap a light.
const kVogel8 = array<vec2f, 8>(vec2f(0.25, 0.0), vec2f(-0.319290, 0.292496),
                                vec2f(0.048872, -0.556877), vec2f(0.402445, 0.524917),
                                vec2f(-0.738535, -0.130636), vec2f(0.699604, -0.445032),
                                vec2f(-0.234003, 0.870484), vec2f(-0.446273, -0.859268));
const kVogel12 = array<vec2f, 12>(vec2f(0.204124, 0.0), vec2f(-0.260699, 0.238822),
                                  vec2f(0.039904, -0.454688), vec2f(0.328595, 0.428593),
                                  vec2f(-0.603011, -0.106664), vec2f(0.571225, -0.363367),
                                  vec2f(-0.191063, 0.710747), vec2f(-0.364380, -0.701589),
                                  vec2f(0.790557, 0.288709), vec2f(-0.822442, 0.339494),
                                  vec2f(0.396470, -0.847238), vec2f(0.292985, 0.934073));

// A disc's tap turned by the pixel's spin (its cosine and sine).
fn spun(o: vec2f, spin: vec2f) -> vec2f {
  return vec2f(o.x * spin.x - o.y * spin.y, o.x * spin.y + o.y * spin.x);
}

// The pixel's turn of the discs this frame (the resolve averages it), as a cosine and a sine.
fn disc_spin(frag: vec2f) -> vec2f {
  let turn = fract(52.9829189 * fract(dot(frag + vec2f(f32(frame.time.y % 64.0) * 5.588238),
                                          vec2f(0.06711056, 0.00583715)))) *
             6.2831853;
  return vec2f(cos(turn), sin(turn));
}

// Whether the way `n` from the light of casters' row `row` lies inside one of its caster cones.
fn in_caster_cone(n: vec3f, row: i32) -> bool {
  let first = u32(row) * 4u;
  var inside = false;
  for (var k = 0u; k < 4u; k++) {
    let c = bsp.caster_cones[first + k];
    inside = inside || dot(n, c.xyz) >= c.w;
  }
  return inside;
}

// SHADOWS BY RAYS (r_raytrace, Options::raytrace; glow.y 1): the share of light `l`'s source that
// `p` (world m, already off its face) sees, by glow.z rays to points over the source's disc
// against the world's tree (group 1, render/trace.hpp), x by the world alone and y by the world and
// the moving bodies, as `soft_shadow` answers, in place of the cubes for the lights that cast (a
// glowing pool's aside, `traced_light`): the penumbra is the source's own, sharp where a blocker
// touches and wider away from it, and every figure near shadows every such light. A ray stops
// short of the source by its radius and by kRayShortM at least, so neither the fitting round a
// lamp nor the wall a blast struck hides it.

// Whether a face's triangle that looks toward the ray's end lies along it within (0, t_max) (the
// map's triangles are wound to their faces' normals: world_rays.hpp), the triangle grown by a hair
// (kWallSeam of its own size each way): the map's faces meet at T-junctions and shared edges
// where an exact test lets a ray slip between two of them, a line of light through a solid floor.
const kWallSeam = 2e-3;
// A ray meets nothing nearer its start than this, m: some callers ask from the face itself (the
// lightmap's share), which a ray leaving it at a slant would otherwise hit at once.
const kRayStartM = 0.02;
// How far along the ray it meets the triangle, its edges grown by kWallSeam, either side; a miss
// is kTraceMiss.
fn wall_t(tri: TraceTri, o: vec3f, d: vec3f) -> f32 {
  let p = cross(d, tri.e2.xyz);
  let det = dot(tri.e1.xyz, p);
  if (abs(det) < 1e-12) {
    return kTraceMiss;
  }
  let inv = 1.0 / det;
  let s = o - tri.v0.xyz;
  let u = dot(s, p) * inv;
  let q = cross(s, tri.e1.xyz);
  let v = dot(d, q) * inv;
  if (u < -kWallSeam || v < -kWallSeam || u + v > 1.0 + kWallSeam) {
    return kTraceMiss;
  }
  return dot(tri.e2.xyz, q) * inv;
}
fn wall_hit(tri: TraceTri, o: vec3f, d: vec3f, t_max: f32) -> bool {
  let t = wall_t(tri, o, d);
  // Only a face that looks toward the light blocks it, as the shadow maps drawn from the light
  // see only the faces turned to it: a lamp set a little into its wall is not hidden by that wall.
  // A face with holes stops it from both sides, where its picture is.
  if (tri.v0.w != 0.0) {
    return t > kRayStartM && t < t_max && !trace_passes(tri, o, d, t);
  }
  return t > kRayStartM && t < t_max && dot(cross(tri.e1.xyz, tri.e2.xyz), d) > 0.0;
}

// Whether the ray within (0, t_max) passes through a node's box grown by kWallPad m each way: a
// leaf of one flat face has a box of no thickness, which an exact slab test misses by rounding.
const kWallPad = 0.01;
fn wall_box(n: TraceNode, o: vec3f, inv: vec3f, t_max: f32) -> bool {
  let a = (n.lo.xyz - kWallPad - o) * inv;
  let b = (n.hi.xyz + kWallPad - o) * inv;
  let near = max(max(min(a.x, b.x), min(a.y, b.y)), max(min(a.z, b.z), 0.0));
  let far = min(min(max(a.x, b.x), max(a.y, b.y)), min(max(a.z, b.z), t_max));
  return near <= far;
}

// Whether the still world alone lies along the ray within (0, t_max).
fn world_blocks(o: vec3f, d: vec3f, t_max: f32) -> bool {
  let inv = trace_inverse(d);
  var stack: array<u32, kTraceStack>;
  var top = 1u;
  stack[0] = 0u;
  loop {
    if (top == 0u) {
      break;
    }
    top -= 1u;
    let node = trace_nodes[stack[top]];
    if (!wall_box(node, o, inv, t_max)) {
      continue;
    }
    let first = bitcast<u32>(node.lo.w);
    let count = bitcast<u32>(node.hi.w);
    if (count == 0u) {
      if (top + 2u <= kTraceStack) {
        stack[top] = first + 1u;
        stack[top + 1u] = first;
        top += 2u;
      }
      continue;
    }
    for (var i = first; i < first + count; i++) {
      if (wall_hit(trace_tris[i], o, d, t_max)) {
        return true;
      }
    }
  }
  return false;
}

// How far along the ray the still world's nearest face is (either side of it counts), within
// (kRayStartM, t_max); t_max when none. The bodies are left out: a figure on a shiny floor is on
// the screen, where the march finds it first.
fn world_nearest(o: vec3f, d: vec3f, t_max_in: f32) -> f32 {
  var t_max = t_max_in;
  let inv = trace_inverse(d);
  var stack: array<u32, kTraceStack>;
  var top = 1u;
  stack[0] = 0u;
  loop {
    if (top == 0u) {
      break;
    }
    top -= 1u;
    let node = trace_nodes[stack[top]];
    if (!wall_box(node, o, inv, t_max)) {
      continue;
    }
    let first = bitcast<u32>(node.lo.w);
    let count = bitcast<u32>(node.hi.w);
    if (count == 0u) {
      if (top + 2u <= kTraceStack) {
        stack[top] = first + 1u;
        stack[top + 1u] = first;
        top += 2u;
      }
      continue;
    }
    for (var i = first; i < first + count; i++) {
      let t = wall_t(trace_tris[i], o, d);
      if (t > kRayStartM && t < t_max && !trace_passes(trace_tris[i], o, d, t)) {
        t_max = t;
      }
    }
  }
  return t_max;
}

// Whether a moving body's capsule lies along the ray within (0, t_max).
fn bodies_block(o: vec3f, d: vec3f, t_max: f32) -> bool {
  let n = min(u32(bsp.glow.w), 16u);
  for (var i = 0u; i < n; i++) {
    let body = TraceBodyGpu(bsp.ray_bodies[i * 2u], bsp.ray_bodies[i * 2u + 1u]);
    if (trace_capsule(body, o, d, 0.0, t_max) < kTraceMiss) {
      return true;
    }
  }
  return false;
}

const kRayShortM = 0.25;
fn traced_shadow(p: vec3f, l: Light, spin: vec2f) -> vec2f {
  let to = l.pos.xyz - p;
  let dist = length(to);
  let r = clamp(l.more.y, 0.02, 0.5);
  if (dist <= r + 0.01) {
    return vec2f(1.0);
  }
  let w = to / dist;
  let side = select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(w.y) > 0.9);
  let ax = normalize(cross(side, w));
  let ay = cross(w, ax);
  let rays = max(u32(bsp.glow.z), 1u);
  let turn = atan2(spin.y, spin.x) * 0.15915494 + 0.5;
  var world = 0.0;
  var both = 0.0;
  for (var k = 0u; k < rays; k++) {
    // A golden-angle spiral over the disc, turned by the pixel's spin.
    let f = fract((f32(k) + 0.5) / f32(rays) + turn);
    let a = f32(k) * 2.39996323 + turn * 6.28318531;
    let at = l.pos.xyz + (ax * cos(a) + ay * sin(a)) * (sqrt(f) * r);
    let d = at - p;
    let len = length(d);
    let dir = d / max(len, 1e-4);
    // Stopped short of the source by kRayShortM at least: a blast's or a shot's light stands where
    // it struck, at the wall's face or a hair behind it, and must not be shadowed by that wall.
    let reach = max(len - max(r, kRayShortM), 0.0);
    // Both walks run whatever the first finds: one straight line of calls, no branch between.
    let by_world = world_blocks(p, dir, reach);
    let by_body = bodies_block(p, dir, reach);
    world += select(1.0, 0.0, by_world);
    both += select(1.0, 0.0, by_world || by_body);
  }
  return vec2f(world, both) / f32(rays);
}

fn traced() -> bool {
  return bsp.glow.y > 0.5;
}

// THE HALF-RESOLUTION RAYS (r_raytrace; bsp_draw.hpp's BspDraw::rays). The moving lights that
// cast and are traced (`rays_light`) take a slot each in the order of `lights`, the first
// kRaySlots of them; "bsp.rays" traces each slot's shadow once for each 2 x 2 of the screen and
// smooths it over the frames, the faces' pass reads it back with the depths kept (`rays_read`). A
// light past the slots, or a pixel no texel round it stands near, is traced where it is shaded.
const kRaySlots = 6u;
fn rays_light(l: Light) -> bool {
  return l.info.z > 0.5 && (l.info.x >= 0.0 || l.more.x >= 0.0) && traced_light(l);
}
// Three shares a float, a byte each: an integer under 2^24, which a 32-bit float keeps exactly.
fn rays_pack(a: f32, b: f32, c: f32) -> f32 {
  let q = vec3f(round(clamp(vec3f(a, b, c), vec3f(0.0), vec3f(1.0)) * 255.0));
  return q.x + q.y * 256.0 + q.z * 65536.0;
}
fn rays_unpack(v: f32, k: u32) -> f32 {
  let n = u32(v);
  return f32((n >> (8u * k)) & 255u) / 255.0;
}
fn rays_share(t: vec4f, slot: u32) -> f32 {
  return rays_unpack(select(t.y, t.x, slot < 3u), slot % 3u);
}
// The view depth of world point `p` in this frame's camera (the clip's w: the jitter moves x and
// y alone).
fn rays_depth(p: vec3f) -> f32 {
  return (frame.view_proj * vec4f(p - frame.eye.xyz, 1.0)).w;
}
// The half-resolution texels round world point `p` (on the screen at `pixel`), weighed by how near
// the pixel each lies and how near its depth is to `p`'s: a texel of another face (a wall's edge
// before the floor) counts for nothing, so a shadow keeps its edge on the larger picture.
struct RaysTaps {
  t: array<vec4f, 4>,
  w: vec4f,
  any: bool,
};
fn rays_taps(p: vec3f, pixel: vec2f) -> RaysTaps {
  var out: RaysTaps;
  out.any = false;
  if (bsp.rays_keep[1].w < 0.5 || second_view()) {
    return out;
  }
  let dims = vec2i(textureDimensions(traced_half));
  if (dims.x < 2) {
    return out;
  }
  let z = rays_depth(p);
  let h = pixel * 0.5 - 0.5;
  let base = vec2i(floor(h));
  let f = h - floor(h);
  let bi = vec4f((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y);
  var sum = 0.0;
  for (var k = 0u; k < 4u; k++) {
    let at = clamp(base + vec2i(i32(k & 1u), i32(k >> 1u)), vec2i(0), dims - 1);
    let t = textureLoad(traced_half, at, 0);
    out.t[k] = t;
    let near = max(0.0, 1.0 - abs(t.z - z) / (0.02 * z + 0.02));
    let w = select(0.0, (bi[k] + 1e-3) * near, t.w > 0.5);
    out.w[k] = w;
    sum += w;
  }
  if (sum > 1e-3) {
    out.w /= sum;
    out.any = true;
  }
  return out;
}
fn rays_read(taps: RaysTaps, slot: u32) -> f32 {
  var v = 0.0;
  for (var k = 0u; k < 4u; k++) {
    v += taps.w[k] * rays_share(taps.t[k], slot);
  }
  return v;
}
// R_RAYTRACE 3: the light the moving lights threw on the walls, given back off them (the bounce
// points world_rays.hpp's bounce_points traced on the CPU), each a small light that lights
// evenly the way its wall faces and is hidden by the walls between (a hall past a fireball's
// door lit by the jamb it strikes). A point too faint here (under kBounceFaint) sends no ray.
const kBounceFaint = 0.002;
fn bounce_light(p: vec3f, n: vec3f) -> vec3f {
  var e = vec3f();
  let count = u32(bsp.bounce_info.x);
  for (var i = 0u; i < count; i++) {
    let a = bsp.bounce[i * 3u];
    let to = a.xyz - p;
    let d2 = max(dot(to, to), 0.25);
    let len = sqrt(d2);
    let dir = to / len;
    let cx = max(dot(bsp.bounce[i * 3u + 1u].xyz, -dir), 0.0);
    let cy = max(dot(n, dir), 0.0);
    let c = bsp.bounce[i * 3u + 2u].rgb * (a.w * cx * cy / d2);
    if (dot(c, vec3f(1.0)) < kBounceFaint) {
      continue;
    }
    let hidden = world_blocks(p, dir, max(len - 0.1, 0.0));
    e += select(c, vec3f(), hidden);
  }
  return e;
}
// r_raytrace 2: the shiny floors' reflections traced where the screen's march finds nothing.
fn traced_reflections() -> bool {
  return bsp.glow.y > 1.5;
}

// Whether light `l`'s shadows are traced: r_raytrace on, and not a glowing pool's (colour.w 1): a
// pool is a wide surface whose glow these points only stand in for, so it keeps its light as the
// shadow maps give it, unblocked by the ledge round its edge.
fn traced_light(l: Light) -> bool {
  return traced() && l.colour.w < 0.5;
}

// x: lit by the world alone, y: by the world and the moving casters. A light with no cube of the
// world (info.x < 0: one of the moment's over the lightmaps) is lit by the world everywhere, and
// its casters' cube is drawn to its reach. `rays` false: by the cubes even where r_raytrace would
// trace the light.
fn soft_shadow(q: vec3f, cube_far: f32, l: Light, spin: vec2f, rays: bool) -> vec2f {
#if rays
  if (rays && traced_light(l)) {
    return traced_shadow(l.pos.xyz + q, l, spin);
  }
#endif
  let d = length(q);
  let n = q / max(d, 1e-4);
  var far = cube_far;
  var world = 1.0;
  if (l.info.x >= 0.0) {
    world = world_lit(n, d / far - 0.004, i32(l.info.x));
  } else {
    far = max(l.pos.w, 1e-3);
  }
  let ref_depth = d / far - 0.004;
  let row = i32(l.more.x);
  if (row < 0 || world <= 0.0) {
    return vec2f(world);
  }
  // Hard edges (bsp_draw.hpp's Options::soft_casters off): the casters' cube one 2 x 2 compare.
  if (bsp.capsule_info.y > 0.5) {
    return vec2f(world, world * caster_lit(n, ref_depth, row));
  }
  // No caster nearer the light than the point, or none along a way the search reaches: nothing to
  // find (casters.hpp's caster_cones), the same answer as a search that finds none.
  if (d <= l.more.w || !in_caster_cone(n, row)) {
    return vec2f(world);
  }
  let size = max(l.more.y, 0.01);
  // A frame round the direction.
  let side = select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(n.y) > 0.9);
  let t = normalize(cross(n, side));
  let b = cross(n, t);
  let texel = 2.0 / f32(textureDimensions(caster_cubes).x / 6u);
  // The search: what could hide the light's disc lies within its size seen from blockers as near
  // the light as a fifth of the way (a direction's angle, the cube's own measure).
  let search = clamp(4.0 * size / max(d, 0.1), texel, 0.15);
  var blockers = 0.0;
  var found = 0.0;
  for (var i = 0u; i < kSearchTaps; i++) {
    let o = spun(kVogel8[i], spin) * search;
    let z = caster_nearest(n + t * o.x + b * o.y, row);
    if (z < ref_depth) {
      blockers += z;
      found += 1.0;
    }
  }
  if (found == 0.0) {
    return vec2f(world);
  }
  // The penumbra the blockers' mean distance casts, as an angle at the point.
  let db = max(blockers / found * far, 0.02);
  let pen = clamp(size * (d - db) / (db * d), texel * 0.75, 0.15);
  var lit = 0.0;
  for (var i = 0u; i < kFilterTaps; i++) {
    let o = spun(kVogel12[i], spin) * pen;
    lit += caster_lit(n + t * o.x + b * o.y, ref_depth, row);
  }
  return vec2f(world, world * lit / f32(kFilterTaps));
}

// LIGHT ACROSS A WATER SURFACE (render/wgsl/through_water.wgsl): a light on one side of a pool's
// level and a point on the other reach each other along a bent path, so a swimmer's shadow on the
// pool's floor falls where the bent rays put it, wobbling with the ripples, and a figure by a lamp
// under the water throws its shadow up into the room bent the other way. The first pool between
// them, or `crosses` false.
// How far `p` is under a drawn pool's surface, 0 over it to 1 kUnderPoolBlend m under, and 0 again
// past kUnderPoolDeep (a room under the pool's plan is not in it).
const kUnderPoolBlend = 0.3;
const kUnderPoolDeep = 4.0;
fn under_pool(p: vec3f) -> f32 {
  var most = 0.0;
  for (var i = 0u; i < u32(bsp.pool_info.x); i++) {
    let w = bsp.pools[i];
    let depth = w.level.x - p.y;
    if (depth <= 0.0 || depth > kUnderPoolDeep || p.x < w.box.x || p.x > w.box.z ||
        p.z < w.box.y || p.z > w.box.w) {
      continue;
    }
    most = max(most, smoothstep(0.0, kUnderPoolBlend, depth));
  }
  return most;
}

// Whether no light of the frame can reach `p` across a pool's surface: neither it nor any light
// (pool_info.z 0) lies in a pool's water. Asked once a pixel, before a loop over the lights.
fn clear_of_pools(p: vec3f) -> bool {
  return bsp.pool_info.z < 0.5 && !in_pool(p);
}
fn in_pool(p: vec3f) -> bool {
  for (var i = 0u; i < u32(bsp.pool_info.x); i++) {
    let w = bsp.pools[i];
    if (p.y < w.level.x && p.x >= w.box.x && p.x <= w.box.z && p.z >= w.box.y && p.z <= w.box.w) {
      return true;
    }
  }
  return false;
}

fn across_pools(light: vec3f, p: vec3f) -> Through {
  for (var i = 0u; i < u32(bsp.pool_info.x); i++) {
    let w = through_pool(light, p, bsp.pools[i], bsp.info2.x);
    if (w.crosses) {
      return w;
    }
  }
  return Through(p, 1.0, false);
}

// The moving casters' share of light `l` along the bent path to `p` over `w.cross`: the lamp's
// half straight at the crossing (its depth, a share of `far`), the far half marched at
// kBentSteps points, each hidden where the casters' cube saw something within kBentThick m short
// of it along its own line from the lamp (so the far half's caster is found where it stands, not
// where a straight line would put it), a little disc of taps each for a soft edge.
const kBentSteps = 6u;
const kBentThick = 0.6;
fn bent_casters(l: Light, w: Through, p: vec3f, far: f32, row: i32, spin: vec2f) -> f32 {
  let qc = w.cross - l.pos.xyz;
  var lit = caster_lit(qc, length(qc) / far - 0.004, row);
  let texel = 2.0 / f32(textureDimensions(caster_cubes).x / 6u);
  for (var k = 1u; k <= kBentSteps && lit > 0.0; k++) {
    let m = mix(w.cross, p, f32(k) / f32(kBentSteps + 1u));
    let qm = m - l.pos.xyz;
    let dm = length(qm);
    let n = qm / max(dm, 1e-4);
    let side = select(vec3f(0.0, 1.0, 0.0), vec3f(1.0, 0.0, 0.0), abs(n.y) > 0.9);
    let t = normalize(cross(n, side));
    let b = cross(n, t);
    var hid = 0.0;
    for (var i = 0u; i < 4u; i++) {
      let o = spun(kVogel8[i * 2u], spin) * texel * 1.5;
      let z = caster_nearest(n + t * o.x + b * o.y, row) * far;
      hid += select(0.0, 1.0, z < dm - 0.02 && z > dm - kBentThick);
    }
    lit *= 1.0 - hid * 0.25;
  }
  return lit;
}

// `soft_shadow` for a point `p` whose path from `l` crosses a pool (`w`): the walls' cube along the
// straight line (they stand still, and the pool's own walls hide the same either way), the
// moving casters along the bent path.
// The figures' part comes in by the light's share of them (more.z with a row: casters.hpp's
// hold_casters), so a light that starts or stops throwing them fades them in or out.
fn shadow_across(p: vec3f, cube_far: f32, l: Light, spin: vec2f, w: Through, rays: bool) -> vec2f {
  let q = p - l.pos.xyz;
  var r = vec2f(1.0);
  if (!w.crosses || (rays && traced_light(l))) {
    r = soft_shadow(q, cube_far, l, spin, rays);
  } else {
    var walls = l;
    walls.more.x = -1.0;
    let world = soft_shadow(q, cube_far, walls, spin, rays).x;
    if (l.more.x < 0.0 || world <= 0.0) {
      return vec2f(world);
    }
    let far = select(max(l.pos.w, 1e-3), cube_far, l.info.x >= 0.0);
    r = vec2f(world, world * bent_casters(l, w, p, far, i32(l.more.x), spin));
  }
  if (l.more.x >= 0.0) {
    r.y = mix(r.x, r.y, clamp(l.more.z, 0.0, 1.0));
  }
  return r;
}

// A capsule's share of the light along the bent path: the far half from `p` to the crossing, its
// penumbra the light's size scaled by how much of the whole way that half is, then the lamp's half.
fn capsule_across(p: vec3f, l: Light, lr: f32, w: Through, a: vec3f, b: vec3f, r: f32) -> f32 {
  let to_c = w.cross - p;
  let dc = length(to_c);
  let to_l = l.pos.xyz - w.cross;
  let dl = length(to_l);
  let whole = max(dc + dl, 1e-4);
  return capsule_one(p, to_c / max(dc, 1e-4), dc, lr * dc / whole, a, b, r) *
         capsule_one(w.cross, to_l / max(dl, 1e-4), dl, lr, a, b, r);
}

// AN AIMED LIGHT'S BEAM: a map's cone (40 degrees, its inner three quarters full, unless it says)
// is a disc with a band of a few degrees at its edge, and a lamp far past white on a near wall then
// shows a flat white plate with a hard rim. A real lamp's beam is brightest on its axis and fades
// out from it, so here the beam is a bell: a gaussian in the angle off the axis (in cosines,
// 1 - c grows as the angle squared), exp(-kSpotFade) of it left at the map's own edge, the last of
// it cut by kSpotEnd edges (in the same measure). `c` is the cosine off the light's axis; a light
// with no cone (spot.w -2) gives 1.
const kSpotFade = 2.0;
const kSpotEnd = 3.0;
// THE ROOM IN THE FACE (bsp_draw.hpp's Options::reflections, `sky_box.w` its strength, the look's
// r_reflections_strength): the scene kept a frame (render/wgsl/mirror.wgsl's `mirror_last`) along the ray the
// eye's bounces off `n` at `world`, by Fresnel (a dielectric's 4 % head on, all of it at a graze)
// and the gloss. Only SHINY faces: the gloss rises from nothing at roughness kShinyRough to all of
// it at 0, so rough stone and rough metal keep their own colour; the relief's roughness says how
// rough a texel is, and a face with no relief counts as rough (kPlainRough). FLOORS ONLY (turned up
// past kFloorUp): a wall at a graze mirrored the corridor beside it as a ghost copy. Under traced
// reflections (r_raytrace 2) a HARD floor (Frag::marks 8: stone, metal by its texture's name) is
// polished to kPolishedRough at most, so it shows a faint traced reflection; ground, wood and sand
// keep their own roughness, and the look below r_raytrace 2 is unchanged.
// Where the screen's march has nothing (the ray off the picture, as it is when the view tilts down
// at the floor; hidden; past its reach) or only a share near the picture's edge, the room round
// the eye fills the rest (render/wgsl/room_probe.wgsl, r_reflections_probe), so the reflection
// fades from the screen's into the cube's instead of vanishing.
const kShinyRough = 0.45;
const kPlainRough = 0.7;
const kPolishedRough = 0.25;
const kFloorUp = 0.7;
// A share of the room too faint to see: a wall as bright as white paper mirrored by it adds
// a two-thousandth of white, so such a pixel marches nothing.
const kFaintShare = 0.0005;
// The march: a classic room's reach, in steps that lengthen with the distance, and a hit only
// where the ray passes behind what the last frame drew by under a step and a half (so the beam in
// front of a wall is not taken for the wall behind it).
const kReflectReach = 30.0;
const kReflectSteps = 40;
// The screen's march along `r` from the camera-relative `rel`: rgb the colour, a its share.
fn room_on_screen(rel: vec3f, r: vec3f) -> vec4f {
  let dims = vec2f(textureDimensions(mirror_last));
  if (dims.x < 2.0) {
    return vec4f();
  }
  var last = 0.02;
  for (var i = 1; i <= kReflectSteps; i++) {
    let f = f32(i) / f32(kReflectSteps);
    let s = kReflectReach * f * sqrt(f);
    let m = mirror_at(rel + r * s);
    if (m.w == 0.0 || any(m.xy < vec2f(0.0)) || any(m.xy > vec2f(1.0))) {
      return vec4f();
    }
    let seen = textureLoad(mirror_last, vec2i(m.xy * dims), 0).a;
    if (seen > 0.0 && m.z > seen) {
      if (m.z - seen > max(0.1, 1.5 * (s - last))) {
        return vec4f();  // behind something nearer: what is there is hidden, not mirrored
      }
      var a = last;
      var b = s;
      for (var h = 0; h < 6; h++) {
        let mid = 0.5 * (a + b);
        let mh = mirror_at(rel + r * mid);
        let sh = textureLoad(mirror_last, vec2i(clamp(mh.xy, vec2f(0.0), vec2f(0.9999)) * dims),
                             0).a;
        if (sh > 0.0 && mh.z > sh) {
          b = mid;
        } else {
          a = mid;
        }
      }
      let uv = clamp(mirror_at(rel + r * b).xy, vec2f(0.0), vec2f(1.0));
      let c = textureSampleLevel(mirror_last, linear_clamp, uv, 0.0).rgb;
      let edge = min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y));
      let share = smoothstep(0.0, 0.08, edge) * (1.0 - smoothstep(0.6, 1.0, b / kReflectReach));
      return vec4f(c, share);
    }
    last = s;
  }
  return vec4f();
}
// r_raytrace 2's room in the face: the ray from the floor walked to the nearest face it meets
// (or a moving body), and that spot's colour taken from the last frame where the eye saw that
// very spot, else from the room round the eye at that spot rather than at a guessed reach. A ray
// that meets nothing within the reach falls back to the cube's own march (the far walls, the sky).
const kReflectSeen = 0.03;  // how far, as a share of its distance, the frame's depth may be off
fn room_traced(world: vec3f, n: vec3f, rel: vec3f, r: vec3f) -> vec4f {
  let t = world_nearest(world + n * kRayStartM, r, kReflectReach);
  if (t >= kReflectReach) {
    return probe_along(room_probe, linear_clamp, rel, r, kReflectReach);
  }
  let p = rel + n * kRayStartM + r * t;
  let dims = vec2f(textureDimensions(mirror_last));
  let m = mirror_at(p);
  if (dims.x >= 2.0 && m.w > 0.0 && all(m.xy >= vec2f(0.0)) && all(m.xy <= vec2f(1.0))) {
    let last = textureLoad(mirror_last, vec2i(clamp(m.xy, vec2f(0.0), vec2f(0.9999)) * dims), 0);
    // The eye saw that very spot last frame (its depth agrees): its colour as drawn then.
    if (last.a > 0.0 && abs(last.a - m.z) < max(0.1, kReflectSeen * m.z)) {
      return vec4f(last.rgb, 1.0);
    }
  }
  if (textureDimensions(room_probe).x < 2u) {
    return vec4f();
  }
  return vec4f(textureSampleLevel(room_probe, linear_clamp, p, 0.0).rgb, 1.0);
}
fn room_in_face(world: vec3f, n: vec3f, eye_dir: vec3f, rough_map: f32, has_map: bool,
                polished: bool) -> vec3f {
  let k = bsp.sky_box.w;
  if (k <= 0.0 || second_view() || n.y < kFloorUp) {
    return vec3f();
  }
  var rough = select(kPlainRough, rough_map, has_map);
#if rays
  if (polished && traced_reflections()) {
    rough = min(rough, kPolishedRough);
  }
#endif
  let shine = clamp((kShinyRough - rough) / kShinyRough, 0.0, 1.0);
  let gloss = shine * shine;
  if (gloss < 0.01) {
    return vec3f();
  }
  let cos_i = clamp(dot(n, -eye_dir), 0.0, 1.0);
  let fresnel = 0.04 + 0.96 * pow(1.0 - cos_i, 5.0);
  let share = fresnel * gloss * k;
  if (share < kFaintShare) {
    return vec3f();
  }
  let rel = world - frame.eye.xyz;
  let r = reflect(eye_dir, n);
  let screen = room_on_screen(rel, r);
  var c = screen.rgb * screen.a;
  if (screen.a < 0.999) {
#if rays
    var cube: vec4f;
    if (traced_reflections()) {
      cube = room_traced(world, n, rel, r);
    } else {
      cube = probe_along(room_probe, linear_clamp, rel, r, kReflectReach);
    }
#else
    let cube = probe_along(room_probe, linear_clamp, rel, r, kReflectReach);
#endif
    c += cube.rgb * (cube.a * (1.0 - screen.a));
  }
  return c * share;
}

// The face's own flat normal from the world's screen derivatives, on the side of `toward`.
fn flat_normal(dpx: vec3f, dpy: vec3f, toward: vec3f) -> vec3f {
  let c = cross(dpx, dpy);
  if (dot(c, c) < 1e-20) {
    return toward;
  }
  let f = normalize(c);
  return select(-f, f, dot(f, toward) >= 0.0);
}

fn spot_edge(l: Light, c: f32) -> f32 {
  let outer = l.spot.w;
  if (outer < -1.5) {
    return 1.0;
  }
  let x = (1.0 - c) / max(1.0 - outer, 1e-4);
  return exp(-kSpotFade * x) * (1.0 - smoothstep(kSpotEnd - 1.0, kSpotEnd, x));
}

// THE FIGURES' SHADOWS OVER THE LIGHTMAPS (bsp_draw.hpp's Options::lightmap_shadows, `detail.w`
// 1): the light of the lightmaps' (their units) the moving casters hide at `p` (on the face of
// normal `nf`), by the lights nearest the eye, so a figure darkens the floor by what of the room's
// light it hides and no more (0 where no picked light reaches).
// `no_pool`: no light that throws them reaches a pool's water (BspDraw::figures_dry), a constant
// the compiler drops the way through the surface by.
fn figures_hidden(p: vec3f, nf: vec3f, spin: vec2f, no_pool: bool) -> f32 {
  var full = 0.0;
  var left = 0.0;
  // The lights whose way here may cross a pool's surface, a bit each: those in its water, and from
  // under it those that reach it.
  var bends = 0u;
  if (!no_pool) {
    bends = u32(bsp.figure_corner.w) | select(0u, u32(bsp.figure_per_m.w), in_pool(p));
  }
  // The lights that can hide something here; through a pool's surface, any of them.
  var asked = figure_cell(p) | bends;
  while (asked != 0u) {
    let i = firstTrailingBit(asked);
    asked &= asked - 1u;
    let lamp = bsp.figure_lights[i * 2u];
    let q = p - lamp.xyz;
    let d2 = dot(q, q);
    let reach = lamp.w;
    if (d2 >= reach * reach) {
      continue;
    }
    let d = sqrt(d2);
    let flat = max(dot(nf, -q / max(d, 1e-4)), 0.0);
    if (flat <= 0.0) {
      continue;
    }
    // No figure in the straight way from the light (figure_cells.hpp): it hides nothing
    // here, unless its light comes bent through a pool. Most pixels of most frames end here.
    let row = bsp.figure_lights[i * 2u + 1u];
    let clear = !figure_in_way(i, q, d / reach);
    let dry = ((bends >> i) & 1u) == 0u;
    if (clear && dry) {
      continue;
    }
    let l = lights[u32(row.x)];
    var bent = Through(p, 1.0, false);
    if (!dry) {
      bent = across_pools(l.pos.xyz, p);
      if (clear && !bent.crosses) {
        continue;
      }
    }
    // What the light gave this face in the lightmap: a map's light (colour.w 0) as its game baked
    // it, straight down to nothing at its value in units (the sphere's reach is 1.5 times it) and
    // half lit edge-on, in the lightmaps' units (128 = 1); so a figure hides no more of a torch
    // than the torch lit there, and casts nothing where the walls' baked shadow holds none of it.
    // Others (a moment's light) by their own fall-off.
    var strength = 0.0;
    if (l.colour.w < 0.5) {
      let end = reach / 1.5;  // where its light ends, m (lights.cpp: value / wait units)
      let tint = dot(l.colour.rgb, kLuma) / max(max(l.colour.r, max(l.colour.g, l.colour.b)), 1e-6);
      strength = max(end - d, 0.0) / kUnitM / 128.0 * (0.5 + 0.5 * flat) * tint;
    } else {
      let r = d / reach;
      let r4 = r * r * r * r;
      let window = (1.0 - r4) * (1.0 - r4);
      strength = dot(l.colour.rgb, kLuma) * window / (d2 + max(l.info.y, 0.04)) * flat;
    }
    if (strength <= 0.0) {
      continue;
    }
    // By the cubes, r_raytrace on or off: the walls' part is baked in the lightmap, and a figure's
    // own shape in the casters' cube is truer than the capsules the rays would meet.
    let seen = shadow_across(p, reach, l, spin, bent, false);
    full += strength * seen.x;
    left += strength * seen.y;
  }
  if (full <= 1e-5) {
    return 0.0;
  }
  return full - left;
}

// The share of the lightmap's light `lit` the figures leave where they hide `hidden` of it: the
// hidden light, at most what the lightmap holds (a light the map's own bake left dimmer), less
// what the room bounces back into the shadow (kShadowBounce of it): a lamp's light lands on the
// floor and walls round the figure and comes back in, so a shadow is never the black of no light
// at all, even where one lamp is all the lightmap holds.
fn shadow_share(hidden: f32, lit: vec3f) -> f32 {
  let have = max(dot(lit, kLuma), 1e-4);
  return 1.0 - min(hidden, have) * (1.0 - kShadowBounce) / have;
}

// The figures' share of the lightmap's light `lit`, read where the figures' own pass worked it out.
fn lightmap_shadow(in: Frag, lit: vec3f) -> f32 {
  let at = min(vec2i(in.clip.xy), vec2i(textureDimensions(figure_hidden)) - 1);
  return shadow_share(textureLoad(figure_hidden, at, 0).r, lit);
}

// A unit normal packed in one float the figures' target keeps exactly: its octahedral square at 12
// bits an axis, plus 1 (0 is "no face").
fn figure_normal_pack(n: vec3f) -> f32 {
  let a = n / (abs(n.x) + abs(n.y) + abs(n.z));
  var o = a.xy;
  if (a.z < 0.0) {
    o = (1.0 - abs(a.yx)) * select(vec2f(-1.0), vec2f(1.0), a.xy >= vec2f(0.0));
  }
  let q = vec2u(clamp(round((o * 0.5 + 0.5) * 4095.0), vec2f(0.0), vec2f(4095.0)));
  return 1.0 + f32(q.x * 4096u + q.y);
}

fn figure_normal_unpack(w: f32) -> vec3f {
  let k = u32(w - 1.0);
  let o = vec2f(f32(k >> 12u), f32(k & 4095u)) / 4095.0 * 2.0 - 1.0;
  var n = vec3f(o, 1.0 - abs(o.x) - abs(o.y));
  if (n.z < 0.0) {
    n = vec3f((1.0 - abs(n.yx)) * select(vec2f(-1.0), vec2f(1.0), n.xy >= vec2f(0.0)), n.z);
  }
  return normalize(n);
}

// The share of a hidden lamp's light that reaches a figure's shadow anyway, bounced off the room
// round it (lightmap_shadow): a lit room's shadows keep about a third of the light beside them.
const kShadowBounce = 0.35;

// THE MOVING CASTERS' SHARE OF THE ROOM'S OWN LIGHT: a body standing in the light hides the light
// bounced round the room from what is under it too (the light reaching the floor from the
// hemisphere he stands in), most of it from the way the nearest lights come. So the bounce and the
// floor of light are dimmed by capsule_info.w of the share of the casters' lights he hides here:
// 0 unless bsp_draw.hpp's Options::fill_shadows asks for it, since a shadow in the bounce reads as
// one cast by no light.
// A figure's capsule shadows nothing further than this from its middle (squared, m^2).
const kCapsuleReach2 = 36.0;

// An orthographic map's lit share at `p` over a 3 x 3 spread of `spread` m.
fn ortho_lit(j: Job, layer: i32, p: vec3f, spread: f32) -> f32 {
  let q = p - j.o.xyz;
  let x = dot(q, j.x.xyz) / j.o.w;
  let y = dot(q, j.y.xyz) / j.o.w;
  let z = (dot(q, j.z.xyz) + j.info.y) / (2.0 * j.info.y);
  let step = spread / j.o.w * 0.5;
  var lit = 0.0;
  for (var dy = -1; dy <= 1; dy++) {
    for (var dx = -1; dx <= 1; dx++) {
      let uv = vec2f(0.5 + 0.5 * x + f32(dx) * step, 0.5 - 0.5 * y + f32(dy) * step);
      lit += textureSampleCompareLevel(orthos, shadow_cmp, uv, layer, z - 0.0015);
    }
  }
  return lit / 9.0;
}

// The share of the sun the moving casters leave `p` (1 outside their tile round the eye): the
// tile's 2 x 2 compare, kept half a texel inside it.
fn sun_casters_lit(p: vec3f) -> f32 {
  let j = bsp.sun_caster;
  if (j.info.z < 0.5) {
    return 1.0;
  }
  let q = p - j.o.xyz;
  let x = dot(q, j.x.xyz) / j.o.w;
  let y = dot(q, j.y.xyz) / j.o.w;
  if (abs(x) >= 1.0 || abs(y) >= 1.0) {
    return 1.0;
  }
  let z = (dot(q, j.z.xyz) + j.info.y) / (2.0 * j.info.y);
  let dims = vec2f(textureDimensions(caster_cubes));
  let face = dims.x / 6.0;
  let half = 0.5 / face;
  let uv = clamp(vec2f(0.5 + 0.5 * x, 0.5 - 0.5 * y), vec2f(half), vec2f(1.0 - half));
  let row = dims.y / face - 1.0;
  return textureSampleCompareLevel(caster_cubes, shadow_cmp, (vec2f(0.0, row) + uv) * face / dims,
                                   0, z - 0.0005);
}

fn hash12(p: vec2f) -> f32 {
  let q = fract(p * vec2f(0.1031, 0.1030));
  let r = q + dot(q, q.yx + 33.33);
  return fract((r.x + r.y) * r.x);
}

struct FsOut {
  @location(0) colour: vec4f,
  @location(1) motion: vec4f,
  @location(2) mask: vec4f,
};

// A SECOND VIEW of the map (bsp_views.hpp: the water's planar mirror, the view up from under it)
// carries its clip plane in the frame's sixth plane, all zero in the frame's own view: what lies
// on its far side is dropped, and the sky's pixels keep an alpha of 0 for the reader to fill.
fn second_view() -> bool {
  return any(frame.planes[5] != vec4f());
}

// A second view read small or rippled (the water's, the room probe's: bsp_views.cpp's `stage` marks
// its fifth plane): no parallax in it and few taps along a slant.
const kCoarseTaps = 2.0;
fn coarse_view() -> bool {
  return second_view() && frame.planes[4].x > 0.5;
}

// A mirror of the level alone (Options::mirror_level): none of the moment's lights in it.
fn still_view() -> bool {
  return second_view() && frame.planes[4].y > 0.5;
}

// THE FRAGMENT STAGE, AN ENTRY A LOOK. A pipeline's entry reaches only its own look's code, so the
// source a GPU's compiler is handed for it holds nothing of another look (the shader compiler
// emits what an entry reaches, and no more): `fs_lit` the modern look lit in real time (its usual
// frame), `fs_modern` the modern look by the light its faces carry (lightmaps, the rebake), `fs_gl` the classic look as the 3D cards drew it, `fs_soft` as the software renderers
// did; `fs_over_*` each look's see-through pass. bsp_draw.cpp picks one a frame from the staged
// uniforms (`world_look`), so no entry tests which look it is. What the looks share is below as
// plain functions; tests/bsp_bsp_shader_test.cpp holds each entry to its own.
//
// The software look's face numbers ("bsp.ids"): the face's number where it is the nearest.
@fragment
fn fs_ids(in: SoftIo) -> @location(0) vec4f {
  return vec4f(f32(in.face >> 2u), 0.0, 0.0, 1.0);
}

// The same for the see-through faces ("bsp.ids.over"), drawn with no depth test: a see-through
// face's run on a row is the whole face's, whatever stands before it, so only the side facing
// the eye writes.
@fragment
fn fs_ids_over(in: SoftIo) -> @location(0) vec4f {
  if (dot(in.nrm, frame.eye.xyz - in.world) < 0.0) {
    discard;
  }
  return vec4f(f32(in.face >> 2u), 0.0, 0.0, 1.0);
}

// Whether kind `k` is a liquid's (a warped face's).
fn is_liquid(k: u32) -> bool {
  return k == kWater || k == kSlime || k == kLava || k == kWarp || k == kTele || k == kWarpGlass ||
         k == kWarpGlassThin;
}

// Whether kind `k` may carry its own face's opacity (DrawVertex::lm): a liquid with no see-through
// kind of its own.
fn own_kind(k: u32) -> bool {
  return is_liquid(k) && k != kWarpGlass && k != kWarpGlassThin;
}

// How opaque kind `k`'s faces are drawn (bsp.liquid_alpha; water's for a warped face of no liquid).
fn liquid_alpha_of(k: u32) -> f32 {
  let a = bsp.liquid_alpha;
  return select(select(select(a.x, a.w, k == kTele), a.z, k == kLava), a.y, k == kSlime);
}

// A liquid face's own opacity where its kind is drawn at it (`bsp.faces.x`, its kind's alpha 1) and
// its map marks one (draw_data.hpp's DrawVertex: `lm` -1 and the opacity), else 1.
fn own_alpha(in: Frag) -> f32 {
  if (bsp.faces.x < 0.5 || !own_kind(in.kind) || liquid_alpha_of(in.kind) < 1.0 ||
      in.lm.x > -0.5 || in.lm.x < -1.5 || in.lm.y < 0.0) {
    return 1.0;
  }
  return in.lm.y;
}

// WHAT A PASS LEAVES OUT before it shades: a second view's far side (most of a mirror's
// fragments); from above, the sky faces and the faces turned away, so the floors show; and by the
// face's own opacity `own` (bsp_draw.hpp's Options::face_alpha), a see-through one in the world's
// pass, a whole one in the see-through pass.
fn left_out(in: Frag, own: f32, see_through: bool) -> bool {
  if (second_view() && dot(frame.planes[5].xyz, in.world) + frame.planes[5].w < 0.0) {
    return true;
  }
  if (bsp.detail.z > 0.5 && (in.kind == kSky || dot(in.nrm, frame.eye.xyz - in.world) < 0.0)) {
    return true;
  }
  if (!see_through) {
    return own < 1.0;
  }
  return own >= 1.0 && bsp.faces.x > 0.5 && own_kind(in.kind) && liquid_alpha_of(in.kind) >= 1.0;
}

// The colour target holds half floats: a brighter texel (a lamp's face under its own lightmap in
// daylight units) would store as infinity, which the bloom's average turns to NaN and spreads over
// the screen. Its motion with it: how far the face moved on the screen as the camera did, the sky as
// a thing at infinity (a mover's own move is left out), which the temporal resolves and the made
// frames find the last frame's picture by.
fn storable(in: Frag, shaded: FsOut) -> FsOut {
  var out = shaded;
  if (bsp.after.x > 0.5) {
    let rel = vec4f(in.world - frame.eye.xyz, select(1.0, 0.0, in.kind == kSky));
    out.motion = vec4f(screen_motion(frame, rel, in.clip.xy), 0.0, 0.0);
  }
  out.colour = vec4f(min(out.colour.rgb, vec3f(kMaxHalf)), out.colour.a);
  return out;
}

// THE FOG every look draws: the map's flat fog (render/view.hpp's `FlatFog`) over every face but
// the sky's mask, a sky face taking its share over the sky: the light in it along this pixel's ray
// where it is a living one (render/living_fog.hpp), else its one colour. With none the colour comes
// back as it came, so a map with no fog draws the bits it drew.
fn flat_fogged(in: Frag, shaded: FsOut) -> FsOut {
  var out = storable(in, shaded);
  if (out.mask.x < 0.5) {
    let d = length(in.world - frame.eye.xyz);
    let far = select(d, 1e30, in.kind == kSky);
    out.colour = vec4f(flat_fog_at(out.colour.rgb, in.clip.xy * frame.size.zw, far), out.colour.a);
  }
  return out;
}

// The modern look's fog after it: the fog in an area (render/fog.hpp; bsp_fog.hpp's volumes), the
// dust of a hall, the haze over a pool of slime.
fn area_fogged(in: Frag, fogged: FsOut) -> FsOut {
  var out = fogged;
  if (out.mask.x < 0.5) {
    let d = length(in.world - frame.eye.xyz);
    out.colour = vec4f(area_fog(out.colour.rgb, in.clip.xy * frame.size.zw, d), out.colour.a);
  }
  return out;
}

// A room kept for the panes that mirror it (bsp_glass.hpp).
fn kept_view() -> bool {
  return second_view() && frame.planes[4].x > 1.5;
}

// A second view's sky pixels keep an alpha of 0 for the reader to fill; in a kept room the sky a
// map's own picture shows has it too: it is far off, no wall where its faces stand.
fn sky_keyed(in: Frag, fogged: FsOut) -> FsOut {
  var out = fogged;
  if (second_view() && (out.mask.x > 0.5 || (kept_view() && in.kind == kSky))) {
    out.colour.a = 0.0;
  }
  return out;
}

// How opaque a see-through face is drawn: its own opacity `own`, its kind's, a window's.
fn see_through_alpha(in: Frag, own: f32) -> f32 {
  if (in.kind == kGlass || in.kind == kGlassThin || in.kind == kWarpGlass ||
      in.kind == kWarpGlassThin) {
    return select(2.0 / 3.0, 1.0 / 3.0, in.kind == kGlassThin || in.kind == kWarpGlassThin);
  }
  return select(liquid_alpha_of(in.kind), own, own < 1.0);
}

// Whether the see-through faces blend in the display's values, as the classic games' renderers
// did: over a copy of the frame behind (bound in rebake_bounce's place for the pass), the result
// written whole. Never in a second view.
fn display_blends() -> bool {
  return bsp.faces.z > 0.5 && !second_view();
}

// `c` (its alpha the face's opacity) blended so over the frame behind the pixel.
fn display_blended(in: Frag, c: vec4f) -> vec4f {
  let w = white_luminance() * bsp.info2.w;
  let behind = textureLoad(rebake_bounce, vec2i(in.clip.xy), 0).rgb;
  let s = linear_to_srgb(c.rgb / w);
  let b = linear_to_srgb(behind / w);
  return vec4f(srgb_to_linear(mix(b, s, c.a)) * w, 1.0);
}

// The software look's own blend: through the game's blend table when the scene has one.
fn soft_display_blended(in: Frag, c: vec4f) -> vec4f {
  if (bsp.soft.w > 0.5 && soft_blends()) {
    let w = white_luminance() * bsp.info2.w;
    let behind = textureLoad(rebake_bounce, vec2i(in.clip.xy), 0).rgb;
    return vec4f(soft_blend(c.rgb / w, behind / w, c.a > 0.5) * w, 1.0);
  }
  return display_blended(in, c);
}

// WHERE A PIXEL READS ITS FACE'S TEXTURE, the same for every look once the look has rippled the
// coordinate: the footprint, the face's slope in the world, a lightmap's 1.
struct Tap {
  st: vec2f,  // the texels (mip 0), rippled on a liquid
  dx: vec2f,
  dy: vec2f,
  lod: f32,
  dpx: vec3f,
  dpy: vec3f,
  // A lightmap's 1 (and a light in its units): a white face as the open day lights it, times the
  // brightness (the eye adapted to a dim room).
  white: f32,
  eye_dir: vec3f,
};

// A coordinate the rasterizer left not a number (seen on a sliver of a triangle edge on, a pixel
// now and then) reads the texture's corner: one wrong texel, never a NaN the bloom would smear
// over the picture.
fn sound_st(in: Frag) -> vec2f {
  return select(vec2f(0.0), in.st, finite2(in.st));
}

// The ripple of a liquid's texture every look but the GL look's grid draws: a sine across it.
fn sine_warped(st: vec2f) -> vec2f {
  return st + 8.0 * sin(st.yx * (6.2831853 / 128.0) + vec2f(bsp.info2.x));
}

// The mip a pixel's footprint at `st` reads (Tap::lod).
fn tap_lod(st: vec2f) -> f32 {
  let dx = select(vec2f(0.0), dpdx(st), finite2(dpdx(st)));
  let dy = select(vec2f(0.0), dpdy(st), finite2(dpdy(st)));
  return log2(max(max(length(dx), length(dy)), 1e-6));
}

// The tap at `st`; a pixel the texture's cover cuts away is dropped here.
fn tapped(in: Frag, st: vec2f) -> Tap {
  var k: Tap;
  k.st = st;
  // A neighbour's broken coordinate breaks the derivatives too: a pixel without them is sharp.
  k.dx = select(vec2f(0.0), dpdx(st), finite2(dpdx(st)));
  k.dy = select(vec2f(0.0), dpdy(st), finite2(dpdy(st)));
  k.lod = log2(max(max(length(k.dx), length(k.dy)), 1e-6));
  k.dpx = dpdx(in.world);
  k.dpy = dpdy(in.world);
  // see-through: cut
  if (cover_at(st, in.rect, k.lod) < 0.5) {
    discard;
  }
  k.white = white_luminance() * bsp.info2.w;
  k.eye_dir = normalize(in.world - frame.eye.xyz);
  return k;
}

// Whether a sky face is drawn in the sky's one colour: r_fastsky, or a map that plays its own sky
// over the finished frame, in the water's mirror and the room probe, which never see that sky.
fn flat_sky() -> bool {
  return bsp.fast_sky.w > 0.5 || (bsp.fast_sky.w < -0.5 && coarse_view());
}

// The sky's one colour, nothing behind it.
fn fast_sky(white: f32) -> vec4f {
  return vec4f(bsp.fast_sky.rgb * white, 1);
}

// The map's own sky box when it has one, else the sky texture's two scrolling layers: both
// linear reads of sRGB textures, so neither is decoded again.
fn map_sky(eye_dir: vec3f, white: f32) -> vec4f {
  return map_sky_at(sky_texel(eye_dir), eye_dir, white);
}
// The same with the two layers' texel at hand.
fn map_sky_at(uv: vec2f, eye_dir: vec3f, white: f32) -> vec4f {
  return vec4f(mix(classic_sky(uv), sky_box_at(eye_dir), bsp.sky_box.x) * white, 1);
}

// The face's own normal, toward the eye.
fn facing(in: Frag, eye_dir: vec3f) -> vec3f {
  let ng = normalize(in.nrm);
  return select(ng, -ng, dot(ng, eye_dir) > 0.0);
}

// A face's painted colour and its glowing share, before any light.
struct Paint {
  albedo: vec3f,
  glow: f32,
  finish: f32,  // the finish's brightness (Frag::marks), 0 none
};

fn painted(in: Frag, tx: vec4f) -> Paint {
  var p: Paint;
  p.albedo = tx.rgb;
  // A glowing texel's share (alpha 1 a glowing one; filtering blends it with its neighbours).
  p.glow = smoothstep(0.1, 0.9, tx.a);
  p.finish = 0.0;
#if !dull
  if ((in.marks & 1u) != 0u) {
    p.finish = tx.a;
    p.glow = 0.0;
  }
#endif
  // r_drawflat: a solid face in its one colour, a floor's or a wall's, under the same light.
  if (in.kind == kSolid) {
    p.albedo = repainted(p.albedo);
    let is_floor = normalize(in.nrm).y > 0.70710678;
    let fc = select(bsp.flat_wall, bsp.flat_floor, is_floor);
    if (fc.w > 0.5) {
      p.albedo = fc.rgb;
      p.glow = 0.0;
      p.finish = 0.0;
    }
  }
  return p;
}

// Whether the face is drawn as painted, no light or shade on it: a liquid, a window, and with
// r_fullbright a solid face too.
fn unlit(in: Frag) -> bool {
  return is_liquid(in.kind) || in.kind == kGlass || in.kind == kGlassThin ||
         (in.kind == kSolid && bsp.detail.y > 0.5);
}

// The texel every look but the GL look reads: never finer than r_picmip's mip, filtered by hand
// when the frame asks (`info3.w`).
fn plain_texel(in: Frag, st: vec2f, k: Tap) -> vec4f {
  if (bsp.info3.w > 0.5) {
    return filtered(st, in.rect, k.dx, k.dy);
  }
  return texel(st, in.rect, max(k.lod, bsp.detail.x));
}

// The same in the modern look, by the sampler (`filtered_fast`).
fn modern_texel(in: Frag, st: vec2f, k: Tap) -> vec4f {
  if (bsp.info3.w > 0.5) {
    let most = clamp(bsp.classic.z, 1.0, 16.0);
    return filtered_fast(st, in.rect, k.dx, k.dy,
                         select(most, min(most, kCoarseTaps), coarse_view()));
  }
  return texel(st, in.rect, max(k.lod, bsp.detail.x));
}

// A terrain's second picture (draw_data.hpp's kKindBlends) mixed over the face's texel `first` by
// its alpha times the corners', in the display's values, as its material blends it.
fn blended(in: Frag, first: vec4f, st: vec2f, k: Tap) -> vec4f {
  let frame = (in.marks >> 6u) & 1023u;
  if (frame == 0u || frame >= arrayLength(&frames)) {
    return first;
  }
  let rect = frames[frame - 1u];
  let across = frames[frame].xy * rect.zw / in.rect.zw;  // its texels a texel of the face's
  let over = filtered_fast(st * across, rect, k.dx * across, k.dy * across, kCoarseTaps);
  let share = clamp(over.a * in.highlight, 0.0, 1.0);
  let mixed = mix(linear_to_srgb(first.rgb), linear_to_srgb(over.rgb), share);
  return vec4f(srgb_to_linear(mixed), first.a * (1.0 - share));
}

// The picture that slides and sways behind the face's own (draw_data.hpp's kKindReflectRuns), now:
// its place at `rect`, the two rows of `frames` after it how it moves. The sway turns once in 1024
// map units, across the plan for one axis and up for the other.
fn running_picture(in: Frag, k: Tap, rect: vec4f, frame: u32) -> vec3f {
  let how = frames[frame];
  let sway = frames[frame + 1u];
  let now = max(bsp.info2.x, 0.0);
  let turn = vec2f(in.world.x + in.world.y, in.world.z) / (1024.0 * kUnitM) + fract(now * sway.z) + sway.w;
  let across = how.xy * rect.zw / in.rect.zw;  // its texels a texel of the face's
  let at = k.st * across + (fract(how.zw * now) + sin(turn * 6.2831853) * sway.xy) * rect.zw;
  return filtered_fast(at, rect, k.dx * across, k.dy * across, kCoarseTaps).rgb;
}

// THE FINISH (Frag::marks): what its material lays over the face's picture, times the finish's
// brightness (the texel's alpha), each a pixel on the texel's own normal:
// - the highlight (`highlight`, worked out at the face's corners as the material does), times the
//   face's light `e`;
// - the picture that runs behind the face's own (`running_picture`), as a reflection's is laid;
// - the reflection: its picture read where the eye's ray mirrored in the face points (the middle
//   of the picture straight back at the eye), under `e` when the map's light lights it, else at
//   full light (a face with no lightmap's).
// Each is laid as a face's colour is (`lit_face`), in the display's values.
fn finish_lit(in: Frag, f: ModernFace, e: vec3f) -> vec3f {
  if ((in.marks & 1u) == 0u) {
    return vec3f();
  }
  var c = vec3f();
  let to_eye = -f.k.eye_dir;
  if ((in.marks & 2u) != 0u) {
    // The highlight and the face are one sum that cannot pass full light: past it, the face
    // gains nothing.
    let s = linear_to_srgb(f.albedo);
    let cap = vec3f(bsp.veil.w) / max(e, vec3f(1e-4));
    let lit = min(s + vec3f(f.finish * in.highlight), max(cap, s));
    c += max(lit_face(srgb_to_linear(lit), e) - lit_face(f.albedo, e), vec3f(0.0));
  }
  let frame = in.marks >> 6u;
  if (frame != 0u && frame <= arrayLength(&frames)) {
    let rect = frames[frame - 1u];
    var seen: vec3f;
    if ((in.marks & 16u) != 0u) {
      seen = running_picture(in, f.k, rect, frame);
    } else {
      let r = f.nm * (2.0 * dot(f.nm, to_eye)) - to_eye;
      let slid = fract(frames[frame].zw * max(bsp.info2.x, 0.0));
      let at = fract(vec2f(0.5 + r.z * 0.5, 0.5 - r.y * 0.5) + slid);
      seen = sampled(at * rect.zw, rect, 0u).rgb;
    }
    let laid = srgb_to_linear(linear_to_srgb(seen) * f.finish);
    // unlit, it shows as a face the map left at full light does
    c += lit_face(laid, select(vec3f(bsp.veil.w), e, (in.marks & 4u) != 0u));
  }
  return c;
}

// The material's highlight at `p` on normal `n`: its one fixed light (kShineLight, the engine's
// metres) mirrored in the face toward the eye, to the fourth power.
const kShineLight = vec3f(-24.0, 2.4, 49.5);
fn highlight(p: vec3f, n: vec3f) -> f32 {
  let to_light = normalize(kShineLight - p);
  let mirrored = n * (2.0 * dot(n, to_light)) - to_light;
  let toward = max(dot(mirrored, normalize(frame.eye.xyz - p)), 0.0);
  let squared = toward * toward;
  return squared * squared;
}

// ── THE MODERN LOOK ──────────────────────────────────────────────────────────────────────────

// A modern face up to its light: `done` when the pixel is final already (the sky, a teleporter,
// a face drawn as painted), else its relief, its paint and where it stands.
struct ModernFace {
  done: bool,
  out: FsOut,
  k: Tap,
  st: vec2f,  // the tap's texels after the parallax
  ng: vec3f,  // the face's own normal, toward the eye
  nm: vec3f,  // the texel's own
  rough: f32,
  gloss_rough: f32,  // the baked roughness as made: what a reflection reads
  cavity: f32,
  relief: bool,
  albedo: vec3f,
  glow: f32,
  finish: f32,  // Paint::finish
};

fn modern_face(in: Frag) -> ModernFace {
  var f: ModernFace;
  f.done = true;
  f.out.motion = vec4f();
  f.out.mask = vec4f();
  let t = bsp.info2.x;
  var st = sound_st(in);
  if (is_liquid(in.kind)) {
    st = sine_warped(st);
  }
  let k = tapped(in, st);
  f.k = k;
  let lod = k.lod;
  let dx = k.dx;
  let dy = k.dy;
  let dpx = k.dpx;
  let dpy = k.dpy;
  let white = k.white;
  let eye_dir = k.eye_dir;

#if !solid
  if (in.kind == kSky) {
    if (flat_sky()) {
      f.out.colour = fast_sky(white);
    } else if (bsp.info4.y > 0.5) {
      f.out.colour = map_sky(eye_dir, white);  // the pack's sky, as the classic look draws it
    } else {
      f.out.mask = vec4f(1.0);
      f.out.colour = vec4f(0.0, 0.0, 0.0, 1.0);
    }
    return f;
  }

  // sky_turn[2].w: 0 the field lit full, 1 the warped picture, 2 the field lit by its room, 3 the
  // other side: the view through it (r_teleports_view), drawn at the frame's size and bound in
  // rebake_bounce's place for these faces alone, read texel for pixel.
  let tele_mode = bsp.sky_turn[2].w;
  if (in.kind == kTele && tele_mode > 2.5) {
    let size = vec2i(textureDimensions(rebake_bounce)) - vec2i(1);
    let at = clamp(vec2i(in.clip.xy), vec2i(0), size);
    f.out.colour = vec4f(textureLoad(rebake_bounce, at, 0).rgb, 1.0);
    return f;
  }
  if (in.kind == kTele && (tele_mode < 0.5 || tele_mode > 1.5)) {
    var nt = normalize(in.nrm);
    if (dot(nt, eye_dir) > 0.0) {
      nt = -nt;
    }
    // Lit by the room it stands in, as a painted face is (r_teleports_lit): never brighter than
    // its lights make it.
    let lit = select(vec3f(1.0), tele_light(in.styles), tele_mode > 1.5);
    f.out.colour = vec4f(teleport(in.world, nt, eye_dir, t) * lit * white, 1.0);
    return f;
  }
#endif

  // ── The relief: the face's texture axes in the world, the parallax, the texel's own normal ──
  var ng = normalize(in.nrm);
  if (dot(ng, eye_dir) > 0.0) {
    ng = -ng;
  }
  var nm = ng;
  var rough = 1.0;
  var gloss_rough = kPlainRough;
  var cavity = 1.0;
  let r1 = cross(dpy, ng);
  let r2 = cross(ng, dpx);
  let det = dot(dpx, r1);
  let relief = in.kind == kSolid && bsp.info5.z > 0.0 && abs(det) > 1e-14;
  if (relief) {
    // The world gradients of s and t (texels a metre, in the face's plane).
    let gs = (dx.x * r1 + dy.x * r2) / det;
    let gt = (dx.y * r1 + dy.y * r2) / det;
    let ks = u32(clamp(lod, 0.0, f32(textureNumLevels(surface) - 1u)));
    let dist = length(in.world - frame.eye.xyz);
    let reach = bsp.info4.z;
    let depth = bsp.info5.w * (1.0 - smoothstep(0.6 * reach, reach, dist));
    if (depth > 0.0 && !coarse_view()) {
      let v = -eye_dir;
      let vz = max(dot(v, ng), 0.1);
      let flat = v - dot(v, ng) * ng;
      let per = -vec2f(dot(gs, flat), dot(gt, flat)) / vz;
      st = parallax(st, in.rect, ks, per, depth, floor(mix(14.0, 5.0, vz)));
    }
    let sv = surf_bilinear(st, in.rect, ks);
    let tn = (sv.xy * 2.0 - 1.0) * bsp.info5.z;
    let tz = sqrt(max(1.0 - dot(tn, tn), 0.0));
    // +x along s; +y up the picture, against t.
    nm = normalize(tn.x * normalize(gs) - tn.y * normalize(gt) + tz * ng);
    // The baked roughness widened: the classic textures are painted, not polished.
    rough = 0.45 + 0.55 * sv.w;
    gloss_rough = sv.w;
    cavity = clamp(0.65 + 0.7 * sv.z, 0.65, 1.0);
  }

  var tx = modern_texel(in, st, k);
#if !dull
  if ((in.marks & 32u) != 0u) {
    tx = blended(in, tx, st, k);
  }
#endif
  let p = painted(in, tx);
  if (unlit(in)) {
    let bare = in.kind == kSolid && bsp.detail.y > 1.5;  // under a white lightmap
    f.out.colour = vec4f(select(p.albedo, lit_face(p.albedo, vec3f(bsp.veil.w)), bare) * white, 1.0);
    return f;
  }
  f.done = false;
  f.st = st;
  f.ng = ng;
  f.nm = nm;
  f.rough = rough;
  f.gloss_rough = gloss_rough;
  f.cavity = cavity;
  f.relief = relief;
  f.albedo = p.albedo;
  f.glow = p.glow;
  f.finish = p.finish;
  return f;
}

// `c` as a pixel. Light that came out not a number (a degenerate face) or past a half float: black,
// never a NaN for the bloom to spread over the frame.
fn safe_colour(c: vec3f) -> vec4f {
  let bits = bitcast<vec3u>(c) & vec3u(0x7f800000u);
  let bad = any(bits == vec3u(0x7f800000u)) || any(abs(c) > vec3f(6e4));
  return vec4f(select(c, vec3f(), bad), 1.0);
}

// THE REAL-TIME LIGHTS on a modern face.
// THE ONE LIGHT COMPOSER of the modern look. Each of the three paths below (the live lights, the
// rebake, the map's lightmaps) works out only its BASE: `e`, the face's irradiance in the
// lightmaps' units (the moving lights, their traced shadows and bounce already in it, by the
// path's own rule), and `extra`, the light it adds as it is (highlights, the sun and the sky, the
// glow by the path's rule). Everything over the base is added here, once, for all three: the
// face's picture lit, the reflections, the finish and the guard against a broken pixel. An extra
// added inside a path instead of here is what left the rebake's faces without reflections
// (tests/bsp_bsp_shader_test.cpp holds the paths to this).
fn compose_modern(in: Frag, f: ModernFace, light: vec3f, extra: vec3f) -> FsOut {
  var out = f.out;
  let white = f.k.white;
  let e = light_colour(light);
  var c = lit_face(f.albedo, e) * white + extra;
  c += room_in_face(in.world, f.ng, f.k.eye_dir, f.gloss_rough, f.relief, (in.marks & 8u) != 0u);
#if !dull
  c += finish_lit(in, f, e) * white;
#endif
  out.colour = safe_colour(c);
  return out;
}

fn real_time(in: Frag, f: ModernFace) -> FsOut {
  let n = f.ng;
  let ng = f.ng;
  let eye_dir = f.k.eye_dir;
  let white = f.k.white;
  let relief = f.relief;
  let rough = f.rough;
  let cavity = f.cavity;
  let albedo = f.albedo;
  let glow = f.glow;
  let p = in.world + n * 0.03;
  let v = -eye_dir;
  // the highlights' strength, 0 none (no relief)
  let shine = select(0.0, bsp.info4.w, relief);
  var e = vec3f(bsp.info.w) * cavity;
  var phys = vec3f();
  // the highlights, the lightmaps' units
  var es = vec3f();
  var phys_s = vec3f();
  // The light of the lights with a moving casters' cube: whole (the world's shadow alone) and as
  // the casters leave it, for their share of the room's own light.
  var cast_full = 0.0;
  var cast_lit = 0.0;
  // Only the lights the grid lists for p's cell (every light outside the grid), in order.
  let spin = disc_spin(in.clip.xy);
  // The shadows a second view (the water's mirror, the view up) draws (bsp_draw.hpp's
  // Options::view_shadows): 2 as the frame's, 1 the walls' kept cubes alone, 0 none.
  let view_cut = select(2.0, bsp.capsule_info.z, second_view());
  // The casters' capsules near enough to p to shadow it, a bit each, found once for every light.
  var near_capsules = 0u;
  for (var c = 0u; c < u32(bsp.capsule_info.x); c++) {
    let mid = (bsp.capsules[c * 2u].xyz + bsp.capsules[c * 2u + 1u].xyz) * 0.5;
    if (dot(p - mid, p - mid) <= kCapsuleReach2) {
      near_capsules |= 1u << c;
    }
  }
  let cell = grid_cell(p);
  var first = 0u;
  var end = u32(bsp.info.z);
  if (cell >= 0) {
    first = grid[cell];
    end = grid[cell + 1];
  }
  for (var j = first; j < end; j++) {
    let i = select(j, grid[kGridCells + 1u + j], cell >= 0);
    let l = lights[i];
    let q = p - l.pos.xyz;
    let d2 = dot(q, q);
    let reach = l.pos.w;
    if (d2 >= reach * reach) {
      continue;
    }
    let d = sqrt(d2);
    let to_light = -q / max(d, 1e-4);
    // The face must face the light; the texel's own normal then says how much.
    if (dot(n, to_light) <= 0.0) {
      continue;
    }
    // An aimed light: only inside its cone, its edge eased (spot_edge).
    let aim = spot_edge(l, dot(l.spot.xyz, -to_light));
    if (aim <= 0.0) {
      continue;
    }
    // Across a pool's surface the light comes in from where it crossed, at its share through.
    let w = across_pools(l.pos.xyz, p);
    let arrives = select(to_light, normalize(w.cross - p), w.crosses);
    let ndl = max(dot(f.nm, arrives), 0.0);
    let r = d / reach;
    let r4 = r * r * r * r;
    let window = (1.0 - r4) * (1.0 - r4);
    // Softened near the light over its source's size (a fire's whole flame), 0.2 m at least.
    var fall = aim * window / (d2 + max(l.info.y, 0.04)) * w.share;
    if (l.info.x >= 0.0 && view_cut > 0.5) {
      // The walls' cube alone: as for a light with no casters' cube.
      var ls = l;
      if (view_cut < 1.5) {
        ls.more.x = -1.0;
      }
      let lit = shadow_across(p, reach, ls, spin, w, true);
      if (l.more.x >= 0.0) {
        let lum = dot(l.colour.rgb, kLuma) * ndl * fall;
        cast_full += lum * lit.x;
        cast_lit += lum * lit.y;
      }
      fall *= lit.y;
      // wholly in its shadow: every sum below would add 0
      if (fall <= 0.0) {
        continue;
      }
    }
    // A light with no cube of the moving casters: their capsules shadow it instead (none at a
    // point kCapsuleReachM past them: a figure's shadow is near him).
    // Only a light whose source he can see throws it (more.z; bsp_draw.hpp's fill_shadows).
    if (l.more.x < 0.0 && l.more.z > 0.5 && bsp.capsule_info.x > 0.5 && view_cut > 1.5) {
      var seen = 1.0;
      let lr = max(l.more.y, 0.04);
      for (var c = 0u; near_capsules != 0u && c < u32(bsp.capsule_info.x); c++) {
        if ((near_capsules & (1u << c)) != 0u) {
          let ca = bsp.capsules[c * 2u];
          let cb = bsp.capsules[c * 2u + 1u].xyz;
          if (w.crosses) {
            seen *= capsule_across(p, l, lr, w, ca.xyz, cb, ca.w);
          } else {
            seen *= capsule_one(p, to_light, d, lr, ca.xyz, cb, ca.w);
          }
        }
      }
      let lum = dot(l.colour.rgb, kLuma) * ndl * fall;
      cast_full += lum;
      cast_lit += lum * seen;
      fall *= seen;
      if (fall <= 0.0) {
        continue;
      }
    }
    var spec = 0.0;
    if (shine > 0.0) {
      spec = ggx(f.nm, arrives, v, rough, sqrt(max(l.info.y, 0.04)) / (2.0 * d)) * shine;
    }
    if (l.colour.w > 0.5) {
      phys += l.colour.rgb * ndl * fall;
      phys_s += l.colour.rgb * spec * fall;
    } else {
      e += l.colour.rgb * ndl * fall;
      es += l.colour.rgb * spec * fall;
    }
  }
  // The light bounced round the room: the rebake's own where it has one, else the map's baked
  // light (its light probes) at a share; dimmed where a moving caster hides the nearest lights.
  let hidden = select(0.0, 1.0 - cast_lit / cast_full, cast_full > 1e-6);
  let indirect = cavity * (1.0 - bsp.capsule_info.w * hidden);
#if rays
  e += bounce_light(p, ng) * cavity;
#endif
  if (bsp.info3.y < 0.0 && in.lm2.x >= 0.0) {
    e += textureSampleLevel(rebake_bounce, light_sampler, in.lm2, 0.0).rgb * indirect;
  } else {
    e += lightmap(in.lm, in.styles) * abs(bsp.info3.y) * indirect;
  }
  e = floor_light(e, bsp.info3.x * indirect);
  var c = vec3f();
  // The highlights: a light in the lightmaps' units is a white face's irradiance over pi.
  c += es * PI * white;
  // A physical light: illuminance (lx) on the face to its luminance in the frame's units.
  c += (f.albedo * phys / PI + phys_s) * frame.world.y / kSunLux;
  // The sun through the sky faces, and the sky's light by how open the point is overhead.
  let sun_dir = frame.sun.xyz;
  let sun_ndl = max(dot(f.nm, sun_dir), 0.0);
  if (sun_ndl > 0.0 && frame.sun.y > 0.0) {
    let lit = ortho_lit(bsp.ortho[0], 0, p, 0.05) * sun_casters_lit(p);
    let sun = sun_light(in.world.y, in.world.xz) * lit * bsp.info3.z;
    // No highlight: the classic's dark painted walls under a whole sky's sun would read as foil.
    c += f.albedo / PI * sun * sun_ndl;
  }
  let open = ortho_lit(bsp.ortho[1], 1, in.world + n * 0.3, 1.2);
  c += f.albedo / PI * sky_irradiance(f.nm) * open * bsp.info3.z * cavity;
  c += albedo * white * glow * bsp.glow.x;
  return compose_modern(in, f, e, c);
}

// THE LIGHT A MODERN FACE CARRIES, before the frame's own lights are added (`rebaked` and
// `lightmapped` each make one, `carried_out` ends both).
struct Carried {
  e: vec3f,     // its light, the figures' shadows taken off
  own: vec3f,   // what a light that adds a share of the face's own takes the share of
  n: vec3f,     // the normal the moment's lights fall on
  rebake: bool, // the rebake's (its glow and its sky go over the light), else the lightmaps'
};

// Rebaked: the map's light worked out again (rebake.hpp), shaded by the light's direction.
fn rebaked(in: Frag, f: ModernFace) -> Carried {
  let ng = f.ng;
  let dir4 = textureSampleLevel(rebake_dir, light_sampler, in.lm2, 0.0);
  let d = dir4.xyz * (255.0 / 127.5) - vec3f(128.0 / 127.5);
  // The face's normal as the map has it (its light's direction is read against that side).
  let ng0 = normalize(in.nrm);
  var nd = f.nm * sign(dot(ng, ng0));
  if (!f.relief) {
    nd = relief_normal(ng0, f.st, in.rect, f.k.lod, f.k.dx, f.k.dy, f.k.dpx, f.k.dpy, bsp.info4.x);
  }
  var e = textureSampleLevel(rebake_rgb, light_sampler, in.lm2, 0.0).rgb;
  // HOW BRIGHT is the map's own: the rebake's luxels fall off flatter than the map's lights (its
  // dark corners two to seven times as bright), so a face keeps its lightmap's brightness (and
  // its light styles' flicker) and takes from the rebake only the light's colour, here, and its
  // direction, below. A face the map left without a lightmap keeps the rebake's own.
  // A map whose own light is coloured (`faces.w` < 0: its luxels lit by their brightest colour,
  // Quake II's) keeps its lightmap's colour as well: the rebake's bounce, tinted by the sky and
  // the walls, came out far more saturated, and the brightest-colour rule then lifted a red luxel
  // nearly five times over (the whole room washed red and blown out). A 46 map's lightmaps are
  // coloured by its own lights (`bounce_info.y`): kept the same way, or its rooms wash red too.
  if (in.lm.x >= 0.0) {
    let own = lightmap(in.lm, in.styles);
    if (bsp.faces.w < 0.0 || bsp.bounce_info.y > 0.5) {
      e = own;
    } else {
      // A luxel the rebake left dark where the map's own light holds some (a pool's bed in a cache
      // baked before the bake let light through water came out black, in the blocks of its
      // luxels): the map's own light there, its colour as well.
      // Under a pool's surface the rebake's brightness is kept too: the bake lets the light through
      // the water evenly, where the map's own luxels under it come out blotched.
      let have = dot(own, kLuma);
      let rebaked = dot(e, kLuma);
      let trust = smoothstep(kRebakeDarkFrom, kRebakeDarkTo, rebaked / max(have, 1e-4));
      let lit = mix(e * have / max(rebaked, 1e-4), e, under_pool(in.world));
      e = mix(own, lit, trust);
    }
    // r_light_sources 2: the map's own brightness moved as the real sources move it. A lift
    // brings a luxel no higher than kSourceLiftTop (the texture as painted) unless the map's own
    // already stood over it: a wall beside the source the room's fill lights were handed to came
    // out several times as bright and blown to white (e1m1's slime corridor, Niclas 12-18).
    if (bsp.bounce_info.z > 0.5) {
      let gain = exp2((dir4.w * 255.0 - 128.0) / 32.0);
      let now = max(dot(e, kLuma), 1e-4);
      e *= select(gain, min(gain, max(1.0, kSourceLiftTop / now)), gain > 1.0);
    }
  }
  if (bsp.detail.w > 0.5 && !second_view()) {
    e *= lightmap_shadow(in, e);
  }
  return Carried(e * directional_scale(d, nd, ng0), e, nd, true);
}

// THE SKY IN REAL TIME over the rebaked light (Options::sky_sun, bounce_info.w its share): the key
// light (the sun, or the moon when it keys) through the sky faces by the sun's map, dimmed as the
// clouds pass over it (sun_light's cloud shadow), and the open sky's light by the zenith's map.
fn sky_in_room(in: Frag, f: ModernFace) -> vec3f {
  let share = bsp.bounce_info.w;
  if (share <= 0.0) {
    return vec3f();
  }
  let n = f.ng;
  let p = in.world + n * 0.03;
  var c = vec3f();
  let sun_ndl = max(dot(f.nm, frame.sun.xyz), 0.0);
  if (sun_ndl > 0.0 && frame.sun.y > 0.0) {
    let lit = ortho_lit(bsp.ortho[0], 0, p, 0.05) * sun_casters_lit(p);
    c += f.albedo / PI * sun_light(in.world.y, in.world.xz) * lit * sun_ndl;
  }
  let open = ortho_lit(bsp.ortho[1], 1, in.world + n * 0.3, 1.2);
  c += f.albedo / PI * sky_irradiance(f.nm) * open * f.cavity;
  return c * share;
}

// The rebake's luxel against the map's own (`rebaked`): under kRebakeDarkFrom of it the bake saw no
// light where the map's own compile did (its liquids let light through, the bake's do not), and the
// map's own light is taken whole; over kRebakeDarkTo the rebake's colour is trusted.
// The brightest a lift of r_light_sources 2 takes a luxel (rebaked): the texture as painted.
const kSourceLiftTop = 1.0;
const kRebakeDarkFrom = 0.02;
const kRebakeDarkTo = 0.1;

// The modern look under the map's own lightmaps (`info.y` 0).
fn lightmapped(in: Frag, f: ModernFace) -> Carried {
  let own = lightmap(in.lm, in.styles);
  var lit = own;
  if (bsp.detail.w > 0.5 && !second_view()) {
    lit *= lightmap_shadow(in, lit);
  }
  return Carried(lit, own, f.ng, false);
}

// The modern look lit in real time: its usual frame, and nothing else.
fn shade_lit(in: Frag) -> FsOut {
  let f = modern_face(in);
  if (f.done) {
    return f.out;
  }
  return real_time(in, f);
}

// The modern look by the light its faces carry: the rebake's, or the map's own lightmaps (a frame's
// `info.y` 0; and under the rebake, a 46 map's face it never reached: its models and curves, lit
// by their vertices). A solid face the rebake never reached on another map is not drawn here
// (`vs_baked`): the real-time lights light it (`vs_live`).
fn carried(in: Frag, f: ModernFace) -> Carried {
  if (bsp.info.y > 1.5 && in.lm2.x >= 0.0) {
    return rebaked(in, f);
  }
  return lightmapped(in, f);
}

// The face lit: the light it carries, the moment's lights' `moment` over it, and over the
// rebake's the sky's `sky`.
fn carried_out(in: Frag, f: ModernFace, c: Carried, moment: vec3f, sky: vec3f) -> FsOut {
  let e = floor_light(c.e + moment, bsp.info3.x);
  if (c.rebake) {
    return compose_modern(in, f, e, f.albedo * f.k.white * f.glow + sky);
  }
  return compose_modern(in, f, mix(e, max(e, vec3f(1.0)), f.glow), vec3f());
}

// The sky's light on a face that carries `c`: the rebake's faces' alone.
fn carried_sky(in: Frag, f: ModernFace, c: Carried) -> vec3f {
  if (!c.rebake) {
    return vec3f();
  }
  return sky_in_room(in, f);
}

// What share of a face's picture, as it is shown, the frame's dark lights leave at `p`: the games'
// own pictures take it so. A pool lies as the 46 maps' classic picture lays its blob
// (material_light.hpp): looked down on, half its reach wide from its middle, its strength by the
// height from the light.
fn dark_left(p: vec3f) -> vec3f {
  var left = vec3f(1.0);
  for (var i = 0u; i < u32(bsp.after.y); i++) {
    let at = bsp.dark[2u * i];
    let takes = bsp.dark[2u * i + 1u];
    let d = (p - at.xyz) / at.w;
    var f = max(1.0 - length(d), 0.0);
    if (takes.w > 0.5) {
      let u = dot(d.xz, d.xz);
      f = min(0.0613 / max(u, 1e-4), 1.0) * (1.0 - smoothstep(0.16, 0.22, u)) *
          clamp(2.0 - 2.0 * abs(d.y), 0.0, 1.0);
    }
    left *= max(1.0 - takes.rgb * f, vec3f(0.0));
  }
  return left;
}

// `c` with `left` of it shown: the share is taken of the display's values and brought back to
// light. Near black the display's curve is no power, and the share's power fell far short of it.
fn darkened(c: vec3f, left: vec3f) -> vec3f {
  let w = white_luminance() * bsp.info2.w;
  return srgb_to_linear(linear_to_srgb(c / w) * left) * w;
}

fn modern_fogged(in: Frag, shaded: FsOut) -> FsOut {
  var face = shaded;
  if (bsp.after.y > 0.5 && in.kind != kSky) {
    face.colour = vec4f(darkened(face.colour.rgb, dark_left(in.world)), face.colour.a);
  }
#if clear
  return storable(in, face);
#else
  return sky_keyed(in, area_fogged(in, flat_fogged(in, face)));
#endif
}

@fragment
fn fs_lit(io: ModernIo) -> FsOut {
  let in = modern_frag(io);
  if (left_out(in, own_alpha(in), false)) {
    discard;
  }
  return modern_fogged(in, shade_lit(in));
}

// The faces over a depth already drawn, tested equal (the figures' own pass's, or the pass's own
// first draw): the figures' shadows read, not worked out.
//
// THREE ENTRIES, BY WHAT CAN REACH THE FACE (bsp_cull.hpp's FaceClass): `fs_modern` with the
// moment's lights and the sky, `fs_modern_sky` with the sky and no light of the moment's,
// `fs_modern_plain` with neither. Code costs every pixel of the shader that holds it,
// lit by it or not, so the cull sorts the faces and each is drawn by the shortest that is right.
@fragment
fn fs_modern(io: ModernIo) -> FsOut {
  let in = modern_frag(io);
  if (left_out(in, own_alpha(in), false)) {
    discard;
  }
  let f = modern_face(in);
  if (f.done) {
    return modern_fogged(in, f.out);
  }
  let c = carried(in, f);
  var moment = vec3f();
  if (!still_view()) {
    moment = modern_dynamic_light(in.world, c.n, c.own, disc_spin(in.clip.xy), in.clip.xy);
  }
  return modern_fogged(in, carried_out(in, f, c, moment, carried_sky(in, f, c)));
}
@fragment
fn fs_modern_sky(io: ModernIo) -> FsOut {
  let in = modern_frag(io);
  if (left_out(in, own_alpha(in), false)) {
    discard;
  }
  let f = modern_face(in);
  if (f.done) {
    return modern_fogged(in, f.out);
  }
  let c = carried(in, f);
  return modern_fogged(in, carried_out(in, f, c, vec3f(), carried_sky(in, f, c)));
}
@fragment
fn fs_modern_plain(io: ModernIo) -> FsOut {
  let in = modern_frag(io);
  if (left_out(in, own_alpha(in), false)) {
    discard;
  }
  let f = modern_face(in);
  if (f.done) {
    return modern_fogged(in, f.out);
  }
  return modern_fogged(in, carried_out(in, f, carried(in, f), vec3f(), vec3f()));
}

// THE FIGURES' OWN PASS (`fs_modern` reads it). "bsp.figures.at": the faces' depth, every fragment the
// faces' pass keeps kept (left out, cut by its cover), and each pixel's view depth with the face's flat
// normal; none for the sky.
@fragment
fn fs_figure_at(io: ModernIo) -> @location(0) vec2f {
  let in = modern_frag(io);
  if (left_out(in, own_alpha(in), false)) {
    discard;
  }
  var st = sound_st(in);
  if (is_liquid(in.kind)) {
    st = sine_warped(st);
  }
  let k = tapped(in, st);
  if (in.kind == kSky) {
    return vec2f(0.0);
  }
  var ng = normalize(in.nrm);
  if (dot(ng, k.eye_dir) > 0.0) {
    ng = -ng;
  }
  return vec2f(rays_depth(in.world), figure_normal_pack(flat_normal(k.dpx, k.dpy, ng)));
}
// What `figure_at` holds at pixel `px`: the face's own point (off the pixel's ray and the view
// depth: with the far plane at infinity the ray's depth row is nothing) and its packed normal in
// w, 0 where no face is.
fn figure_face(px: vec2i) -> vec4f {
  let at = textureLoad(figure_at, px, 0).xy;
  if (at.y < 0.5) {
    return vec4f(0.0);
  }
  let ndc = (vec2f(px) + 0.5) * frame.size.zw * vec2f(2.0, -2.0) + vec2f(-1.0, 1.0);
  let ray = (frame.inv_view_proj * vec4f(ndc, 0.0, 1.0)).xyz;
  return vec4f(frame.eye.xyz + ray * at.x, at.y);
}

// A second view's depth, before its faces are shaded over it tested equal (bsp_views.cpp): every
// fragment the faces' pass keeps, no colour.
@fragment
fn fs_view_depth(io: ModernIo) {
  let in = modern_frag(io);
  if (left_out(in, own_alpha(in), false)) {
    discard;
  }
  var st = sound_st(in);
  if (is_liquid(in.kind)) {
    st = sine_warped(st);
  }
  if (cover_at(st, in.rect, tap_lod(st)) < 0.5) {
    discard;
  }
}

// "bsp.figures": one triangle over the screen, the light the figures hide at each pixel's point.
@vertex
fn vs_figures(@builtin(vertex_index) vi: u32) -> @builtin(position) vec4f {
  let uv = vec2f(f32((vi << 1u) & 2u), f32(vi & 2u));
  return vec4f(uv * 2.0 - 1.0, 0.0, 1.0);
}

@fragment
fn fs_figures(@builtin(position) clip: vec4f) -> @location(0) vec4f {
  return figures_at(clip.xy, false);
}
@fragment
fn fs_figures_dry(@builtin(position) clip: vec4f) -> @location(0) vec4f {
  return figures_at(clip.xy, true);
}
// "bsp.figures.half": the same at the even pixels of the even rows, and the face's packed normal.
@fragment
fn fs_figures_half(@builtin(position) clip: vec4f) -> @location(0) vec4f {
  return figures_half_at(clip.xy, false);
}
@fragment
fn fs_figures_half_dry(@builtin(position) clip: vec4f) -> @location(0) vec4f {
  return figures_half_at(clip.xy, true);
}
// The figures' light is asked for this far off the face, m.
const kFigureLift = 0.03;
fn figures_half_at(pixel: vec2f, no_pool: bool) -> vec4f {
  let full = floor(pixel) * 2.0 + 0.5;
  let at = figure_face(vec2i(full));
  if (at.w < 0.5) {
    return vec4f(0.0);
  }
  let n = figure_normal_unpack(at.w);
  return vec4f(figures_hidden(at.xyz + n * kFigureLift, n, disc_spin(full), no_pool), at.w, 0.0,
               1.0);
}
// The four of those round a pixel, on faces turned as its own and within this share of each other
// (all in the light, or all in one shadow's dark), stand for it: only a shadow's edge is worked out
// at every pixel.
const kFigureFlat = 0.01;
fn figures_at(pixel: vec2f, no_pool: bool) -> vec4f {
  let px = vec2i(pixel);
  let facing = textureLoad(figure_at, px, 0).y;
  if (facing < 0.5) {
    return vec4f(0.0);
  }
  let h = px >> vec2u(1u);
  let g = min(h + (px & vec2i(1)), vec2i(textureDimensions(figure_hidden)) - 1);
  let a = textureLoad(figure_hidden, h, 0).xy;
  let b = textureLoad(figure_hidden, vec2i(g.x, h.y), 0).xy;
  let c = textureLoad(figure_hidden, vec2i(h.x, g.y), 0).xy;
  let e = textureLoad(figure_hidden, g, 0).xy;
  let most = max(max(a.x, b.x), max(c.x, e.x));
  let least = min(min(a.x, b.x), min(c.x, e.x));
  if (all(vec4f(a.y, b.y, c.y, e.y) == vec4f(facing)) && most - least <= kFigureFlat * most) {
    return vec4f((a.x + b.x + c.x + e.x) * 0.25, 0.0, 0.0, 1.0);
  }
  let n = figure_normal_unpack(facing);
  return vec4f(figures_hidden(figure_face(px).xyz + n * kFigureLift, n, disc_spin(pixel), no_pool),
               0.0, 0.0, 1.0);
}

// "bsp.rays" (BspDraw::rays): one triangle over the half-resolution target, each texel the traced
// slots' shares at one pixel of its 2 x 2 (a different one each frame, so the frames between them
// see all four), blended into what the same point held last frame: the last frame's texel where
// the point stood then (`face_ids` at 22 holds the last frame's target in this pass), kept when
// its depth there agrees and the slot's light is the one it held, where it stood (`rays_keep`).
// A share that moved far from its history takes the new one nearly whole (a figure walking
// through leaves no trail); one that differs a little blends in at kRaysBlend.
const kRaysBlend = 0.35;
@fragment
fn fs_rays(@builtin(position) clip: vec4f) -> @location(0) vec4f {
  let h = vec2i(clip.xy);
  let full = vec2i(textureDimensions(figure_at));
  let turn = u32(frame.time.y) % 4u;
  var at = vec4f();
  var px = vec2i();
  for (var k = 0u; k < 4u; k++) {
    let o = (turn + k) % 4u;
    let q = min(h * 2 + vec2i(i32(o & 1u), i32(((o + 1u) >> 1u) & 1u)), full - 1);
    let a = figure_face(q);
    if (a.w > 0.5) {
      at = a;
      px = q;
      break;
    }
  }
  if (at.w < 0.5) {
    return vec4f();
  }
  // The face's own point, not lifted, as the faces' pass traces from it (a ray from off the face
  // toward a blast's light at the floor's face meets that face).
  let n = figure_normal_unpack(at.w);
  let p = at.xyz;
  let z = rays_depth(p);
  // Where the point stood on the last frame's screen, and what the texel there held.
  let prev = frame.prev_view_proj * vec4f(p - frame.eye.xyz + frame.eye_delta.xyz, 1.0);
  var hist = vec4f();
  var have = false;
  if (prev.w > 1e-4) {
    let uv = vec2f(prev.x / prev.w * 0.5 + 0.5, 0.5 - prev.y / prev.w * 0.5);
    let dims = vec2i(textureDimensions(face_ids));
    if (all(uv >= vec2f(0.0)) && all(uv < vec2f(1.0)) && dims.x > 1) {
      hist = textureLoad(face_ids, vec2i(uv * vec2f(dims)), 0);
      have = hist.w > 0.5 && abs(hist.z - prev.w) < 0.03 * prev.w + 0.05;
    }
  }
  let spin = disc_spin(vec2f(px));
  var shares = array<f32, 6>(1.0, 1.0, 1.0, 1.0, 1.0, 1.0);
  var slot = 0u;
  let count = u32(bsp.info.z);
  for (var i = 0u; i < count && slot < kRaySlots; i++) {
    let l = lights[i];
    if (!rays_light(l)) {
      continue;
    }
    // Past the light's reach or turned from it: the faces' pass never reads the share, so no ray.
    let q = p - l.pos.xyz;
    if (dot(q, q) >= l.pos.w * l.pos.w || dot(n, q) >= 0.0) {
      slot += 1u;
      continue;
    }
    let now = traced_shadow(p, l, spin).y;
    let keep = have && bsp.rays_keep[slot / 3u][slot % 3u] > 0.5;
    let old = rays_share(hist, slot);
    let a = select(1.0, mix(kRaysBlend, 1.0, min(abs(now - old) * 2.0, 1.0)), keep);
    shares[slot] = mix(old, now, a);
    slot += 1u;
  }
  return vec4f(rays_pack(shares[0], shares[1], shares[2]), rays_pack(shares[3], shares[4], shares[5]),
               z, 1.0);
}

// The share of a glowing teleporter field's height, from its top down, that it fades in over
// (draw_data.hpp's `tele_below_top`: nothing at the rim, whole below this).
const kTeleFadeShare = 0.55;

// The modern look's see-through faces: blended by the target, in linear light.
@fragment
fn fs_over_modern(io: ModernIo) -> FsOut {
  let in = modern_frag(io);
  let own = own_alpha(in);
  if (left_out(in, own, true)) {
    discard;
  }
  var out = modern_fogged(in, modern_face(in).out);  // each of its kinds is drawn as painted (`unlit`)
  out.colour.a = see_through_alpha(in, own);
  // A teleporter's field marked a glow (draw_data.hpp's kTeleGlowMark) is drawn so: what is behind shows through its dark
  // swirls whole and is added to under its bright ones (colour c over at a share of the field's
  // brightness g: c / g at g times the alpha adds c times the alpha).
  let mode = bsp.sky_turn[2].w;
  let field = mode < 0.5 || (mode > 1.5 && mode < 2.5);
  if (in.kind == kTele && field && ((in.styles >> 24u) & 2u) != 0u) {
    let c = out.colour.rgb;
    let g = clamp(max(c.r, max(c.g, c.b)), 1e-3, 1.0);
    let whole = smoothstep(0.0, kTeleFadeShare, -1.0 - in.lm.y);
    out.colour = vec4f(c / g, g * out.colour.a * whole);
  }
  return out;
}

// ── THE GL LOOK ──────────────────────────────────────────────────────────────────────────────

fn shade_gl(in: Frag) -> FsOut {
  var out: FsOut;
  out.motion = vec4f();
  out.mask = vec4f();
  var st = sound_st(in);
  let warped = is_liquid(in.kind);
  if (warped && (u32(bsp.gl.w) & 8u) != 0u) {
    // The ripple of the face's corners, straight between them, on a picture held 64 texels wide
    // whatever its size.
    st = (st + in.ripple) * (in.rect.zw / 64.0);
  } else if (warped) {
    st = sine_warped(st);
  }
  let k = tapped(in, st);
  let white = k.white;

  if (in.kind == kSky) {
    if (bsp.fast_sky.w > 0.5) {
      out.colour = fast_sky(white);
    } else {
      // on the look's grid, the texel its face's corners show, straight between them
      let uv = select(sky_texel(k.eye_dir), in.ripple, (u32(bsp.gl.w) & 8u) != 0u);
      out.colour = map_sky_at(uv, k.eye_dir, white);
    }
    return out;
  }

  var tx = texel(st, in.rect, max(k.lod, bsp.detail.x));  // never finer than r_picmip's mip
  if (bsp.info3.w > 0.5 && (u32(bsp.gl.w) & 2u) != 0u) {
    tx = gl_filtered(st, in.rect, k.dx, k.dy);
  } else if (bsp.info3.w > 0.5) {
    tx = filtered(st, in.rect, k.dx, k.dy);
  }
  if (bsp.gl.x != 1.0 && (bsp.info3.w < 0.5 || (u32(bsp.gl.w) & 2u) == 0u)) {
    tx = vec4f(srgb_to_linear(gl_texel(tx).rgb), tx.a);  // the look's gamma, any filter
  }
  let p = painted(in, tx);
  var albedo = p.albedo;
  var glow = p.glow;
  if (unlit(in)) {
    if (bsp.faces.y > 1.0) {
      // The look's prescale taken back: brightened and clipped at white, then divided again.
      let i = bsp.faces.y;
      albedo = srgb_to_linear(min(linear_to_srgb(albedo) * i, vec3f(1.0)) / i);
    }
    out.colour = vec4f(albedo * white, 1.0);
    return out;
  }
  let lift = bsp.classic.y * (255.0 / 128.0);
  var own: vec3f;
  if (bsp.gl.z > 0.0) {
    own = capped_lightmap(in.lm, in.styles, bsp.gl.z / max(bsp.classic.x * bsp.gl.y, 1e-6) - lift);
  } else {
    own = lightmap(in.lm, in.styles);
  }
  var lit = light_colour(own + dynamic_light(in.world, flat_normal(k.dpx, k.dpy, -k.eye_dir), own));
  // The classic games' own light: the painted colour times the light, in the display's
  // values (their renderers multiplied the encoded colours), clipped per channel at white;
  // the post pass shows it as worked out (post.hpp's PostSettings::display).
  lit = (lit + vec3f(lift)) * bsp.classic.x;
  // the look's rules: the luxels' gain and their cap, and no texel lighting itself
  lit *= bsp.gl.y;
  if (bsp.gl.z > 0.0) {
    lit = min(lit, vec3f(bsp.gl.z));
  }
  if ((u32(bsp.gl.w) & 1u) != 0u) {
    glow = 0.0;
  }
  lit = mix(lit, max(lit, vec3f(1.0)), glow);
  let shown = min(linear_to_srgb(albedo) * lit, vec3f(1.0));
  out.colour = vec4f(srgb_to_linear(shown) * white, 1.0);
  return out;
}

@fragment
fn fs_gl(io: GlIo) -> FsOut {
  let in = gl_frag(io);
  if (left_out(in, own_alpha(in), false)) {
    discard;
  }
  return sky_keyed(in, flat_fogged(in, shade_gl(in)));
}

// The GL look's see-through faces.
@fragment
fn fs_over_gl(io: GlIo) -> FsOut {
  let in = gl_frag(io);
  let own = own_alpha(in);
  if (left_out(in, own, true)) {
    discard;
  }
  var out = sky_keyed(in, flat_fogged(in, shade_gl(in)));
  out.colour.a = see_through_alpha(in, own);
  if (display_blends()) {
    out.colour = display_blended(in, out.colour);
  }
  return out;
}

// ── THE SOFTWARE LOOK ────────────────────────────────────────────────────────────────────────

fn shade_soft(in: Frag) -> FsOut {
  var out: FsOut;
  out.motion = vec4f();
  out.mask = vec4f();
  let t = bsp.info2.x;
  let st0 = sound_st(in);
  let warped = is_liquid(in.kind);
  var st = st0;
  if (warped) {
    st = sine_warped(st);
  }
  // The look's spans (`soft_span`): s/z and 1/z across the row, both straight lines on the
  // screen, so their steps from one pixel to the next are exact.
  let span_q = in.clip.w;
  let span_dsq = select(vec2f(0.0), dpdx(st * span_q), finite2(dpdx(st * span_q)));
  let span_dq = dpdx(span_q);
  let span_dsq0 = select(vec2f(0.0), dpdx(st0 * span_q), finite2(dpdx(st0 * span_q)));
  let k = tapped(in, st);
  let white = k.white;

  if (in.kind == kSky) {
    if (bsp.fast_sky.w > 0.5) {
      out.colour = fast_sky(white);
    } else if (bsp.sky_box.x < 0.5) {
      out.colour = vec4f(soft_sky(k.eye_dir, in.clip.xy, in.face >> 2u) * white, 1);
    } else {
      out.colour = map_sky(k.eye_dir, white);
    }
    return out;
  }

  let p = painted(in, plain_texel(in, st, k));
  var albedo = p.albedo;
  if (unlit(in)) {
    if (warped) {
      albedo = soft_ripple(st0, in.rect, t);
      if (bsp.soft.w > 0.5) {  // stepped in the renderers' 16-pixel spans from the face's run
        albedo = soft_ripple_at(
            soft_knots(st0, span_q, span_dsq0, span_dq, in.clip.xy, 0u, in.face >> 2u, 4u), in.rect,
            t);
      }
    }
    out.colour = vec4f(albedo * white, 1.0);
    return out;
  }
  if (in.lm.x > -1.5 && in.lm.x < 0.0) {
    // a face with no light of its own (none in the map: lit full) as painted
    out.colour = vec4f(albedo * white, 1.0);
    return out;
  }
  let dl = dynamic_light(in.world, flat_normal(k.dpx, k.dpy, -k.eye_dir), vec3f(1.0));
  let extra = i32(round(max(max(dl.r, dl.g), dl.b) * 128.0 * 12.0 * bsp.soft.y));
  var mip = soft_mip(soft_scale(in.world, k.dx, k.dy, k.dpx, k.dpy, facing(in, k.eye_dir)));
  if (bsp.soft.w > 0.5) {  // the face's own level, from where it comes nearest the eye
    mip = max(in.face & 3u, u32(max(bsp.detail.x, 0.0)));
  }
  var sst = st;
  if (!warped) {
    sst = soft_span(st, span_q, span_dsq, span_dq, in.clip.xy, mip, in.face >> 2u);
  }
  out.colour = vec4f(soft_texel(sst, in.rect, mip, in.lm, in.styles, extra) * white, 1.0);
  return out;
}

@fragment
fn fs_soft(io: SoftIo) -> FsOut {
  let in = soft_frag(io);
  if (left_out(in, own_alpha(in), false)) {
    discard;
  }
  return sky_keyed(in, flat_fogged(in, shade_soft(in)));
}

// The software look's see-through faces.
@fragment
fn fs_over_soft(io: SoftIo) -> FsOut {
  let in = soft_frag(io);
  let own = own_alpha(in);
  if (left_out(in, own, true)) {
    discard;
  }
  var out = sky_keyed(in, flat_fogged(in, shade_soft(in)));
  out.colour.a = see_through_alpha(in, own);
  if (display_blends()) {
    out.colour = soft_display_blended(in, out.colour);
  }
  return out;
}

// The most a coloured light is raised to be seen as bright as a grey of its brightest colour: a
// lamp's orange, a sky's blue and a pale green stay under it.
const kColourLift = 1.8;

// A face's colour under the light `e` (a lightmap's units): the two multiplied as light is
// (linear), or, with `bsp.faces.w` on (Options::painted_light), in the display's values as the
// classic games' renderers multiplied them: a half-lit wall then shows half its painted value,
// far darker than half its light, which is the classic maps' deep contrast.
fn lit_face(albedo: vec3f, e: vec3f) -> vec3f {
  if (bsp.faces.w == 0.0) {
    return albedo * e;
  }
  var l = max(e, vec3f(0.0)) * abs(bsp.faces.w);
  if (bsp.faces.w < 0.0) {
    // The map's game showed a luxel as bright as the brightest of its colours: the colour kept,
    // at that brightness, as far as a display holds the colour (a pure red as bright as a grey would
    // be nearly five times its light and a pure blue fourteen: both bleach to pink and white).
    l *= min(max(l.r, max(l.g, l.b)) / max(dot(l, kLuma), 1e-4), kColourLift);
  }
  var shown = linear_to_srgb(albedo) * l;
  if (bsp.faces.w < 0.0) {
    // The display held no more than its white: a lamp's face under its own light went to twenty
    // times white here, and the tone curve bleached its yellow to pink. Its hue is kept instead.
    shown /= max(1.0, max(shown.r, max(shown.g, shown.b)));
  }
  return srgb_to_linear(shown);
}

fn srgb_to_linear(c: vec3f) -> vec3f {
  return select(pow((c + 0.055) / 1.055, vec3f(2.4)), c / 12.92, c <= vec3f(0.04045));
}

fn linear_to_srgb(c: vec3f) -> vec3f {
  let k = max(c, vec3f(0.0));
  return select(1.055 * pow(k, vec3f(1.0 / 2.4)) - 0.055, k * 12.92, k <= vec3f(0.0031308));
}

#include "bsp/app/bsp_living.wgsl"
