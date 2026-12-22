// READING A MAP of any classic BSP family into the one view (map.hpp). The family is told by the
// file's first bytes: version 29, the magic `BSP2`, or `IBSP` with version 38, 46 or 47 (47 is
// read as the 46 family: the same lumps and records, `Map::version` 47). Every lump is
// bounds-checked against the file and its element size before it is read, and every index the
// view keeps (planes, nodes, leaves, edges, vertices, textures, lightmaps, visibility offsets) is
// checked against what it points into, so a damaged or hostile file is refused with the lump,
// the record and the byte offset rather than read out of range.
//
// What a reader makes of each family:
// - **29, BSP2**: each face's polygon (its surfedges and edges) fanned into triangles, wound to
//   face the way its plane and side say; texture coordinates from the texinfo's two vectors; the
//   face's lightmap sized from its extents (one luxel every 16 texels, ceil and floor outward)
//   and its grey luxels repeated three times into `light_rgb`, so a `.lit` file (`read_lit`)
//   drops in place; the miptex names and sizes; leaf `i > 0` is cluster `i − 1`; the clip hulls'
//   nodes checked and counted (their trace is M18b's).
// - **38**: the same polygons; textures are the texinfo's names (sizes live in other files); RGB
//   luxels; the leaves' own clusters; the visibility's per-cluster offsets.
// - **46**: polygons and meshes from their mesh-vertex lists, curved patches cut into their
//   grids (patch_mesh.hpp: finer where they bend, to within `patch_error` units) and made to
//   meet where they share an edge (patch_seams.hpp), billboards
//   counted; shaders as textures; 128 × 128 lightmap pages; the uncompressed cluster rows; every
//   vertex's colour; the fog volumes and each face's; the light grid, placed by the world's box
//   and its `gridsize` key (64 64 128 without one). A 46 leaf stores no contents: `solid` is a
//   leaf with no cluster.
//
// The entity lump is parsed into blocks (`parse_entities`); a lump that does not parse refuses the
// map, naming the line.
//
// Pure: no allocation beyond the view, no state, the same view on every platform.
//
// ge:summary Reads any classic BSP family (29, BSP2, 38, 46) into the one map view, refusing damage
// ge:keywords read load bsp v29 bsp2 v38 v46 lump refuse validate lit entities parse pvs rle patch
// ge:keywords tessellate bezier miptex texinfo shader patch_error fog light-grid gridsize
// ge:skill brush
// ge:test tests/brush_read_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"

namespace ge::brush {

struct ReadOptions {
  // How far a curved patch's grid may stray from its curves, in map units (above 0, at most 64).
  float patch_error = 4;
  // Whether the grids of patches that meet are made to meet (patch_seams.hpp); off, each grid is
  // as it was cut on its own.
  bool patch_seams = true;
  // Whether a 46 map's teleporter fields are marked as such (Texture::portal), to be drawn as a
  // field (r_teleports in the modern look); off, they stay plain faces drawn by their materials.
  bool portal_fields = false;
  // Whether a 46 map's flames are marked as such (Texture::fire), to be burnt as gas (r_flames in
  // the modern look); off, they stay faces drawn by their materials.
  bool flame_fires = false;
  // How strongly a 46 map's texture of this name lights the room when the map is compiled (its
  // material's `q3map_surfacelight`; 0 none), set as its Texture::lamp: its faces are then a
  // lamp's, a real source the lights are sorted by (light_sources.hpp) and a panel's light.
  // Unset: no 46 texture is a lamp.
  std::function<int32_t(std::string_view name)> lamp_of;
  // Whether a 46 map's texture of this name is a sky by its material though the map did not mark
  // it (a script given its sky after the map was compiled). Unset: the map's marks alone.
  std::function<bool(std::string_view name)> sky_of;
};

// The map in `bytes`; false with the reason in `*error` (`*out` is then unspecified).
bool read_bsp(std::span<const uint8_t> bytes, Map* out, std::string* error,
              const ReadOptions& opts = {});
// The family the first bytes of a map file name, without reading it: Family::v29 with `*ok` false
// for bytes `read_bsp` would refuse at its first look.
Family family_of(std::span<const uint8_t> bytes, bool* ok = nullptr);
// A `.lit` file's RGB luxels into a 29 or BSP2 map read from the same compile.
bool read_lit(std::span<const uint8_t> bytes, Map* map, std::string* error);
// `{ "key" "value" ... }` blocks; `//` comments to the end of a line and `/* ... */` blocks are
// skipped.
bool parse_entities(std::string_view text, std::vector<Entity>* out, std::string* error);

}  // namespace ge::brush
