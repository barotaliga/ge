// THE `map-overview` LAB'S DRAWING: the colours of each intent and level, and the overlay drawn
// over the plate (areas washed and hatched, pills, glows, trick arrows, found jumps, the starts),
// and the photo pass's places for each area. The lab's run and its command line are in
// gpu_map_overview_lab.cpp; the bodies are gpu_map_overview_draw.cpp.
//
// ge:summary Lab map-overview's overlay: intent colours, areas, pills, trick arrows, photo views
// ge:keywords lab map-overview overlay intent-colours hue wash hatch pill trick-arrow found-jump
// ge:keywords photo-views legend
// ge:skill map-design brush labs
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "brush/compile/plan.hpp"
#include "brush/map.hpp"
#include "core/libm/libm.hpp"
#include "overview/plate.hpp"
#include "shooter/bsp_world.hpp"
#include "shooterbots/jump_finder.hpp"
#include "shooters_edge/livemap/icons.hpp"
#include "ui/draw.hpp"
#include "ui/font.hpp"
#include "ui/raster.hpp"

namespace shooters_edge::labs::overview_lab {

namespace br = ge::brush;
namespace mc = ge::brush::mapc;
namespace ui = ge::ui;
namespace sb = ge::shooterbots;
namespace lm = ge::core::libm;
namespace sh = ge::shooter;
using ge::overview::Floors;
using ge::overview::Frame;
using ge::overview::kNone;
using shooters_edge::livemap::ItemKind;

// ---- colours ------------------------------------------------------------------------------

struct Hue {
  const char* intent;
  ui::Color c;
  const char* word;  // the legend's
};
inline constexpr Hue kHues[] = {
    {"camp", ui::hex(0xff5a5f), "one player holds it; few ways in"},
    {"hold", ui::hex(0x4f9dff), "a team's base, held together"},
    {"fight", ui::hex(0xffb340), "where the sides meet"},
    {"route", ui::hex(0x9fd3c7), "a way through, not a place to stay"},
    {"power", ui::hex(0xc77dff), "a power's spot: timed and fought for"},
    {"spawn", ui::hex(0x63e68a), "where players come in"},
    {"perch", ui::hex(0xf2e86d), "high ground that shoots down"},
};
ui::Color hue_of(const std::string& intent);
inline constexpr ui::Color kLevel[3] = {ui::hex(0x63e68a), ui::hex(0xffc24b), ui::hex(0xff5d5d)};
inline constexpr const char* kLevelWord[3] = {"anyone", "practised", "experts"};
const char* kind_tag(const std::string& k);

bool origin_of(const br::Entity& e, double o[3]);

// ---- the overlay --------------------------------------------------------------------------

// A rounded box with a border.
ui::Box ringed(ui::Rect r, float radius, ui::Color fill, float border, ui::Color edge);

ui::Color shade(ui::Color c, float k);

// Whether (x, y) is inside the polygon (even-odd).
bool inside(const std::vector<std::pair<double, double>>& p, double x, double y);

// An area's wash straight into the picture: its colour at `a`, a camp's diagonal hatch stronger.
void wash(ui::Image& img, const Frame& fr, const mc::PlanArea& area, ui::Color c, bool hatch);

// A pill with text: its width.
float pill(ui::DrawList& dl, float x, float y, const std::string& text, float size, ui::Color fill,
           ui::Color ink, const ui::Font& font);

void glow(ui::DrawList& dl, float x, float y, float r, ui::Color c, float strength);

struct Placed {
  float x, y;
  bool under = false;  // a higher floor over it: drawn dim
  const ItemKind* kind;
  const ui::Image* icon;
};

// The trick's curve: from, a bend to the left of the way, to.
std::vector<ui::Vec2> curve(ui::Vec2 a, ui::Vec2 b, int n = 28);

void arrow(ui::DrawList& dl, const mc::PlanTrick& tr, const Frame& fr, const ui::Font& bold);

// A jump the finder calculated: its arc from above as a dotted cyan line (violet when a ramp or a
// lift carries it past a standing jump's reach), a ring where the jump and the shot are, and how
// it is done on its badge.
inline constexpr ui::Color kFound = ui::hex(0x4fe3ff), kLifted = ui::hex(0xd18cff);
std::string found_tag(const sb::FoundJump& j);
void draw_found(ui::DrawList& dl, const sb::FoundJump& j, const Frame& fr, const ui::Font& bold);

void draw_spawn(ui::DrawList& dl, float x, float y, double angle_deg);

// ---- the photo pass's places --------------------------------------------------------------

struct View {
  std::string name;
  double at[3];
  double yaw, pitch;
};

// For an area: stand a quarter in from the side of its box farthest from the map's middle, at its
// floor, and look across it; for no intent, spots spread over the floors.
std::vector<View> photo_views(const mc::PlanIntent& intent, const Floors& f, const Frame& fr);

}  // namespace shooters_edge::labs::overview_lab
