// THE LATTICE: a scene's faces sorted into sheets (one a plane), the tiles of each sheet's grid
// that some face covers, and where each of a tile's grid points stands on those faces.
//
// ge:summary The light field's lattice: planes into sheets, covered tiles, a tile's points on faces
// ge:keywords relight lattice sheet tile plane grid coplanar tile-points nearest-point spacing
// ge:keywords lent-tile black-patch
// ge:skill render
// ge:test tests/relight_field_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "relight/field.hpp"

namespace ge::relight {

struct Lattice {
  std::vector<uint32_t> tri_first;  // tile -> its first entry in `tris`, one past the end after it
  std::vector<uint32_t> tris;       // the triangles near each tile (within a point's reach)
};

// A tile's view points: where each stands on a face, and whether any face reads it.
struct TilePoints {
  float p[kPoints * kPoints][3];
  uint32_t tri[kPoints * kPoints];
  bool used[kPoints * kPoints];
  bool moved[kPoints * kPoints];  // it is no place on a face: `p` is the nearest that is
  float away[kPoints * kPoints];  // cells from its place on the grid to where it stands
  int count = 0;
};

// Fills the field's sheets, tri_sheet, table and tiles (their place and round), at `spacing` or the
// first doubling step of it whose tiles fit the spec. Half done once `spec.stop` is set.
void build_lattice(const bake::Scene& scene, const Spec& spec, Field& field, Lattice& lattice);
void tile_points(const bake::Scene& scene, const Field& field, const Lattice& lattice,
                 uint32_t tile, TilePoints& out);
// The tile under point `p` of a face on sheet `sheet` (kNone: none), and the point's place on it in
// cells, 0 to 8 each way.
uint32_t tile_under(const Field& field, uint32_t sheet, const double p[3], double at[2]);
// Field::table with every place no face covers naming the nearest tile of its sheet (steps up, down
// and across), marked kLent: a pixel that asks where nothing was worked out is lit as the wall
// nearest it, never black. A sheet with no tile at all keeps its kNone.
std::vector<uint32_t> lent_table(const Field& field);

}  // namespace ge::relight
