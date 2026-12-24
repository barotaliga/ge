// A MAP'S WINDOWS, READ FOR REAL GLASS (engine/glass, engine/render/glass.hpp). A classic map keeps
// a window as faces with a small picture: a pane drawn see-through (often a breakable model of its
// own), or a window painted on a solid wall. Which pictures are windows is the game's to say, a
// table of names (`WindowRow`); `plan_windows` finds their faces, in the world and in every brush
// model, and hands them to the engine's plan where the map stands them:
//
// - EACH BRUSH MODEL IS PLANNED BY ITSELF, where its entity stands it, so a sheet belongs to one
//   model (`WindowPlan::sheet_model`): a pane that is shot out, or a glass door that slides away,
//   takes its own sheets with it and nothing is planned again.
// - `taken`: the faces the glass is drawn in place of. A painted window's wall is still drawn (the
//   glass lies over it), so it is not among them.
// - THE PICTURE is read once a texture, from the game's own pixels, never an enlarged copy.
// - THE TELEPORTERS' FACES (`portal_face`: a teleporter's liquid, a field a map's reader marked)
// come
//   along as standing water (glass::Face::portal), with or without a window in the map: the two
//   share the kept rooms and the mirror. A map stores a liquid's face twice, seen from without and
//   from within; the water has the outer one alone. A field drawn as an upright round mesh is
//   planned as a column of water (glass::add_column); any other curve or mesh stays the map's
//   (`WindowPlan::portals_left`).
//
// ge:summary A classic map's windows and teleporters planned as panes of glass and standing water
// ge:keywords brush window glass pane plan_windows window-row window_of painted-window breakable
// ge:keywords teleporter portal standing-water portal_face near_portal column
// ge:keywords func_explosive sheet_model per-game table
// ge:skill brush
// ge:test tests/brush_windows_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/pictures.hpp"
#include "glass/picture.hpp"
#include "glass/plan.hpp"

namespace ge::brush {

enum class Window : uint8_t {
  none,
  clear,    // glass seen through: its faces are drawn see-through by the map
  mirror,   // the same, whose picture is a room's reflection painted on it: common pale glass
  painted,  // a picture of a window on a solid wall
};

struct WindowRow {
  // The texture's name in lower case. With no '/', its last part alone, whatever folder it is in;
  // a '*' at the end: every name that begins so.
  std::string_view name;
  Window kind = Window::clear;
};

// What `rows` make of a face whose texture is `name` (any case): the first row that fits it, and
// only where the face is drawn as that kind is (`seen_through`: the map lets light through it).
Window window_of(std::span<const WindowRow> rows, std::string_view name, bool seen_through);

struct WindowPlan {
  glass::Plan plan;  // engine metres
  std::vector<glass::Picture> pictures;
  std::vector<uint32_t> sheet_model;  // a sheet's brush model, 0 the world
  // The clusters each sheet can be seen from inside of: `sheet_clusters[first[i] .. first[i + 1])`.
  std::vector<uint32_t> first_cluster;
  std::vector<int32_t> sheet_clusters;
  std::vector<uint8_t> taken;               // a surface of the map: 1 when its glass replaces it
  std::vector<std::array<double, 3>> home;  // a brush model: where the plan has it (its offset, m)
  uint32_t faces = 0;                       // of windows, painted ones too
  uint32_t portals = 0;                     // teleporters' faces planned as water
  uint32_t portals_left = 0;                // and those the map must go on drawing

  bool empty() const { return plan.sheets.empty(); }
  // Windows painted on walls alone: none that one sees through.
  bool all_painted() const {
    return std::ranges::all_of(plan.sheets, [](const glass::Sheet& s) {
      return s.kind == glass::Kind::painted || s.kind == glass::Kind::portal;
    });
  }
};

// Whether the map's texture is a teleporter's face.
inline bool portal_face(const Texture& t) { return t.portal || t.liquid == Liquid::teleport; }
// The teleporter's sheet nearest `at` (world m), none farther than `within`: the point of its face
// nearest, the way out of the water there, and how far off that is; sheet -1: none.
struct PortalNear {
  int sheet = -1;
  double at[3] = {0, 0, 0};
  double out[3] = {0, 0, 0};
  double off = 0;
  bool round = false;  // a column's: `at` may be all round it, the place asked for within it
};
PortalNear near_portal(const glass::Plan& plan, const double at[3], double within);

// `pictures` a texture of the map (the game's reader's), `palette` for the indexed ones.
WindowPlan plan_windows(const Map& map, std::span<const MapPicture> pictures,
                        std::span<const uint8_t> palette, std::span<const WindowRow> rows);

// Whether an eye in leaf `eye_leaf` may see sheet `sheet`, by the map's visibility.
bool window_may_show(const Map& map, const WindowPlan& plan, uint32_t sheet, uint32_t eye_leaf);

// What a room kept from `at` (map units) may show: `seen`, a byte a surface, as
// `potentially_visible` gives it. A stand inside a liquid sees out of it: the map's visibility
// ends at a teleporter's or a pool's own faces, which the kept rooms leave out, so what the open
// leaves around see is in it too.
void stand_sees(const Map& map, const float at[3], std::vector<uint8_t>* seen);

}  // namespace ge::brush
