// Tests: the view through a 46 map's portal or mirror (kits/brush/app/material_portal.hpp). A
// vector across another is square to it and a turn about an axis goes counter-clockwise; a map's
// portal-sorted surfaces come out with their planes (a flat face's stored normal, a mesh's first
// triangle) and the material's range; a place stands at a surface within 64 units of its plane;
// a mirror carries the eye to the other side of the glass with its axes left-handed; a camera
// carries it behind the camera, rolled, spinning or swaying; a surface is on the frame only when
// it is in the picture, faces the eye and, for a camera, is within range; and a frame looks
// through the first surface that is seen and has a place.
//
// A teleporter's panel carries the eye to where it sends a player, turned about the map's up.
//
// ge:summary Test: the eye through a portal or mirror surface: planes, places, the carry, seen
// ge:keywords test brush material portal mirror portal_view portal_seen through place_at across
// ge:keywords turned_about clip-plane v46 tele_door tele_through r_teleports_view
// ge:skill brush testing
#include <cmath>
#include <string>
#include <vector>

#include "brush/app/draw_data.hpp"
#include "brush/app/material_portal.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/app/tele_view.hpp"
#include "brush/map.hpp"
#include "check.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;

bool near(float a, float b, float within = 1e-5f) { return std::fabs(a - b) <= within; }
bool near3(const float v[3], float x, float y, float z, float within = 1e-5f) {
  return near(v[0], x, within) && near(v[1], y, within) && near(v[2], z, within);
}

const char* kScript = R"(
textures/test/wall
{
	{
		map textures/test/wall.tga
		rgbGen identity
	}
}
textures/test/glass
{
	portal
	{
		map textures/test/wall.tga
		blendFunc GL_ONE GL_ONE_MINUS_SRC_ALPHA
		alphaGen portal 256
	}
}
textures/test/pane
{
	portal
	{
		map textures/test/wall.tga
		blendFunc GL_ONE GL_ONE_MINUS_SRC_ALPHA
	}
}
)";

bool any_picture(std::string_view, ge::assets::Image* out) {
  out->width = 4;
  out->height = 4;
  out->rgba.assign(size_t{4} * 4 * 4, 200);
  return true;
}

// One four-cornered face of `texture` appended to `m`: its corners `at`, every corner's normal
// `nrm`, the face's stored normal `stored` (zero on a mesh).
void add_face(br::Map* m, uint32_t texture, const float at[4][3], const float nrm[3],
              br::SurfaceKind kind, const float stored[3]) {
  br::Surface s;
  s.texture = texture;
  s.first = uint32_t(m->indices.size());
  s.kind = kind;
  for (int k = 0; k < 3; ++k) s.normal[k] = stored[k];
  const auto base = uint32_t(m->vertices.size());
  for (int i = 0; i < 4; ++i) {
    br::Vertex v;
    for (int k = 0; k < 3; ++k) v.pos[k] = at[i][k], v.nrm[k] = nrm[k];
    m->vertices.push_back(v);
    m->vertex_rgba.insert(m->vertex_rgba.end(), {255, 255, 255, 255});
  }
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m->indices.push_back(base + i);
  s.count = 6;
  m->surfaces.push_back(s);
}

// A small 46 map by hand: a wall, a flat pane of glass at x = 100 facing the origin (its normal
// stored), and a mesh portal at y = 300 facing the origin (its normal left to its triangles).
br::Map hand_map() {
  br::Map m;
  m.family = br::Family::v46;
  m.version = 46;
  for (const char* name : {"textures/test/wall", "textures/test/pane", "textures/test/glass"}) {
    br::Texture t;
    t.name = name;
    m.textures.push_back(t);
  }
  const float wall[4][3] = {{-64, -64, -64}, {64, -64, -64}, {64, 64, -64}, {-64, 64, -64}};
  const float pane[4][3] = {{100, -32, -32}, {100, 32, -32}, {100, 32, 32}, {100, -32, 32}};
  const float mesh[4][3] = {{32, 300, -32}, {-32, 300, -32}, {-32, 300, 32}, {32, 300, 32}};
  const float up[3] = {0, 0, 1}, back[3] = {-1, 0, 0}, none[3] = {0, 0, 0};
  add_face(&m, 0, wall, up, br::SurfaceKind::planar, up);
  add_face(&m, 1, pane, back, br::SurfaceKind::planar, back);
  add_face(&m, 2, mesh, none, br::SurfaceKind::mesh, none);
  br::Model world;
  world.surface_count = uint32_t(m.surfaces.size());
  for (int k = 0; k < 3; ++k) world.mins[k] = -64, world.maxs[k] = 300;
  m.models.push_back(world);
  return m;
}

