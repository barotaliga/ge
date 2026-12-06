// The map compiler's corner and edge book (edges.hpp).
//
// ge:summary Defines the corner and edge book both map layouts write their faces through
// ge:keywords map-compiler corners edges surfedges
// ge:skill brush
// ge:test tests/brush_compile_test.cpp
#include "brush/compile/edges.hpp"

#include <cstring>
#include <vector>

namespace ge::brush::mapc {

EdgeBook::EdgeBook(detail::Out& vertexes, detail::Out& edges, detail::Out& surfedges)
    : vertexes_(vertexes), edges_(edges), surfedges_(surfedges) {
  edges_.u16(0);
  edges_.u16(0);
}

uint32_t EdgeBook::corner(const V3& p) {
  const float f[3] = {float(p[0]), float(p[1]), float(p[2])};
  std::array<uint32_t, 3> key{};
  for (size_t k = 0; k < 3; ++k) std::memcpy(&key[k], &f[k], 4);
  auto it = corner_of_.find(key);
  if (it != corner_of_.end()) return it->second;
  for (float x : f) vertexes_.f32(x);
  corner_of_.emplace(key, corner_count_);
  return corner_count_++;
}

uint32_t EdgeBook::face(const Winding& w) {
  const uint32_t first = surfedge_count_;
  const size_t nv = w.size();
  std::vector<uint32_t> cs;
  cs.reserve(nv);
  for (size_t k = nv; k-- > 0;) cs.push_back(corner(w[k]));
  for (size_t k = 0; k < nv; ++k) {
    const uint32_t a = cs[k], b = cs[(k + 1) % nv];
    auto it = edge_of_.find({b, a});
    if (it != edge_of_.end()) {
      surfedges_.i32(-int32_t(it->second));
      edge_of_.erase(it);
    } else {
      edges_.u16(uint16_t(a));
      edges_.u16(uint16_t(b));
      edge_of_[{a, b}] = edge_count_;
      surfedges_.i32(int32_t(edge_count_++));
    }
    ++surfedge_count_;
  }
  return first;
}

}  // namespace ge::brush::mapc
