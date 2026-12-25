// THE BAKED LIGHT UNDER A POINT on the brush plugin's fixture map: over every room's floor a point
// finds its floor's light, the same as the face's own luxels say; outside the map, nothing; a map
// with no lightmaps gives an empty probe.
//
// ge:summary Test: the light under a point read off the fixture's lightmaps, and nothing outside
// ge:keywords test brush light-probe light_below make_light_probe lightmap floor fixture
// ge:keywords lightmap_at light_point
// ge:skill brush testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "brush/light_probe.hpp"
#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"

namespace br = ge::brush;

namespace {

br::Map fixture_map() {
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v29, &bytes, &error));
  CHECK(br::read_bsp(bytes, &map, &error));
  return map;
}

}  // namespace

TEST(every_rooms_floor_is_found_under_a_point_over_it) {
  const br::Map map = fixture_map();
  const br::LightProbe probe = br::make_light_probe(map);
  CHECK(probe.nx > 0 && probe.ny > 0);
  CHECK(!probe.tris.empty());
  const br::Fixture fx = br::sample_fixture();
  for (const br::FixtureRoom& r : fx.rooms) {
    const float p[3] = {0.5f * float(r.min[0] + r.max[0]), 0.5f * float(r.min[1] + r.max[1]),
                        float(r.min[2]) + 40};
    float rgb[3] = {-1, -1, -1};
    CHECK(br::light_below(probe, map, p, rgb));
    for (float c : rgb) CHECK(c >= 0 && c <= 1);
    CHECK(rgb[0] + rgb[1] + rgb[2] > 0);  // every fixture room is lit
  }
}

// The grid made of the floors' light: a point in the open holds the light under it, one in solid
// none, and it is read as a stored one is.
TEST(a_grid_of_the_floors_light_is_lit_in_the_open_and_dark_in_solid) {
  const br::Map map = fixture_map();
  const br::LightProbe probe = br::make_light_probe(map);
  const br::LightGrid grid = br::floor_light_grid(probe, map);
  CHECK(grid.points.size() ==
        size_t(grid.count[0]) * size_t(grid.count[1]) * size_t(grid.count[2]) * 8);
  size_t lit = 0, dark = 0, i = 0;
  for (int z = 0; z < grid.count[2]; ++z)
    for (int y = 0; y < grid.count[1]; ++y)
      for (int x = 0; x < grid.count[0]; ++x, i += 8) {
        const float at[3] = {grid.origin[0] + float(x) * grid.cell[0],
                             grid.origin[1] + float(y) * grid.cell[1],
                             grid.origin[2] + float(z) * grid.cell[2]};
        const bool solid = map.leaves[br::leaf_at(map, at)].solid;
        const bool stored = grid.points[i] + grid.points[i + 1] + grid.points[i + 2] != 0;
        CHECK(!(solid && stored));
        float floor[3];
        if (stored && br::light_below(probe, map, at, floor))
          // Both halves together: half the floor's byte, since a grid's counts twice as much.
          CHECK(std::fabs(float(grid.points[i] + grid.points[i + 3]) -
                          std::max(4.0f, floor[0] * 255) / 2) <= 1.0f);
        (stored ? lit : dark)++;
      }
  CHECK(lit > 0 && dark > 0);
  CHECK(br::floor_light_grid({}, map).points.empty());
}

TEST(nothing_is_found_outside_the_map_or_above_its_reach) {
  const br::Map map = fixture_map();
  const br::LightProbe probe = br::make_light_probe(map);
  float rgb[3];
  const float far[3] = {1e5f, 1e5f, 0};
  CHECK(!br::light_below(probe, map, far, rgb));
  const br::Fixture fx = br::sample_fixture();
  const br::FixtureRoom& r = fx.rooms[0];
  const float high[3] = {0.5f * float(r.min[0] + r.max[0]), 0.5f * float(r.min[1] + r.max[1]),
                         float(r.min[2]) + 40};
  CHECK(!br::light_below(probe, map, high, rgb, 10));  // the floor is 40 units down
}

TEST(a_map_with_no_lightmaps_gives_an_empty_probe) {
  br::Map map = fixture_map();
  map.lightmaps.clear();
  const br::LightProbe probe = br::make_light_probe(map);
  CHECK(probe.tris.empty());
  float rgb[3];
  const float p[3] = {0, 0, 0};
  CHECK(!br::light_below(probe, map, p, rgb));
}

// Ground with no lightmap (46: a terrain) is lit by its corners' colours, blended where the point
// stands; a face its compiler left white, or one that light passes through, is no floor.
TEST(a_floor_lit_by_its_vertices_gives_their_light) {
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v46, &bytes, &error));
  CHECK(br::read_bsp(bytes, &map, &error));
  for (br::Surface& s : map.surfaces) s.lightmap = -1;
  map.vertex_rgba.assign(map.vertices.size() * 4, 255);
  const br::FixtureRoom room = br::sample_fixture().rooms[0];
  const float p[3] = {0.5f * float(room.min[0] + room.max[0]) + 8,
                      0.5f * float(room.min[1] + room.max[1]), float(room.min[2]) + 40};
  float rgb[3];
  CHECK(!br::light_below(br::make_light_probe(map), map, p, rgb));  // all white: never lit
  // Red grows with x over the room, green is the same everywhere, blue is none.
  const float from = float(room.min[0]), across = float(room.max[0] - room.min[0]);
  for (size_t v = 0; v < map.vertices.size(); ++v) {
    const float t = std::clamp((map.vertices[v].pos[0] - from) / across, 0.0f, 1.0f);
    map.vertex_rgba[v * 4] = uint8_t(std::lround(200 * t));
    map.vertex_rgba[v * 4 + 1] = 51;
    map.vertex_rgba[v * 4 + 2] = 0;
  }
  CHECK(br::light_below(br::make_light_probe(map), map, p, rgb));
  CHECK(std::fabs(rgb[0] - 200.0f / 255 * (p[0] - from) / across) < 0.01f);
  CHECK(std::fabs(rgb[1] - 0.2f) < 0.001f);
  CHECK(rgb[2] < 0.001f);
  for (br::Texture& t : map.textures) t.clear = true;
  CHECK(!br::light_below(br::make_light_probe(map), map, p, rgb));
}