ba::MaterialScene hand_scene() {
  const br::ScriptFile file{"scripts/test.shader", kScript};
  br::MaterialOptions options;
  options.merge_add = false;
  const br::MaterialBook book = br::read_materials({&file, 1}, {}, options);
  ba::MaterialScene scene;
  std::string why;
  CHECK(ba::build_material_scene(hand_map(), book, any_picture, {}, &scene, &why));
  return scene;
}

// Clip rows of an eye at `x` on the x axis looking along +x (`ahead` 1) or −x (−1): a right
// angle wide and tall, near 1, far 1000.
void rows_along_x(float x, float ahead, float rows[4][4]) {
  const float k = 1000.0f / 999.0f;
  const float made[4][4] = {{0, -ahead, 0, 0},
                            {0, 0, 1, 0},
                            {ahead * k, 0, 0, -ahead * x * k - k},
                            {ahead, 0, 0, -ahead * x}};
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) rows[r][c] = made[r][c];
  }
}

const ba::ScenePortal* portal_facing(const ba::MaterialScene& scene, int axis) {
  for (const ba::ScenePortal& portal : scene.portals) {
    if (std::fabs(portal.plane[axis]) > 0.5f) return &portal;
  }
  return nullptr;
}

TEST(a_vector_across_is_square_and_a_turn_goes_counter_clockwise) {
  const float leaning[3] = {0.6f, 0.0f, 0.8f};
  float side[3];
  ba::across(leaning, side);
  CHECK(near(side[0] * leaning[0] + side[1] * leaning[1] + side[2] * leaning[2], 0));
  CHECK(near(side[0] * side[0] + side[1] * side[1] + side[2] * side[2], 1));
  // The map axis it leans least along, dropped onto its plane: here +y itself.
  CHECK(near3(side, 0, 1, 0));
  const float up[3] = {0, 0, 1}, east[3] = {1, 0, 0};
  float turned[3];
  ba::turned_about(up, east, 90, turned);
  CHECK(near3(turned, 0, 1, 0));
  ba::turned_about(up, east, -90, turned);
  CHECK(near3(turned, 0, -1, 0));
  // What lies along the axis stays.
  ba::turned_about(up, leaning, 180, turned);
  CHECK(near3(turned, -0.6f, 0, 0.8f));
}

TEST(a_maps_portal_surfaces_come_out_with_their_planes) {
  const ba::MaterialScene scene = hand_scene();
  CHECK(scene.portals.size() == 2);
  const ba::ScenePortal* pane = portal_facing(scene, 0);
  const ba::ScenePortal* mesh = portal_facing(scene, 1);
  CHECK(pane != nullptr && mesh != nullptr);
  if (pane == nullptr || mesh == nullptr) return;
  // The flat face: its stored normal, through its corners. No range: its material names none.
  CHECK(near3(pane->plane, -1, 0, 0) && near(pane->plane[3], -100));
  CHECK(pane->count == 6 && pane->range == 0);
  // The mesh: the plane of its first triangle, facing the side that sees it wound clockwise.
  CHECK(near3(mesh->plane, 0, -1, 0) && near(mesh->plane[3], -300));
  CHECK(mesh->count == 6 && mesh->range == 256);
  // Each knows the material that draws it (its window is moved as that material's stages are).
  CHECK(pane->material < scene.materials.size() && mesh->material < scene.materials.size());
  CHECK(scene.materials[mesh->material].material.portal_range == 256);
  CHECK(scene.materials[pane->material].material.portal_range == 0);
  // Its indices are the scene's own.
  for (uint32_t i = 0; i < mesh->count; ++i) {
    CHECK(near(scene.vertices[scene.indices[mesh->first + i]].pos[1], 300));
  }
}

