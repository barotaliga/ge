// The version 46 reader (and version 47's: the same seventeen lumps and records, the header's
// version kept in Map::version): seventeen lumps; vertices carry their own texture and lightmap
// coordinates, normals and colours; a face is a polygon or a mesh (triangles from a mesh-vertex
// list), a curved patch (a grid of control points, cut into its drawn grid by patch_mesh.hpp), or
// a billboard, and may lie in a fog volume; the light grid's points are kept and its box placed
// once the entities are read (`place_light_grid`); textures are
// shaders by name with their surface and content flags; lightmaps are 128 × 128 RGB pages; the
// visibility is one uncompressed row a cluster. What a box collides with is read too: the
// brushes (contents from their shader, their sides' surface flags from theirs), each leaf's
// brushes and surfaces, each brush model's own run of brushes, and every patch as a solid
// (patch_solid.hpp). A plane is typed here: axis k when its normal's component k is exactly 1.
//
// ge:summary Reads version 46 maps: meshes, tessellated patches, shaders, lightmap pages, rows
// ge:keywords v46 read shader vertex meshvert face polygon mesh patch billboard tessellate bezier
// ge:keywords biquadratic lightmap page visdata cluster brush brushside leafbrush leafface
// ge:keywords patch-solid contents surface-flags plane-type area vertex-colour fog light-grid
// ge:keywords gridsize place_light_grid patch-mesh
// ge:skill brush
// ge:test tests/brush_read_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>

#include "brush/patch_mesh.hpp"
#include "brush/patch_seams.hpp"
#include "brush/read_parts.hpp"

