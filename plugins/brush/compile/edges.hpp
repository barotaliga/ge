// The map compiler's shared corners and edges, as both layouts write them (write29.cpp,
// write38.cpp): a corner once per exact float position, an edge once per pair of corners, and a
// face naming an edge another face already wrote backwards, with a negative surfedge.
//
// - Edge 0 is written first and named by no face (a surfedge of 0 could not be negated).
// - A face's corners go clockwise seen from where it faces: its counter-clockwise winding
//   walked backwards.
// - An edge serves two faces at most: once its reverse is named it is forgotten.
//
// ge:summary The map compiler's corner and edge book: shared corners, shared edges, surfedges
// ge:keywords map-compiler corners vertexes edges surfedges shared-edge winding clockwise
// ge:skill brush
// ge:test tests/brush_compile_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <utility>

#include "brush/bytes.hpp"
#include "brush/compile/geom.hpp"

namespace ge::brush::mapc {

// Writes corners into `vertexes`, edges into `edges` and a face's edge list into `surfedges`.
class EdgeBook {
 public:
  EdgeBook(detail::Out& vertexes, detail::Out& edges, detail::Out& surfedges);

  // The corner at `p` rounded to floats: its number, written the first time it is seen.
  uint32_t corner(const V3& p);
  // A face's edges written for its winding `w` (counter-clockwise from where it faces); the
  // number of its first surfedge.
  uint32_t face(const Winding& w);

  [[nodiscard]] uint32_t corners() const { return corner_count_; }

 private:
  detail::Out& vertexes_;
  detail::Out& edges_;
  detail::Out& surfedges_;
  std::map<std::array<uint32_t, 3>, uint32_t> corner_of_;
  std::map<std::pair<uint32_t, uint32_t>, uint32_t> edge_of_;
  uint32_t corner_count_ = 0, edge_count_ = 1, surfedge_count_ = 0;
};

}  // namespace ge::brush::mapc
