// A MAP IN ONE OF THE CLASSIC BSP FAMILIES, read into one view the rest of the engine uses
// whichever family the file was: what is drawn (surfaces as triangles over shared vertices, their
// textures and lightmaps), what is where (the planes, the node tree, its leaves and clusters, the
// visibility between clusters), the brush models, and the entity lump parsed into key/value
// blocks. Stated once here; read.hpp fills it, write.hpp makes fixture files that read into it.
//
// - **Families**: `v29` (version 29, one byte a luxel, 16-bit indices), `bsp2` (the same lumps
//   with 32-bit indices and float bounds), `v38` (texture names in the texinfo, RGB lightmaps,
//   clusters and areas), `v46` (shaders, vertices with their own texture and lightmap coordinates,
//   curved patches, lightmap pages, uncompressed cluster rows, vertex colours, fog volumes, a
//   grid of light for what moves; version 47 maps are this family too, `version` telling them).
// - **Coordinates** are the file's: map units, z up. `to_engine` turns a point into the engine's
//   frame (x right, y up, z up the page seen from above) in metres at `kUnitM` a unit.
// - **Texture coordinates** (`Vertex::st`) are texels where the family stores them so (29, BSP2,
//   38: `st_texels`), whole textures in 46. **Lightmap coordinates** (`Vertex::lm`) are 0..1 across
//   the surface's lightmap: a face's own in 29 and 38, a 128 × 128 page in 46.
// - **Leaves**: `contents` is the family's own code (29: −1 empty, −2 solid, −3 water, −4 slime,
//   −5 lava, −6 sky; 38: a bit set, 1 solid; 46 stores none, 0), `solid` says it plainly (in 46: a
//   leaf with no cluster). A leaf's `cluster` is its row in the visibility (−1: none, so it sees
//   nothing and is seen by nothing). `ambient` is how loud each of the four ambient sounds is
//   there, as the map's compiler measured it (29 and BSP2 store it; 38 and 46 read as silence).
// - **Children**: a node's child `c >= 0` is a node, `c < 0` the leaf `-(c + 1)`.
// - **Clip hulls** (29 and BSP2): the trees a box is swept through, each the world's solids grown
//   by one box (hull 1 the player's, hull 2 a large one; the point hull is the node tree). A
//   `ClipNode`'s child `c >= 0` is a clip node, `c < 0` the contents number itself (29's codes).
//   `Model::hulls[h - 1]` is hull h's first clip node. 38 and 46 sweep through brushes instead:
//   their `clip_nodes` are empty.
// - **Brushes** (38): the convex solids a box is swept through (trace.hpp). A brush is a run of
//   `Map::brush_sides` and a contents bit set; the solid is the back of every side's plane. A leaf
//   lists the brushes that touch it (`Leaf::first_brush`, into `Map::leaf_brushes`). A side keeps
//   its texinfo's surface: its texture (−1 for none), flags and value.
// - **BSPX lumps** (29 and BSP2): extra named lumps a compiler appends after the fifteen, behind a
//   `BSPX` directory at the first four-byte boundary past the last lump. Each is kept by name
//   (`Map::bspx`); `RGBLIGHTING` (three bytes a luxel, the grey lighting's size three times over)
//   is read as the map's colour, as a `.lit` would be. The others wait for a reader that needs
//   them (`bspx_lump`).
// - **The PHS** (potentially hearable set): a cluster hears every cluster any cluster it sees can
//   see. Built on request (`build_phs`), since the server alone asks it and it costs a pass over
//   the PVS.
//
// Everything is checked when it is read (read.hpp), so every index here is in range.
//
// ge:summary The classic BSP families read into one view: surfaces, lightmaps, tree, PVS, entities
// ge:keywords bsp brush map family v29 bsp2 v38 v46 surface lightmap leaf cluster pvs visibility
// ge:keywords node plane entity model patch to_engine ambient ambient-level clip-hull clipnode
// ge:keywords phs hearable build_phs cluster_hears hull_contents bspx rgblighting bspx_lump
// ge:keywords sky liquid liquid-kind teleport lava slime water next-frame texture-mark
// ge:keywords brush-side leaf-brushes contents plane-type surface-flags box_leaves
// ge:keywords clusters_seen_from clusters_heard_from view-cull box-leaves patch-grid patch-solid
// ge:keywords vertex-colour vertex_rgba fog fog-volume light-grid patch-mesh level-of-detail
// ge:skill brush
// ge:test tests/brush_read_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/patch_solid.hpp"