TEST(a_place_stands_at_a_surface_within_64_units_of_its_plane) {
  ba::ScenePortal portal;
  portal.plane[0] = -1, portal.plane[3] = -100;  // x = 100, facing −x
  std::vector<ba::PortalPlace> places(3);
  places[0].origin[0] = 180;   // 80 behind it
  places[1].origin[0] = 36.5;  // 63.5 before it
  places[2].origin[0] = 100;
  CHECK(ba::place_at(portal, places) == &places[1]);
  places[1].origin[0] = 35;
  CHECK(ba::place_at(portal, places) == &places[2]);
  CHECK(ba::place_at(portal, {places.data(), 1}) == nullptr);
  CHECK(ba::place_at(portal, {}) == nullptr);
  // Two surfaces in one plane (a mirror in each of two rooms): each takes the place nearest it.
  ba::ScenePortal other = portal;
  portal.middle[0] = other.middle[0] = 100;
  portal.middle[1] = -500, other.middle[1] = 900;
  std::vector<ba::PortalPlace> rooms(2);
  rooms[0].origin[0] = rooms[1].origin[0] = 104;
  rooms[0].origin[1] = 880, rooms[1].origin[1] = -520;
  CHECK(ba::place_at(portal, rooms) == &rooms[1] && ba::place_at(other, rooms) == &rooms[0]);
}

TEST(a_mirror_carries_the_eye_to_the_other_side_left_handed) {
  ba::ScenePortal glass;
  glass.plane[0] = -1, glass.plane[3] = -100;
  ba::PortalPlace place;  // a mirror
  place.origin[0] = 100;
  ba::SceneEye eye;  // looking along +x from 70, 3, 5; its left +y
  eye.at[0] = 70, eye.at[1] = 3, eye.at[2] = 5;
  const ba::PortalView view = ba::through(glass, place, eye, 0);
  CHECK(view.mirrored);
  CHECK(near3(view.eye.at, 130, 3, 5, 1e-4f));
  CHECK(near3(view.eye.ahead, -1, 0, 0));
  CHECK(near3(view.eye.left, 0, 1, 0));  // as before: the axes are left-handed now
  CHECK(near3(view.eye.up, 0, 0, 1));
  // Only what lies on the eye's side of the glass is drawn.
  CHECK(near3(view.keep, -1, 0, 0) && near(view.keep[3], -100));
  const float before[3] = {90, 0, 0}, behind[3] = {110, 0, 0};
  const auto kept = [&](const float p[3]) {
    return p[0] * view.keep[0] + p[1] * view.keep[1] + p[2] * view.keep[2] - view.keep[3] >= 0;
  };
  CHECK(kept(before) && !kept(behind));
}

TEST(a_camera_carries_the_eye_behind_it_rolled_spinning_or_swaying) {
  ba::ScenePortal surface;
  surface.plane[0] = 1;  // x = 0, facing +x
  ba::PortalPlace place;
  place.mirror = false;
  place.origin[0] = 40;  // stood before the surface: dropped onto its plane
  place.camera[0] = 100, place.camera[1] = 200, place.camera[2] = 50;
  place.look[0] = 0, place.look[1] = 1;  // the camera looks along +y
  ba::SceneEye eye;                      // 30 before the surface, looking at it
  eye.at[0] = 30;
  eye.ahead[0] = -1;
  eye.left[1] = -1;
  ba::PortalView view = ba::through(surface, place, eye, 0);
  CHECK(!view.mirrored);
  // As far behind the camera as the eye stands before the surface, looking the camera's way.
  CHECK(near3(view.eye.at, 100, 170, 50, 1e-4f));
  CHECK(near3(view.eye.ahead, 0, 1, 0));
  CHECK(near3(view.eye.left, -1, 0, 0));
  CHECK(near3(view.eye.up, 0, 0, 1));
  // Nothing behind the camera is drawn.
  CHECK(near3(view.keep, 0, 1, 0) && near(view.keep[3], 200));

  // A quarter turn of roll lays the picture on its side.
  place.roll = 90;
  view = ba::through(surface, place, eye, 0);
  CHECK(near3(view.eye.ahead, 0, 1, 0));
  CHECK(near3(view.eye.up, -1, 0, 0));
  // A spinning camera is there after two seconds at 45 degrees a second, whatever its roll.
  place.roll = 0;
  place.turn = ba::PortalTurn::spin;
  place.spin = 45;
  view = ba::through(surface, place, eye, 2);
  CHECK(near3(view.eye.up, -1, 0, 0, 1e-4f));
  // A swaying one swings 4 degrees either side of its roll: level at 0 seconds, most of the
  // way over a half second on.
  place.turn = ba::PortalTurn::sway;
  view = ba::through(surface, place, eye, 0);
  CHECK(near3(view.eye.up, 0, 0, 1));
  view = ba::through(surface, place, eye, 0.5f);
  const float swing = std::sin(1.5f) * 4.0f * 3.14159265f / 180.0f;
  CHECK(near3(view.eye.up, -std::sin(swing), 0, std::cos(swing), 1e-4f));
}

