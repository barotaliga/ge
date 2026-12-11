// MESHLETS (M105l; docs/rendering.md § Geometry and resources): a mesh cut into small clusters of
// at most 64 vertices and 124 triangles, the unit a mesh shader draws and a cluster cull tests.
// Each meshlet keeps its own vertex list (indices into the mesh's vertices) and its triangles as
// three one-byte local indices, so a workgroup loads its vertices once and emits its triangles from
// them.
//
// THE CUT is greedy and local: a meshlet starts at the first triangle not yet taken and grows by
// the neighbour (a triangle sharing a vertex with it) that adds the fewest new vertices, the
// nearest to its centroid among those, so a meshlet is a compact patch and its bounds are tight;
// when no neighbour fits, the next free triangle in index order starts or fills it. The same mesh
// always cuts the same way.
//
// THE BOUNDS a cull reads: a sphere round the meshlet's vertices, and a normal cone (axis, cutoff,
// apex): the meshlet faces away from a viewer at `eye` when
//   dot(normalize(apex - eye), axis) >= cutoff,
// so it can be skipped whole. A meshlet whose normals spread too far has cutoff 1 (never culled).
//
// ge:summary Meshlets: a mesh cut into 64-vertex, 124-triangle clusters with spheres and cones
// ge:keywords render meshlets mesh-shaders cluster-culling normal-cone backface-cluster
// ge:keywords build_meshlets meshlet_backfacing bounding-sphere local-indices
// ge:skill render
// ge:test tests/render_meshlets_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace ge::render {

struct Meshlet {
  uint32_t vertex_offset = 0;    // into Meshlets::vertices
  uint32_t triangle_offset = 0;  // into Meshlets::triangles, in bytes (3 a triangle)
  uint32_t vertex_count = 0;
  uint32_t triangle_count = 0;
  float center[3] = {};  // the bounding sphere
  float radius = 0.0f;
  float cone_apex[3] = {};
  float cone_axis[3] = {};
  float cone_cutoff = 1.0f;  // 1: never back-facing as a whole
};

struct Meshlets {
  std::vector<Meshlet> meshlets;
  std::vector<uint32_t> vertices;  // each meshlet's vertices, indices into the mesh
  std::vector<uint8_t> triangles;  // each meshlet's triangles, three local indices each
};

inline constexpr uint32_t kMeshletMaxVertices = 64;
inline constexpr uint32_t kMeshletMaxTriangles = 124;

// Cut a triangle list (`positions` xyz a vertex, `indices` three a triangle) into meshlets of at
// most `max_vertices` (3..255) vertices and `max_triangles` (1..255) triangles. Every triangle
// lands in exactly one meshlet with its winding kept.
Meshlets build_meshlets(std::span<const float> positions, std::span<const uint32_t> indices,
                        uint32_t max_vertices = kMeshletMaxVertices,
                        uint32_t max_triangles = kMeshletMaxTriangles);

// Whether the meshlet faces away from a viewer at `eye` as a whole (its cone test).
bool meshlet_backfacing(const Meshlet& m, const float eye[3]);

}  // namespace ge::render