namespace ge::brush {

enum class Family : uint8_t { v29, bsp2, v38, v46 };
const char* family_name(Family f);

// One map unit in metres: a standing figure of 56 units is 1.4 m.
inline constexpr double kUnitM = 0.025;

struct Vertex {
  float pos[3] = {};
  float st[2] = {};  // texture coordinates: texels (Map::st_texels) or whole textures
  float lm[2] = {};  // 0..1 across the surface's lightmap
  float nrm[3] = {};
};

enum class SurfaceKind : uint8_t { planar, patch, mesh, liquid, sky };

struct Surface {
  uint32_t texture = 0;
  uint32_t first = 0, count = 0;  // into Map::indices, three a triangle
  int32_t lightmap = -1;          // into Map::lightmaps
  SurfaceKind kind = SurfaceKind::planar;
  uint8_t styles = 0;  // light styles stored for the face (29, 38)
  // Each stored style's number (0 .. 254), in the order their lightmaps follow one another from
  // `lightmap`'s offset; 255 past the last. A style's brightness is the game's (a pattern of
  // letters a mod sets), so one face's light can be steady, flicker and pulse at once.
  uint8_t style[4] = {255, 255, 255, 255};
  // A curved patch's row in Map::patch_grids and Map::patch_solids (46); −1 on any other surface.
  // Not in `map_digest`: it follows from the surfaces' order.
  int32_t patch = -1;
  // The fog volume it lies in, a row of Map::fogs (46); −1 none.
  int32_t fog = -1;
  // Its triangles were turned round when read, so that a front face is counter-clockwise seen
  // from its normal (46: a compiler may wind them either way). A reader of the file's own order
  // swaps each triangle's last two corners back. Not in `map_digest`.
  bool turned = false;
  // A flat face's normal as the map stores it (46's polygons; zero on any other surface): the
  // plane a mirror or a portal on the face looks through. Not in `map_digest`.
  float normal[3] = {};
  // The mean length of the texture's two axes as the map stores them, texels a map unit (29,
  // BSP2, 38: a face that slopes has longer axes than its texels lie along it); 1 where the family
  // stores none (46). Not in `map_digest`: the vertices' texels follow from the same axes.
  float axes = 1;
  // The face's own picture slides along it (38: its texinfo's flag 0x40). A texture's `flowing`
  // is the mark of any of its faces; this is the face's.
  bool flowing = false;
  // How strongly the face lights the room (38: its texinfo's value under the light flag; 0 none).
  // A texture's `lamp` is its strongest face's. Not in `map_digest`.
  int32_t lamp = 0;
  // How opaque the face is drawn, where the family stores it (38: a third with its texinfo's flag
  // 0x10, two thirds with 0x20, else whole); -1 where it stores none (29, BSP2, 46). The face's,
  // never its texture's: one picture is a solid screen on one wall and a see-through one on the
  // next.
  float alpha = -1;
};

// What a liquid surface is, as the reader marks it: the renderer, the light bake and a game read
// this mark, never the texture's name, so every family's liquids draw and glow alike.
enum class Liquid : uint8_t { none, water, slime, lava, teleport, other };

struct Texture {
  std::string name;
  uint32_t width = 0, height = 0;  // 0 when the family does not store it (38, 46)
  uint32_t flags = 0;              // the family's own surface flags
  // The full-size picture as palette indices, rows of `width` (29, BSP2, when the map carries its
  // pixels; empty otherwise). The palette is not in the map: a game's files hold it.
  std::vector<uint8_t> indexed;
  // Its contents bits, where the family stores them a texture (46); 0 elsewhere.
  int32_t contents = 0;
  // THE MARKS, set by each family's reader from what that family stores, so nothing downstream
  // reads a name or a family's flags (not in `map_digest`: each follows from what is read):
  // - `sky`: drawn as the sky (29: a name starting "sky"; 38 and 46: the sky flag).
  // - `liquid`: a warped liquid's kind (29: a `*` name, by `liquid_by_name`, else by the contents
  //   of the water, slime or lava leaves that see its faces; 38: the warp flag,
  //   the kind from the contents of the brushes it sides, else by name; 46: its shader's
  //   contents); `none` on any other texture.
  // - `next`: the next frame of the texture's animation, a texture of this map, or -1 (38: the
  //   texinfo's chain; 29 names its frames instead: anim.hpp).
  // - `lamp`: how strongly its faces light the room, where the family marks a texture as a light's
  //   panel, or how bright an open sky lights the ground (38: the light flag 0x1 with its
  //   texinfo's value, the most of the name's faces); 0 on any other (29: entities alone).
  // - `flowing`: its faces' picture slides along them (38: the flag 0x40).
  // - `clear`: its faces are drawn but let light through, so they cast no shadow (46: its shader's
  //   translucent contents: a flame, a beam, a flare, a banner, a grate, glass).
  // - `portal`: its faces are a teleporter's glowing field, where the family's liquids do not say
  //   it (46: the field's materials by name, `portal_field_name`, when ReadOptions::portal_fields
  //   asks); 29 and 38 mark it as a liquid.
  // - `fire`: its faces are a flame's picture the modern look burns as gas instead (46: the flames'
  //   materials by name, `flame_fire_name`, when ReadOptions::flame_fires asks).
  bool sky = false;
  bool portal = false;
  bool fire = false;
  bool flowing = false;
  bool clear = false;
  Liquid liquid = Liquid::none;
  int32_t next = -1;
  int32_t lamp = 0;
};

// A liquid's kind told by its texture's name, where the family stores nothing better: "lava",
// "slime", "water", "tele" in it (any case, in that order), else `other`.
Liquid liquid_by_name(std::string_view name);
const char* liquid_name(Liquid l);

// Whether a 46 map's material is a teleporter's glowing field: the column of energy over a pad,
// not a doorway's swirling disc, which looks through to where it leads (its material's portal).
bool portal_field_name(std::string_view name);
// Whether a 46 map's material is a burning flame's picture (a torch's, a brazier's); not a
// wall of fire nor a team's coloured flame.
bool flame_fire_name(std::string_view name);

struct Lightmap {
  uint32_t width = 0, height = 0;
  uint32_t offset = 0;  // into Map::light_rgb, three bytes a luxel, rows of `width`
};

struct Plane {
  float n[3] = {};
  float d = 0;
  // The file's type (38): 0, 1, 2 when the normal is that axis (a node then tests only that
  // coordinate), 3..5 otherwise; 3 where the family stores none. 46 stores none and is typed as
  // read: 0, 1 or 2 when that component of the normal is exactly 1, else 3. Not in `map_digest`.
  uint8_t type = 3;
};

struct Node {
  uint32_t plane = 0;
  int32_t child[2] = {};  // [0] in front (n·p − d >= 0), [1] behind
};

struct ClipNode {
  uint32_t plane = 0;
  int32_t child[2] = {};  // [0] in front, [1] behind: a clip node, or a contents number (< 0)
};

struct Leaf {
  int32_t contents = 0;
  int32_t cluster = -1;
  // Its area. 38: 0 none (areas.hpp). 46: the file's own number, from 0 up, and below 0 none; a
  // 46 map lists no portals, its game joins two areas where a door between them opens.
  int32_t area = 0;
  bool solid = false;
  float mins[3] = {}, maxs[3] = {};
  uint8_t ambient[4] = {};  // the sounds near it, 0..255 (`kAmbientWater` ...): 29 and BSP2 only
  // The surfaces marked as seen from inside it: Map::marks[first_mark, first_mark + marks), each a
  // surface's index (29, BSP2 and 38). A cull draws a cluster's leaves' marked surfaces.
  uint32_t first_mark = 0, marks = 0;
  // The brushes that touch it: Map::leaf_brushes[first_brush, first_brush + brushes), each a
  // brush's index (38).
  uint32_t first_brush = 0, brushes = 0;
};

// A leaf's ambient levels, in the order a version 29 or BSP2 file stores them. The map's compiler
// sets each from the open water, sky, slime and lava a leaf can see.
inline constexpr int kAmbientWater = 0, kAmbientSky = 1, kAmbientSlime = 2, kAmbientLava = 3;

struct Model {
  float mins[3] = {}, maxs[3] = {};
  uint32_t first_surface = 0, surface_count = 0;
  int32_t head_node = 0;
  int32_t hulls[3] = {};  // hulls 1..3: the first clip node (29 and BSP2)
  // Its own brushes, Map::brushes[first_brush, first_brush + brush_count) (46: a brush model
  // collides through these and its surfaces' patches, with no tree).
  uint32_t first_brush = 0, brush_count = 0;
};

// A convex solid (38, 46): Map::brush_sides[first_side, first_side + sides) and its contents bits.
struct Brush {
  uint32_t first_side = 0, sides = 0;
  int32_t contents = 0;
};

// A curved patch's control grid (46): `width` × `height` points (both odd, 3..65), rows of
// `width`, at Map::vertices[first_vertex ...]; the surface it draws. And the grid it is drawn by
// (patch_mesh.hpp): `cols` × `rows` vertices, rows of `cols`, at Map::vertices[mesh_vertex ...],
// the surface's triangles two a cell in that order. Each line's level of detail is in
// Map::patch_fine at `fine`: `cols` values, then `rows`. Patches that must thin alike so they do
// not part (a compile's group) share `lod_centre` and `lod_radius`, the ball round the group.
struct PatchGrid {
  uint32_t surface = 0;
  uint32_t first_vertex = 0;
  uint16_t width = 0, height = 0;
  uint32_t mesh_vertex = 0;
  uint16_t cols = 0, rows = 0;
  uint32_t fine = 0;
  float lod_centre[3] = {};
  float lod_radius = 0;
};

// A flare a 46 map's compiler left at a light (a billboard face): where it stands, the light's
// colour (0..1 a channel, brighter past 1), the way the light faces (zero: every way), and its
// material (an index into `textures`).
struct Flare {
  float origin[3] = {}, colour[3] = {}, normal[3] = {};
  uint32_t texture = 0;
};

// A fog volume (46): the box of the brush that holds it, the material that colours it (by name;
// its script says how deep the fog turns solid), and the plane of the brush's side the fog is
// looked into through (the fog lies behind it; −1: it has no such side and shows from inside
// only).
struct Fog {
  std::string material;
  uint32_t brush = 0;
  float mins[3] = {}, maxs[3] = {};
  int32_t plane = -1;
};

// The light a map's compiler measured in the open air (46), for lighting what moves: a box of
// points `cell` units apart from `origin`, `count` each way, x fastest, then y, then z. A point
// is eight bytes: the light from all round (r, g, b), the light from one side (r, g, b), and the
// way that light comes from as two angles in 256ths of a turn (from the pole, round it). Empty
// when the map stores none, or stores another number of points than its box holds.
struct LightGrid {
  float origin[3] = {};
  float cell[3] = {64, 64, 128};
  int32_t count[3] = {};
  std::vector<uint8_t> points;
};

// One side of a brush: its plane (the solid is behind it) and its texinfo's surface.
struct BrushSide {
  uint32_t plane = 0;
  int32_t texture = -1;  // into Map::textures; −1: no surface (an empty name, no flags)
  int32_t flags = 0, value = 0;
};

struct Entity {
  std::vector<std::pair<std::string, std::string>> pairs;
  // The value of `key`, or "" when the block has none.
  const std::string& get(const std::string& key) const;
  // The same with the key's case ignored (ASCII; a family that reads its keys so: 38's "Team" is
  // "team"), an exact match first.
  const std::string& get_any_case(const std::string& key) const;
};

struct BspxLump {
  std::string name;            // as stored, up to 24 bytes
  std::vector<uint8_t> bytes;  // a copy: the map outlives the file
};

// A version 38 map's area: its portals out, `Map::area_portals[first, first + portals)`; and one
// of those: the portal's number (a game opens and shuts it) and the area across it (areas.hpp).
struct Area {
  int32_t portals = 0, first = 0;
};
struct AreaPortal {
  int32_t portal = 0, other = 0;
};

struct Map {
  Family family = Family::v29;
  int32_t version = 0;  // the header's: 29, 38, 46 or 47 (BSP2 reads as 29)
  bool st_texels = true;