TEST(a_faces_own_lightmap_is_read_where_it_is_asked) {
  const br::Map map = fixture_map();
  int lit = 0;
  for (const br::Surface& s : map.surfaces) {
    if (s.lightmap < 0 || s.count < 3) continue;
    // The middle of its first triangle, in its lightmap's coordinates.
    float uv[2] = {0, 0};
    for (uint32_t i = 0; i < 3; ++i)
      for (int k = 0; k < 2; ++k) uv[k] += map.vertices[map.indices[s.first + i]].lm[k] / 3;
    float rgb[3] = {-1, -1, -1};
    CHECK(br::lightmap_at(map, s.lightmap, uv, rgb));
    for (float c : rgb) CHECK(c >= 0 && c <= 1);
    lit += rgb[0] + rgb[1] + rgb[2] > 0 ? 1 : 0;
  }
  CHECK(lit > 0);
  const float uv[2] = {0.5f, 0.5f};
  float rgb[3];
  CHECK(!br::lightmap_at(map, -1, uv, rgb));
  CHECK(!br::lightmap_at(map, static_cast<int32_t>(map.lightmaps.size()), uv, rgb));
}

// The tree's read on a map of one node and one floor 32 units square, its texels its x and y, a
// 3 x 3 lightmap of luxels 0, 10, 20 ...: each point reads its own luxel, unblended; a point past
// the face's lightmap extents meets nothing; a sky face is passed over.
TEST(the_trees_read_takes_the_luxel_of_the_face_it_crosses) {
  br::Map map;
  const float corners[4][2] = {{0, 0}, {32, 0}, {32, 32}, {0, 32}};
  for (const auto& c : corners) {
    br::Vertex v;
    v.pos[0] = c[0], v.pos[1] = c[1], v.pos[2] = 0;
    v.st[0] = c[0], v.st[1] = c[1];
    for (int k = 0; k < 2; ++k) v.lm[k] = (c[k] / 16 + 0.5f) / 3;  // as the readers place it
    map.vertices.push_back(v);
  }
  map.indices = {0, 1, 2, 0, 2, 3};
  br::Surface floor;
  floor.count = 6;
  floor.lightmap = 0;
  floor.styles = 1;
  floor.style[0] = 0;
  map.surfaces.push_back(floor);
  map.lightmaps.push_back(br::Lightmap{3, 3, 0});
  for (uint8_t i = 0; i < 9; ++i)
    for (int c = 0; c < 3; ++c) map.light_rgb.push_back(uint8_t(i * 10 + c));
  br::Plane up;
  up.n[2] = 1;
  up.type = 2;
  map.planes.push_back(up);
  br::Node node;
  node.child[0] = node.child[1] = -1;
  map.nodes.push_back(node);
  map.node_surfaces.push_back({0, 1});
  map.models.push_back(br::Model{});

  float rgb[3];
  const float a[3] = {20, 5, 24};  // luxel (1, 0)
  CHECK(br::light_point(map, a, rgb));
  CHECK(std::abs(rgb[0] - 10 / 255.0f) < 1e-6f && std::abs(rgb[2] - 12 / 255.0f) < 1e-6f);
  const float b[3] = {31, 31, 100};  // luxel (1, 1): 31 texels is still the second
  CHECK(br::light_point(map, b, rgb));
  CHECK(std::abs(rgb[0] - 40 / 255.0f) < 1e-6f);
  const float past[3] = {40, 5, 24};  // past the extents (two luxels' 32 texels)
  CHECK(!br::light_point(map, past, rgb));
  CHECK(rgb[0] == 0 && rgb[1] == 0 && rgb[2] == 0);
  const float below[3] = {20, 5, -24};  // the line never crosses the floor
  CHECK(!br::light_point(map, below, rgb));
  map.surfaces[0].kind = br::SurfaceKind::sky;
  CHECK(!br::light_point(map, a, rgb));
}

// Both lit families keep each node's faces for the tree's read.
TEST(the_readers_keep_every_nodes_faces) {
  for (const br::Family family : {br::Family::v29, br::Family::v38}) {
    std::vector<uint8_t> bytes;
    std::string error;
    br::Map map;
    CHECK(br::write_bsp(br::sample_fixture(), family, &bytes, &error));
    CHECK(br::read_bsp(bytes, &map, &error));
    CHECK(!map.nodes.empty());
    CHECK(map.node_surfaces.size() == map.nodes.size());
  }
}