namespace ge::brush {

namespace {

using detail::Cursor;
using detail::Lump;

enum : uint8_t {
  kEntities,
  kShaders,
  kPlanes,
  kNodes,
  kLeafs,
  kLeaffaces,
  kLeafbrushes,
  kModels,
  kBrushes,
  kBrushsides,
  kVertexes,
  kMeshverts,
  kEffects,
  kFaces,
  kLightmaps,
  kLightvols,
  kVisdata
};
constexpr std::array<const char*, 17> kNames = {
    "entities",    "shaders", "planes",    "nodes",      "leafs",    "leaffaces",
    "leafbrushes", "models",  "brushes",   "brushsides", "vertexes", "meshverts",
    "effects",     "faces",   "lightmaps", "lightvols",  "visdata"};

constexpr int32_t kSkyFlag = 0x4;  // a shader's surface flag
constexpr int32_t kLavaContents = 0x8, kSlimeContents = 0x10, kWaterContents = 0x20;
constexpr int32_t kLiquid = kLavaContents | kSlimeContents | kWaterContents;
constexpr int32_t kTranslucentContents = 0x20000000;  // drawn, but lets light through
constexpr uint32_t kPage = 128, kPageBytes = 128 * 128 * 3;
// A patch's tessellation is bounded so a hostile file cannot ask for unbounded memory.
constexpr uint64_t kMaxVertices = 1u << 23;
enum FaceType : uint8_t { kPolygon = 1, kPatch = 2, kMesh = 3, kBillboard = 4 };

// Turns a surface's triangles round when, summed, they face against its vertices' normals.
void orient(Map* m, Surface& s) {
  double agree = 0;
  for (uint32_t t = s.first; t + 2 < s.first + s.count; t += 3) {
    const float* from = m->vertices[m->indices[t]].pos;
    double edge[2][3], n[3];
    for (uint32_t e = 0; e < 2; ++e) {
      const float* to = m->vertices[m->indices[t + 1 + e]].pos;
      for (int k = 0; k < 3; ++k) edge[e][k] = double(to[k]) - from[k];
    }
    for (int k = 0; k < 3; ++k) {
      const int next = (k + 1) % 3, last = (k + 2) % 3;
      n[k] = edge[0][next] * edge[1][last] - edge[0][last] * edge[1][next];
    }
    for (int v = 0; v < 3; ++v) {
      const float* vn = m->vertices[m->indices[t + uint32_t(v)]].nrm;
      agree += n[0] * vn[0] + n[1] * vn[1] + n[2] * vn[2];
    }
  }
  if (agree >= 0) return;
  s.turned = true;
  for (uint32_t t = s.first; t + 2 < s.first + s.count; t += 3) {
    std::swap(m->indices[t + 1], m->indices[t + 2]);
  }
}

}  // namespace

bool read_v46(std::span<const uint8_t> file, int32_t version, Map* out, std::string* err,
              const ReadOptions& o) {
  Map& m = *out;
  m.family = Family::v46;
  m.version = version;
  m.st_texels = false;
  const Family f = m.family;
  if (!(o.patch_error > 0) || o.patch_error > 64) {
    return detail::refuse(err, f,
                          "patch_error " + std::to_string(o.patch_error) + " is not above 0 to 64",
                          "pass ReadOptions::patch_error in that range (4 by default)");
  }
  Cursor head{file};
  head.skip(8);
  std::vector<Lump> L;
  if (!detail::read_lumps(head, f, kNames, file.size(), &L, err)) return false;
  const auto lump = [&](size_t i) { return detail::at_lump(file, L[i]); };
  size_t n = 0;

  {
    Cursor c = lump(kEntities);
    m.entity_text = c.name(L[kEntities].len);
  }

  if (!detail::count_of(L[kShaders], 72, f, &n, err)) return false;
  {
    Cursor c = lump(kShaders);
    for (size_t i = 0; i < n; ++i) {
      Texture t;
      t.name = c.name(64);
      t.flags = c.u32();
      c.skip(4);
      m.textures.push_back(t);
    }
  }
  std::vector<int32_t> shader_contents(n);
  {
    Cursor c = lump(kShaders);
    for (int32_t& x : shader_contents) {
      c.skip(68);
      x = c.i32();
    }
    // The marks: the sky by its flag or its material, a liquid's kind by its contents (else by its
    // name), a face that lets light through by its contents, a teleporter's field by its name (when
    // asked).
    for (size_t i = 0; i < m.textures.size(); ++i) {
      Texture& t = m.textures[i];
      const int32_t k = shader_contents[i];
      t.sky = (t.flags & kSkyFlag) != 0 || (o.sky_of && o.sky_of(t.name));
      t.contents = k;
      t.clear = (k & kTranslucentContents) != 0;
      t.liquid = (k & kLavaContents)    ? Liquid::lava
                 : (k & kSlimeContents) ? Liquid::slime
                 : (k & kWaterContents) ? Liquid::water
                                        : Liquid::none;
      t.portal = o.portal_fields && portal_field_name(t.name);
      t.fire = o.flame_fires && flame_fire_name(t.name);
      if (o.lamp_of && !t.sky && t.liquid == Liquid::none) t.lamp = std::max(o.lamp_of(t.name), 0);
    }
  }

  if (!detail::count_of(L[kPlanes], 16, f, &n, err)) return false;
  m.planes.resize(n);
  {
    Cursor c = lump(kPlanes);
    for (Plane& p : m.planes) {
      for (float& x : p.n) x = c.f32();
      p.d = c.f32();
      p.type = p.n[0] == 1.0f ? 0 : p.n[1] == 1.0f ? 1 : p.n[2] == 1.0f ? 2 : 3;
    }
  }

  if (!detail::count_of(L[kNodes], 36, f, &n, err)) return false;
  m.nodes.resize(n);
  {
    Cursor c = lump(kNodes);
    for (Node& node : m.nodes) {
      node.plane = c.u32();
      for (int32_t& ch : node.child) ch = c.i32();
      c.skip(24);
    }
  }

  if (!detail::count_of(L[kVertexes], 44, f, &n, err)) return false;
  m.vertices.resize(n);
  m.vertex_rgba.resize(n * 4);
  {
    Cursor c = lump(kVertexes);
    for (size_t i = 0; i < n; ++i) {
      Vertex& v = m.vertices[i];
      for (float& x : v.pos) x = c.f32();
      for (float& x : v.st) x = c.f32();
      for (float& x : v.lm) x = c.f32();
      for (float& x : v.nrm) x = c.f32();
      const uint32_t rgba = c.u32();  // stored r, g, b, a: the low byte first
      for (size_t k = 0; k < 4; ++k) m.vertex_rgba[i * 4 + k] = uint8_t(rgba >> (8 * k));
    }
  }
  const size_t file_vertices = n;

  std::vector<int32_t> meshverts;
  if (!detail::count_of(L[kMeshverts], 4, f, &n, err)) return false;
  meshverts.resize(n);
  {
    Cursor c = lump(kMeshverts);
    for (int32_t& x : meshverts) x = c.i32();
  }

  if (L[kLightmaps].len % kPageBytes != 0) {
    return detail::refuse(err, f, "the lightmap lump is not whole 128 × 128 pages",
                          "the file is damaged: re-run the map's light step");
  }
  m.light_rgb.assign(file.begin() + L[kLightmaps].off,
                     file.begin() + L[kLightmaps].off + L[kLightmaps].len);
  for (uint32_t p = 0; p < L[kLightmaps].len / kPageBytes; ++p) {
    m.lightmaps.push_back(Lightmap{kPage, kPage, p * kPageBytes});
  }

  size_t fog_count = 0;
  if (!detail::count_of(L[kEffects], 72, f, &fog_count, err)) return false;

  if (!detail::count_of(L[kFaces], 104, f, &n, err)) return false;
  std::vector<PatchMesh> meshes;  // each patch's grid, in step with `m.patch_grids`
  size_t cut_vertices = 0;        // and how many vertices they hold as cut
  {
    Cursor c = lump(kFaces);
    PatchMesh mesh;
    for (size_t i = 0; i < n; ++i) {
      const int32_t shader = c.i32();
      const int32_t fog = c.i32();
      const int32_t type = c.i32();
      const int32_t vertex = c.i32(), n_vertexes = c.i32();
      const int32_t meshvert = c.i32(), n_meshverts = c.i32();
      const int32_t lm_index = c.i32();
      c.skip(16);       // the lightmap's corner and size on its page
      float origin[3];  // its origin; a billboard's place
      for (float& x : origin) x = c.f32();
      // A patch keeps its group's box here (the patches that thin alike); a polygon, its
      // lightmap's axes.
      float group[2][3];
      for (auto& corner : group) {
        for (float& x : corner) x = c.f32();
      }
      float face_normal[3];
      for (float& x : face_normal) x = c.f32();
      const int32_t size_w = c.i32(), size_h = c.i32();
      const std::string where = "face " + std::to_string(i);
      if (shader < 0 || size_t(shader) >= m.textures.size()) {
        return detail::refuse(err, f, where + " names a shader not in the map",
                              "the file is damaged: rebuild the map");
      }
      // A billboard is only counted, and compilers leave its fog number 0 in a map with no fog.
      if (type != kBillboard && fog >= 0 && size_t(fog) >= fog_count) {
        return detail::refuse(err, f, where + " lies in a fog volume the map does not have",
                              "the file is damaged: rebuild the map");
      }
      if (vertex < 0 || n_vertexes < 0 || size_t(vertex) > file_vertices ||
          size_t(n_vertexes) > file_vertices - size_t(vertex)) {
        return detail::refuse(err, f, where + "'s vertices lie outside the vertex lump",
                              "the file is damaged: rebuild the map");
      }
      Surface s;
      s.texture = uint32_t(shader);
      // A map compiled without its light names pages it does not have: lit by its vertices.
      s.lightmap = lm_index >= 0 && size_t(lm_index) < m.lightmaps.size() ? lm_index : -1;
      s.fog = fog >= 0 && type != kBillboard ? fog : -1;
      if (type == kPolygon) std::copy_n(face_normal, 3, s.normal);
      bool wound = false;  // its triangles already face the way its vertices' normals do
      s.first = uint32_t(m.indices.size());
      const Texture& tex = m.textures[size_t(shader)];
      s.kind = tex.sky                                       ? SurfaceKind::sky
               : (shader_contents[size_t(shader)] & kLiquid) ? SurfaceKind::liquid
                                                             : SurfaceKind::planar;
      if (type == kPolygon || type == kMesh) {
        if (meshvert < 0 || n_meshverts < 0 || n_meshverts % 3 != 0 ||
            size_t(meshvert) > meshverts.size() ||
            size_t(n_meshverts) > meshverts.size() - size_t(meshvert)) {
          return detail::refuse(err, f, where + "'s mesh vertices lie outside their lump",
                                "the file is damaged: rebuild the map");
        }
        for (int32_t k = 0; k < n_meshverts; ++k) {
          const int32_t mv = meshverts[size_t(meshvert) + size_t(k)];
          if (mv < 0 || mv >= n_vertexes) {
            return detail::refuse(err, f, where + " has a mesh vertex outside its own vertices",
                                  "the file is damaged: rebuild the map");
          }
          m.indices.push_back(uint32_t(vertex + mv));
        }
        if (type == kMesh) s.kind = SurfaceKind::mesh;
      } else if (type == kPatch) {
        if (size_w < 3 || size_h < 3 || size_w % 2 == 0 || size_h % 2 == 0 || size_w > 65 ||
            size_h > 65 || size_w * size_h != n_vertexes) {
          return detail::refuse(err, f,
                                where + " is a patch of " + std::to_string(size_w) + " × " +
                                    std::to_string(size_h) + " control points (odd, 3..65, and " +
                                    "its vertex count)",
                                "the file is damaged: rebuild the map");
        }
        const std::span<const Vertex> ctrl(m.vertices.data() + vertex, size_t(n_vertexes));
        const std::span<const uint8_t> ctrl_rgba(m.vertex_rgba.data() + size_t(vertex) * 4,
                                                 size_t(n_vertexes) * 4);
        if (!build_patch_mesh(ctrl, ctrl_rgba, size_w, size_h, o.patch_error, &mesh)) {
          return detail::refuse(err, f, where + "'s patch could not be cut into a grid",
                                "the file is damaged: rebuild the map");
        }
        if (m.vertices.size() + cut_vertices + mesh.vertices.size() > kMaxVertices) {
          return detail::refuse(
              err, f,
              where + "'s patch takes the map past " + std::to_string(kMaxVertices) + " vertices",
              "read it with a higher ReadOptions::patch_error");
        }
        cut_vertices += mesh.vertices.size();
        PatchGrid g{uint32_t(m.surfaces.size()), uint32_t(vertex), uint16_t(size_w),
                    uint16_t(size_h)};
        float reach_sq = 0;
        for (int a = 0; a < 3; ++a) {
          g.lod_centre[a] = (group[0][a] + group[1][a]) * 0.5f;
          const float d = group[0][a] - g.lod_centre[a];
          reach_sq += d * d;
        }
        g.lod_radius = std::sqrt(reach_sq);
        // Its vertices and triangles are laid out below, once every grid is cut.
        s.kind = SurfaceKind::patch;
        s.patch = int32_t(m.patch_grids.size());
        m.patch_grids.push_back(g);
        meshes.push_back(mesh);
        wound = true;
        ++m.patches;
      } else if (type == kBillboard) {  // a flare: the light's colour in the first axis' place
        Flare fl;
        fl.texture = uint32_t(shader);
        std::copy_n(origin, 3, fl.origin);
        std::copy_n(group[0], 3, fl.colour);
        std::copy_n(face_normal, 3, fl.normal);
        m.flares.push_back(fl);
        ++m.billboards;
      } else {
        return detail::refuse(err, f, where + " is of type " + std::to_string(type) + " (1..4)",
                              "the file is damaged or of a later variant: rebuild the map");
      }
      s.count = uint32_t(m.indices.size()) - s.first;
      if (!wound) orient(&m, s);
      m.surfaces.push_back(s);
    }
  }

  // The patches' grids made to meet (patch_seams.hpp), then laid out: their vertices after the
  // file's own, every surface's triangles in the surfaces' order.
  if (o.patch_seams) {
    close_patch_seams(meshes, m.patch_grids);
    share_patch_detail(meshes, m.patch_grids);
  }
  if (!meshes.empty()) {
    std::vector<uint32_t> indices;
    indices.reserve(m.indices.size() + cut_vertices * 6);
    for (Surface& s : m.surfaces) {
      const auto first = uint32_t(indices.size());
      if (s.patch < 0) {
        indices.insert(indices.end(), m.indices.begin() + s.first,
                       m.indices.begin() + s.first + s.count);
      } else {
        const PatchMesh& cut = meshes[size_t(s.patch)];
        PatchGrid& g = m.patch_grids[size_t(s.patch)];
        g.mesh_vertex = uint32_t(m.vertices.size());
        g.cols = uint16_t(cut.cols);
        g.rows = uint16_t(cut.rows);
        g.fine = uint32_t(m.patch_fine.size());
        m.patch_fine.insert(m.patch_fine.end(), cut.col_fine.begin(), cut.col_fine.end());
        m.patch_fine.insert(m.patch_fine.end(), cut.row_fine.begin(), cut.row_fine.end());
        patch_mesh_indices(cut.cols, cut.rows, g.mesh_vertex, &indices);
        m.vertices.insert(m.vertices.end(), cut.vertices.begin(), cut.vertices.end());
        m.vertex_rgba.insert(m.vertex_rgba.end(), cut.rgba.begin(), cut.rgba.end());
        s.count = uint32_t(indices.size()) - first;
      }
      s.first = first;
    }
    m.indices = std::move(indices);
  }

  // A patch's solid, from its control points as stored.
  m.patch_solids.resize(m.patch_grids.size());
  {
    std::vector<float> pts;
    for (size_t i = 0; i < m.patch_grids.size(); ++i) {
      const PatchGrid& g = m.patch_grids[i];
      pts.clear();
      for (uint32_t k = 0; k < uint32_t(g.width) * g.height; ++k) {
        const float* q = m.vertices[g.first_vertex + k].pos;
        pts.insert(pts.end(), {q[0], q[1], q[2]});
      }
      std::string why;
      if (!build_patch_solid(pts, g.width, g.height, &m.patch_solids[i], &why)) {
        return detail::refuse(err, f,
                              "face " + std::to_string(g.surface) + "'s patch has no solid: " + why,
                              "the patch is damaged or too finely curved: rebuild the map");
      }
    }
  }

  size_t brush_count = 0, side_count = 0;
  if (!detail::count_of(L[kBrushsides], 8, f, &side_count, err)) return false;
  {
    Cursor c = lump(kBrushsides);
    m.brush_sides.resize(side_count);
    for (size_t i = 0; i < side_count; ++i) {
      const int32_t plane = c.i32(), shader = c.i32();
      if (plane < 0 || size_t(plane) >= m.planes.size() || shader < 0 ||
          size_t(shader) >= m.textures.size()) {
        return detail::refuse(
            err, f, "brush side " + std::to_string(i) + " names a plane or shader not in the map",
            "the file is damaged: rebuild the map");
      }
      BrushSide& side = m.brush_sides[i];
      side.plane = uint32_t(plane);
      side.texture = shader;
      side.flags = int32_t(m.textures[size_t(shader)].flags);
    }
  }
  if (!detail::count_of(L[kBrushes], 12, f, &brush_count, err)) return false;
  {
    Cursor c = lump(kBrushes);
    m.brushes.resize(brush_count);
    for (size_t i = 0; i < brush_count; ++i) {
      const int32_t first = c.i32(), sides = c.i32(), shader = c.i32();
      if (first < 0 || sides < 0 || size_t(first) > side_count ||
          size_t(sides) > side_count - size_t(first) || shader < 0 ||
          size_t(shader) >= m.textures.size()) {
        return detail::refuse(
            err, f, "brush " + std::to_string(i) + " names sides or a shader not in the map",
            "the file is damaged: rebuild the map");
      }
      m.brushes[i] = Brush{uint32_t(first), uint32_t(sides), shader_contents[size_t(shader)]};
    }
  }

  // The fog volumes: each one's brush gives its box (the brush's first six sides are its box's:
  // low x, high x, low y, high y, low z, high z) and the side fog is looked into through.
  {
    Cursor c = lump(kEffects);
    m.fogs.resize(fog_count);
    for (size_t i = 0; i < fog_count; ++i) {
      Fog& fog = m.fogs[i];
      fog.material = c.name(64);
      const int32_t brush = c.i32(), side = c.i32();
      if (brush < 0 || size_t(brush) >= brush_count || m.brushes[size_t(brush)].sides < 6 ||
          side < -1 || (side >= 0 && uint32_t(side) >= m.brushes[size_t(brush)].sides)) {
        return detail::refuse(
            err, f, "fog volume " + std::to_string(i) + " names a brush or a side not in the map",
            "the file is damaged: rebuild the map");
      }
      fog.brush = uint32_t(brush);
      const BrushSide* sides = &m.brush_sides[m.brushes[size_t(brush)].first_side];
      for (size_t a = 0; a < 3; ++a) {
        fog.mins[a] = -m.planes[sides[2 * a].plane].d;
        fog.maxs[a] = m.planes[sides[2 * a + 1].plane].d;
      }
      fog.plane = side >= 0 ? int32_t(sides[side].plane) : -1;
    }
  }

  // The light grid's points as stored; `place_light_grid` sizes its box once the entities are
  // read.
  m.light_grid.points.assign(file.begin() + L[kLightvols].off,
                             file.begin() + L[kLightvols].off + L[kLightvols].len);

  if (!detail::count_of(L[kModels], 40, f, &n, err)) return false;
  {
    Cursor c = lump(kModels);
    m.models.resize(n);
    for (size_t i = 0; i < n; ++i) {
      Model& md = m.models[i];
      for (float& x : md.mins) x = c.f32();
      for (float& x : md.maxs) x = c.f32();
      const int32_t first = c.i32(), count = c.i32();
      const int32_t brush = c.i32(), brushes = c.i32();
      if (first < 0 || count < 0 || size_t(first) > m.surfaces.size() ||
          size_t(count) > m.surfaces.size() - size_t(first) || brush < 0 || brushes < 0 ||
          size_t(brush) > brush_count || size_t(brushes) > brush_count - size_t(brush)) {
        return detail::refuse(
            err, f, "model " + std::to_string(i) + " names faces or brushes not in the map",
            "the file is damaged: rebuild the map");
      }
      md.first_surface = uint32_t(first);
      md.surface_count = uint32_t(count);
      md.first_brush = uint32_t(brush);
      md.brush_count = uint32_t(brushes);
      md.head_node = m.nodes.empty() ? -1 : 0;  // brush models have no tree of their own
    }
  }

  if (!detail::count_of(L[kLeaffaces], 4, f, &n, err)) return false;
  {
    Cursor c = lump(kLeaffaces);
    m.marks.resize(n);
    for (size_t i = 0; i < n; ++i) {
      const int32_t face = c.i32();
      if (face < 0 || size_t(face) >= m.surfaces.size()) {
        return detail::refuse(err, f,
                              "leaf face " + std::to_string(i) + " names a face not in the map",
                              "the file is damaged: rebuild the map");
      }
      m.marks[i] = uint32_t(face);
    }
  }
  if (!detail::count_of(L[kLeafbrushes], 4, f, &n, err)) return false;
  {
    Cursor c = lump(kLeafbrushes);
    m.leaf_brushes.resize(n);
    for (size_t i = 0; i < n; ++i) {
      const int32_t brush = c.i32();
      if (brush < 0 || size_t(brush) >= brush_count) {
        return detail::refuse(err, f,
                              "leaf brush " + std::to_string(i) + " names a brush not in the map",
                              "the file is damaged: rebuild the map");
      }
      m.leaf_brushes[i] = uint32_t(brush);
    }
  }

  const auto vis = file.subspan(L[kVisdata].off, L[kVisdata].len);
  if (!vis.empty()) {
    Cursor c{vis};
    const int32_t clusters = c.i32(), row = c.i32();
    if (c.bad || clusters < 0 || row < (clusters + 7) / 8 ||
        uint64_t(clusters) * uint64_t(row) > vis.size() - 8) {
      return detail::refuse(err, f, "the visibility's rows do not fit its lump",
                            "the visibility is damaged: re-run the map's vis step");
    }
    m.clusters = clusters;
    m.row_bytes = uint32_t(row);
    // Checked above to fit the lump, so the count fits the iterator's difference type.
    const auto bytes = static_cast<std::ptrdiff_t>(size_t(clusters) * size_t(row));
    m.pvs.assign(vis.begin() + 8, vis.begin() + 8 + bytes);
  }

  if (!detail::count_of(L[kLeafs], 48, f, &n, err)) return false;
  {
    Cursor c = lump(kLeafs);
    m.leaves.resize(n);
    for (size_t i = 0; i < n; ++i) {
      Leaf& lf = m.leaves[i];
      lf.cluster = c.i32();
      lf.area = c.i32();
      for (float& x : lf.mins) x = float(c.i32());
      for (float& x : lf.maxs) x = float(c.i32());
      const int32_t face = c.i32(), faces = c.i32();
      const int32_t brush = c.i32(), brushes = c.i32();
      if (face < 0 || faces < 0 || size_t(face) > m.marks.size() ||
          size_t(faces) > m.marks.size() - size_t(face) || brush < 0 || brushes < 0 ||
          size_t(brush) > m.leaf_brushes.size() ||
          size_t(brushes) > m.leaf_brushes.size() - size_t(brush)) {
        return detail::refuse(
            err, f,
            "leaf " + std::to_string(i) + " names leaf faces or leaf brushes not in the map",
            "the file is damaged: rebuild the map");
      }
      lf.first_mark = uint32_t(face);
      lf.marks = uint32_t(faces);
      lf.first_brush = uint32_t(brush);
      lf.brushes = uint32_t(brushes);
      if (lf.cluster < 0) lf.cluster = -1;
      lf.solid = lf.cluster < 0;
      // A cluster is one the visibility has a row for; with no visibility, there are no more
      // clusters than leaves.
      if (lf.cluster >= 0 && (vis.empty() ? size_t(lf.cluster) >= n : lf.cluster >= m.clusters)) {
        return detail::refuse(err, f,
                              "leaf " + std::to_string(i) + " is in cluster " +
                                  std::to_string(lf.cluster) + ", which the map does not have",
                              "the file is damaged: rebuild the map");
      }
    }
  }
  if (vis.empty()) {
    for (const Leaf& lf : m.leaves) m.clusters = std::max(m.clusters, lf.cluster + 1);
    m.row_bytes = uint32_t((m.clusters + 7) / 8);
    m.pvs.assign(size_t(m.clusters) * m.row_bytes, 0xff);
  }
  return true;
}

namespace detail {

void place_light_grid(Map* map) {
  LightGrid& g = map->light_grid;
  if (!map->entities.empty()) {
    float cell[3];
    const std::string& text = map->entities[0].get("gridsize");
    if (std::sscanf(text.c_str(), "%f %f %f", &cell[0], &cell[1], &cell[2]) == 3) {
      for (int a = 0; a < 3; ++a) g.cell[a] = cell[a];
    }
  }
  bool fits = !map->models.empty() && !g.points.empty();
  uint64_t points = 1;
  for (int a = 0; a < 3 && fits; ++a) {
    if (!(g.cell[a] > 0)) {
      fits = false;
      break;
    }
    const Model& world = map->models[0];
    g.origin[a] = g.cell[a] * std::ceil(world.mins[a] / g.cell[a]);
    const float top = g.cell[a] * std::floor(world.maxs[a] / g.cell[a]);
    const float steps = (top - g.origin[a]) / g.cell[a] + 1;
    fits = steps >= 1 && steps <= 4096;
    g.count[a] = fits ? int32_t(steps) : 0;
    points *= uint64_t(g.count[a]);
  }
  if (!fits || points * 8 != g.points.size()) {
    g.points.clear();
    for (int32_t& n : g.count) n = 0;
  }
}

}  // namespace detail

}  // namespace ge::brush