  std::vector<Vertex> vertices;
  // The colour the map's compiler lit each vertex to, as stored: four bytes a vertex in step
  // with `vertices` (46; empty in the other families). A patch's grid blends its control
  // points' (patch_mesh.hpp).
  std::vector<uint8_t> vertex_rgba;
  std::vector<uint32_t> indices;
  std::vector<Surface> surfaces;
  std::vector<Texture> textures;
  std::vector<Lightmap> lightmaps;
  std::vector<uint8_t> light_rgb;

  std::vector<Plane> planes;
  std::vector<Node> nodes;
  // Each node's own faces, Map::surfaces[first, first + count): the faces lying on its plane (29,
  // BSP2, 38; empty for 46). `light_point` walks them. Not in `map_digest`.
  struct NodeSurfaces {
    uint32_t first = 0, count = 0;
  };
  std::vector<NodeSurfaces> node_surfaces;
  std::vector<Leaf> leaves;
  std::vector<Model> models;  // [0] the world

  int32_t clusters = 0;
  uint32_t row_bytes = 0;       // a cluster's row: one bit a cluster
  std::vector<uint8_t> pvs;     // clusters × row_bytes, decompressed
  std::vector<uint8_t> phs;     // the same shape; empty until build_phs
  std::vector<uint32_t> marks;  // the leaves' marked surfaces (Leaf::first_mark), surface indices