TEST(a_surface_is_on_the_frame_when_in_the_picture_facing_the_eye_and_in_range) {
  const ba::MaterialScene scene = hand_scene();
  const ba::ScenePortal* pane = portal_facing(scene, 0);
  CHECK(pane != nullptr);
  if (pane == nullptr) return;
  float rows[4][4];
  const float origin[3] = {0, 0, 0};
  rows_along_x(0, 1, rows);
  CHECK(ba::portal_seen(scene, *pane, origin, rows, true));
  // A camera's surface with no range is never near enough; with one, when the nearest first
  // corner of its triangles (here 109.6 units off) is within it.
  CHECK(!ba::portal_seen(scene, *pane, origin, rows, false));
  ba::ScenePortal ranged = *pane;
  ranged.range = 110;
  CHECK(ba::portal_seen(scene, ranged, origin, rows, false));
  ranged.range = 109;
  CHECK(!ba::portal_seen(scene, ranged, origin, rows, false));
  // Looking the other way it is off the picture.
  rows_along_x(0, -1, rows);
  CHECK(!ba::portal_seen(scene, *pane, origin, rows, true));
  // From behind it is in the picture but faces away.
  const float behind[3] = {200, 0, 0};
  rows_along_x(200, -1, rows);
  CHECK(!ba::portal_seen(scene, *pane, behind, rows, true));
  // A surface whose indices run past the scene's is never seen.
  ba::ScenePortal torn = *pane;
  torn.first = uint32_t(scene.indices.size()) - 3;
  rows_along_x(0, 1, rows);
  CHECK(!ba::portal_seen(scene, torn, origin, rows, true));
}

TEST(a_frame_looks_through_the_first_surface_seen_that_has_a_place) {
  const ba::MaterialScene scene = hand_scene();
  CHECK(scene.portals.size() == 2);
  if (scene.portals.size() != 2) return;
  float rows[4][4];
  rows_along_x(0, 1, rows);
  ba::SceneEye eye;
  ba::PortalView view;
  // Nothing stands anywhere: no view.
  CHECK(!ba::portal_view(scene, {}, eye, rows, 0, &view));
  // A mirror at the mesh, which this eye does not look at: still none.
  std::vector<ba::PortalPlace> places(1);
  places[0].origin[1] = 300;
  CHECK(!ba::portal_view(scene, places, eye, rows, 0, &view));
  // One at the pane ahead: that surface's view.
  ba::PortalPlace at_pane;
  at_pane.origin[0] = 100;
  places.push_back(at_pane);
  CHECK(ba::portal_view(scene, places, eye, rows, 0, &view));
  const auto pane = uint32_t(portal_facing(scene, 0) - scene.portals.data());
  CHECK(view.portal == pane && view.mirrored);
  CHECK(near3(view.eye.at, 200, 0, 0, 1e-4f));
  // A mirror's sight of the map is taken from the place standing at it, a camera's from the
  // camera: the eye carried through a mirror stands behind it.
  CHECK(near3(view.sight_from, 100, 0, 0, 1e-4f));
  ba::MaterialScene ranged = scene;
  ranged.portals[pane].range = 200;
  std::vector<ba::PortalPlace> filmed = places;
  filmed[1].mirror = false;
  filmed[1].camera[2] = 500;
  CHECK(ba::portal_view(ranged, filmed, eye, rows, 0, &view));
  CHECK(!view.mirrored && near3(view.sight_from, 0, 0, 500, 1e-4f));
  // A surface the eye's place cannot see is passed over, whatever the picture's edges say; so
  // is one numbered past the marks.
  const uint32_t surface = scene.portals[pane].surface;
  std::vector<uint8_t> seen(surface + 1, 1);
  CHECK(ba::portal_view(scene, places, eye, rows, 0, &view, seen));
  seen[surface] = 0;
  CHECK(!ba::portal_view(scene, places, eye, rows, 0, &view, seen));
  seen.assign(surface, 1);
  if (!seen.empty()) CHECK(!ba::portal_view(scene, places, eye, rows, 0, &view, seen));
}