  std::vector<ClipNode> clip_nodes;  // every clip hull of every model (29 and BSP2)

  std::vector<Brush> brushes;          // 38, 46
  std::vector<BrushSide> brush_sides;  // the brushes' sides, runs of them
  std::vector<uint32_t> leaf_brushes;  // the leaves' brushes (Leaf::first_brush), brush indices
  std::vector<Area> areas;             // 38: the areas (areas.hpp), [0] never used
  std::vector<AreaPortal> area_portals;

  std::vector<PatchGrid> patch_grids;    // 46: every curved patch, in surface order
  std::vector<PatchSolid> patch_solids;  // the same rows: each patch as a solid (patch_solid.hpp)
  std::vector<float> patch_fine;         // the drawn grids' levels of detail (PatchGrid::fine)

  std::vector<Fog> fogs;  // 46: the fog volumes (Surface::fog)
  LightGrid light_grid;   // 46

  std::vector<BspxLump> bspx;  // in the directory's order (29 and BSP2)

  std::string entity_text;
  std::vector<Entity> entities;

  std::vector<Flare> flares;  // 46: the lights' flares its compiler left (its billboards)

  // The patches and the billboards read: counts, so a lab can say they are there.
  uint32_t patches = 0, billboards = 0;

  size_t triangles() const { return indices.size() / 3; }
};

// The leaf `p` (file coordinates) falls in, walking model `model`'s tree.
uint32_t leaf_at(const Map& map, const float p[3], uint32_t model = 0);
// Whether cluster `from` can see cluster `to`; a cluster of −1 sees nothing. No visibility data:
// everything sees everything.
bool cluster_sees(const Map& map, int32_t from, int32_t to);
// THE POTENTIALLY VISIBLE SET from leaf `leaf`: `seen` (one byte a surface, resized to the map's
// surfaces) set to 1 for every surface marked in a leaf whose cluster `leaf`'s cluster sees, 0
// elsewhere; the number set. A leaf with no cluster (the eye in solid, outside the map) sees every
// surface, as does a map with no visibility. Only the world's own leaves mark surfaces: a brush
// model's (a door, a lift) are the caller's to draw. With `areas` (one bit an area, area n bit
// n % 8 of byte n / 8; an area past its end counts as unset), a leaf in solid or in an area whose
// bit is unset marks nothing, with or without visibility: a room behind a shut door is not drawn.
// `also`: a second leaf whose cluster sees too (`second_view_leaf`); ~0u none.
// `rows`: the visibility to read in place of the map's own (`see_into_water`); empty, the map's.
uint32_t potentially_visible(const Map& map, uint32_t leaf, std::vector<uint8_t>* seen,
                             std::span<const uint8_t> areas = {}, uint32_t also = ~0u,
                             std::span<const uint8_t> rows = {});
// INTO THE WATER: the map's visibility with every open cluster seeing on into the water under the
// surfaces it sees. A map's compiler often worked out its visibility with liquids opaque, so from
// the air a pool's walls and floor are not in the set; a see-through water drawn over them then
// shows nothing (a black pool) or the map's far rooms from behind. Each open leaf lying on a water
// leaf's top passes that leaf's cluster and the water clusters it sees to whoever sees the open
// leaf. Rows as `Map::pvs`; empty when the map has no visibility.
void see_into_water(const Map& map, std::vector<uint8_t>* rows);
// THE SECOND VIEW POINT (38): a version 38 map's view also sees from a point 16 units below the
// eye (16 above when the eye's leaf holds contents, such as water), so the far side of a water
// surface stays drawn with the eye just over or under it. The leaf there, when it is not solid and
// its cluster is not the eye leaf's; ~0u otherwise, and always in another family.
uint32_t second_view_leaf(const Map& map, const float p[3], uint32_t eye_leaf);
// THE LEAVES A BOX TOUCHES in the world's tree (`lo`..`hi`, file coordinates): their indices into
// `out`, at most `most`; the number found, which is more than `most` when some did not fit (then
// `out` holds the first `most`). A leaf whose box the planes reach on both sides counts.
uint32_t box_leaves(const Map& map, const float lo[3], const float hi[3], uint32_t* out,
                    uint32_t most);
// THE CLUSTERS SEEN FROM A VIEW POINT: `seen` (one bit a cluster, `row_bytes` bytes) the union of
// the visible rows of every leaf within `slack` units of `p` each way, so an eye on a leaf's edge
// sees from both sides. No visibility, or the point outside every cluster: every bit set.
void clusters_seen_from(const Map& map, const float p[3], float slack, std::vector<uint8_t>& seen);
// The hearable row of `p`'s cluster as bits (build_phs first; without a PHS, every bit set).
void clusters_heard_from(const Map& map, const float p[3], std::vector<uint8_t>& heard);
// Fills `map->phs` from the PVS (nothing to do when it is already built or there is no PVS).
void build_phs(Map* map);
// Whether a sound in cluster `to` can be heard from cluster `from`; like cluster_sees, over the
// PHS (build_phs first: without one, everything hears everything).
bool cluster_hears(const Map& map, int32_t from, int32_t to);
// The contents number at `p` (file coordinates) in model `model`'s clip hull `hull` (1..3), or
// in its point tree for hull 0 (a leaf's contents). 38 and 46 have no clip hulls: hull 0 only.
int32_t hull_contents(const Map& map, const float p[3], uint32_t model, int hull);
// `p` in file units to the engine's frame in metres.
// The BSPX lump named `name` (any case), or nullptr.
const BspxLump* bspx_lump(const Map& map, std::string_view name);

void to_engine(const float p[3], double out[3]);
// An FNV-1a 64 digest of the whole view (geometry, lightmaps, tree, visibility, entities; 46's
// vertex colours, fog volumes and light grid are not in it).
uint64_t map_digest(const Map& map);

}  // namespace ge::brush