// A teleporter's panel (r_teleports_view): the nearest facing the eye with a way through near it
// is looked through; the eye is carried round the map's up onto the arrival, a step toward the
// panel a step ahead there, up kept up; a round panel faces the eye wherever it stands.
TEST(a_teleporter_panel_carries_the_eye_to_its_arrival) {
  ba::Portal panel;  // engine metres: x, up, z; facing +x (the map's +x)
  panel.centre[0] = 100 * br::kUnitM;
  panel.centre[1] = 32 * br::kUnitM;
  panel.normal[0] = 1;
  panel.normal[2] = 0;
  panel.width = 64 * br::kUnitM;
  panel.height = 96 * br::kUnitM;
  ba::TeleWay way;
  for (int k = 0; k < 3; ++k) {
    way.lo[k] = k == 0 ? 96.0f : -32.0f;
    way.hi[k] = k == 0 ? 104.0f : 80.0f;
  }
  way.eye[0] = 1000;
  way.eye[1] = 500;
  way.eye[2] = 60;
  way.look[0] = 0;
  way.look[1] = 1;  // facing +y
  const std::vector<ba::Portal> panels = {panel};
  const std::vector<ba::TeleWay> ways = {way};
  ba::SceneEye eye;  // 200 units out, a little left of it and above, looking at it
  eye.at[0] = 300;
  eye.at[1] = 10;
  eye.at[2] = 48;
  eye.ahead[0] = -1;
  eye.left[0] = 0;
  eye.left[1] = -1;
  ba::TeleDoor door;
  CHECK(ba::tele_door(panels, ways, eye, 1600, 0.5f, nullptr, &door));
  CHECK(door.panel == 0 && door.way == 0);
  const ba::PortalView view = ba::tele_through(door, eye);
  // 200 units back from the arrival along its look, 10 to its side, 16 over it.
  CHECK(near3(view.eye.at, 1000 + 10, 500 - 200, 60 + 16, 1e-3f));
  CHECK(near3(view.eye.ahead, 0, 1, 0, 1e-5f));
  CHECK(near3(view.eye.up, 0, 0, 1, 1e-5f));
  CHECK(near3(view.keep, 0, 1, 0) && near(view.keep[3], 500));
  // Behind the panel, out of reach, or looking away: none.
  ba::SceneEye behind = eye;
  behind.at[0] = -100;
  behind.ahead[0] = 1;
  CHECK(!ba::tele_door(panels, ways, behind, 1600, 0.5f, nullptr, &door));
  CHECK(!ba::tele_door(panels, ways, eye, 100, 0.5f, nullptr, &door));
  ba::SceneEye away = eye;
  away.ahead[0] = 1;
  CHECK(!ba::tele_door(panels, ways, away, 1600, 0.5f, nullptr, &door));
  // No way through near it: none.
  std::vector<ba::TeleWay> far = ways;
  far[0].lo[0] = far[0].hi[0] = 5000;
  CHECK(!ba::tele_door(panels, far, eye, 1600, 0.5f, nullptr, &door));
  // A round panel faces the eye from behind too.
  std::vector<ba::Portal> round = panels;
  round[0].round = true;
  CHECK(ba::tele_door(round, ways, behind, 1600, 0.5f, nullptr, &door));
  CHECK(near(door.portal.plane[0], -1, 1e-2f));
}

}  // namespace

TEST(the_arrivals_plane_is_the_views_near_plane) {
  // A plain reversed-depth matrix looking down -z: x, y as they are, depth = 0.1 near, w = -z.
  float view_proj[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, -1, 0, 0, 0.1f, 0};
  float inverse[16] = {};
  // The plane z = -5 in the world (the eye at 0 0 2): kept where it lies farther than that.
  const float plane[4] = {0, 0, -1, -5};
  const float eye[3] = {0, 0, 2};
  ba::tele_oblique(plane, eye, view_proj, inverse);
  const auto clip = [&](float x, float y, float z, float out[4]) {
    const float p[4] = {x - eye[0], y - eye[1], z - eye[2], 1};
    for (int r = 0; r < 4; ++r) {
      out[r] = 0;
      for (int c = 0; c < 4; ++c) out[r] += view_proj[c * 4 + r] * p[c];
    }
  };
  float c[4];
  clip(0, 0, -3, c);  // before the plane: past the near side, clipped
  CHECK(c[2] > c[3]);
  clip(0.5f, 0, -8, c);  // past it: kept, nearer points deeper
  CHECK(c[2] <= c[3] && c[2] >= 0);
  const float near_depth = c[2] / c[3];
  clip(0.5f, 0, -12, c);
  CHECK(c[2] / c[3] < near_depth);
  // The inverse undoes it.
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) {
      float s = 0;
      for (int k = 0; k < 4; ++k) s += inverse[k * 4 + i] * view_proj[j * 4 + k];
      CHECK(std::abs(s - (i == j ? 1.0f : 0.0f)) < 1e-4f);
    }
}
