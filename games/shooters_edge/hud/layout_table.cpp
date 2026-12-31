// Shooter's Edge's HUD table: every element of every look, each tagged with the looks it belongs
// to, placed and sized (layout.hpp; the fill is layout_fill.cpp).
//
// ge:summary The HUD's element table: every look's elements, placed, sized and tagged with their
// ge:summary looks
// ge:keywords hud layout table looks elements classic modern compact arena tactical minimal
// ge:skill ui console
// ge:test tests/shooters_edge_hud_test.cpp
#include "shooters_edge/hud/layout.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "shooters_edge/hud/layout_internal.hpp"

namespace shooters_edge::hud {

namespace gh = ge::hud;
namespace ui = ge::ui;

using namespace detail::layout;

namespace {

using gh::Anchor;
using gh::Kind;

// A feed's width past any screen's (reference px): the feed then spans its share of the safe area.
constexpr float kWholeWidth = 1e5f;

constexpr uint8_t kClassic = 1, kModern = 2, kCompact = 4, kArena = 8, kTactical = 16,
                  kMinimal = 32, kAll = 63;

// the lines aligned at `align` (0 start, 1 centre, 2 end), the gun in hand framed.
gh::StripShape lined(int align, float gap = 3) {
  gh::StripShape s = strip(0, 0, gap);
  s.line_gap = 4, s.align = align, s.text_size = kCountType;
  s.frame = ui::hex(0xffd36a);
  return s;
}

// A big figure drawn in the set's own numbers when it has them (layout_fill.cpp's `figure`): `px`
// reference px a picture pixel, its scale undone, as many cells as it has digits.
void as_digits(gh::ElementSpec& e, float px) {
  e.unit = px / static_cast<float>(e.scale);
  e.digit_cells = 0;
}

std::vector<Row> table() {
  std::vector<Row> t(kIdCount);
  auto put = [&](Id id, gh::ElementSpec spec, uint8_t looks) { t[id] = {spec, looks}; };
  gh::ElementSpec e;

  e = {.id = "crosshair", .kind = Kind::picture, .anchor = Anchor::center, .help = "the crosshair"};
  e.unit = 1.5f;
  put(crosshair, e, kAll);

  // CLASSIC: the bar in art px, its pieces at their places on it.
  e = {.id = "sbar", .kind = Kind::picture, .anchor = Anchor::bottom, .help = "the status bar"};
  // Flush with the screen's bottom edge, nothing of the world under it; never swapped.
  e.unit = 3, e.snap = true, e.fit = 1, e.flush = true, e.fixed_side = true;
  put(sbar, e, kClassic);
  auto on_bar = [&](Id id, std::string_view name, Kind k, float x, std::string_view help,
                    std::string_view parent = "sbar") {
    gh::ElementSpec c{.id = name, .kind = k, .x = x, .help = help};
    c.unit = 3, c.snap = true, c.parent = parent, c.fixed_side = true;
    put(id, c, kClassic);
    return c;
  };
  on_bar(sbar_armour_icon, "sbar_armor_icon", Kind::picture, 0, "the bar's armour icon");
  on_bar(sbar_armour, "sbar_armor", Kind::digits, 24, "the bar's armour figure");
  on_bar(sbar_face, "sbar_face", Kind::picture, 112, "the bar's portrait");
  on_bar(sbar_health, "sbar_health", Kind::digits, 136, "the bar's health figure");
  on_bar(sbar_ammo_icon, "sbar_ammo_icon", Kind::picture, 224, "the bar's ammunition icon");
  on_bar(sbar_ammo, "sbar_ammo", Kind::digits, 248, "the bar's ammunition figure");
  {
    // Scourge of Armagon's keys, stacked on the bar left of the ammunition icon.
    gh::ElementSpec c = on_bar(sbar_keys, "sbar_keys", Kind::strip, 209, "the bar's keys");
    c.y = 3, c.strip = strip(16, 9);
    c.strip.vertical = true;
    put(sbar_keys, c, kClassic);
  }
  on_bar(sbar_team, "sbar_team", Kind::picture, 112, "the team border over the portrait");
  {
    gh::ElementSpec c = on_bar(sbar_team_frags, "sbar_team_frags", Kind::strip, 113,
                               "the team border's colours and frags", "sbar_team");
    c.x = 1, c.y = 3, c.strip = strip(22, 18);
    c.strip.plate_split = 0.5f, c.strip.text_at = Anchor::top_right;
    put(sbar_team_frags, c, kClassic);
  }
  {
    gh::ElementSpec c = on_bar(ibar, "ibar", Kind::picture, 0, "the inventory bar");
    c.attach = Anchor::bottom_left;
    put(ibar, c, kClassic);
  }
  {
    gh::ElementSpec c = on_bar(ibar_ammo, "ibar_ammo", Kind::strip, 0,
                               "the inventory bar's four ammunition counts", "ibar");
    c.strip = strip(48, 8);
    // The last digit ends 34 art px into its box, 4 before the ammunition's icon.
    c.strip.text_at = Anchor::top_right, c.strip.text_dx = -14;
    put(ibar_ammo, c, kClassic);
  }
  {
    gh::ElementSpec c =
        on_bar(ibar_guns, "ibar_guns", Kind::strip, 0, "the inventory bar's guns", "ibar");
    c.y = 8, c.strip = strip(0, 16);
    put(ibar_guns, c, kClassic);
  }
  {
    gh::ElementSpec c = on_bar(ibar_items, "ibar_items", Kind::strip, 192,
                               "the inventory bar's keys and powerups", "ibar");
    c.y = 8, c.strip = strip(16, 16);
    put(ibar_items, c, kClassic);
  }
  {
    gh::ElementSpec c =
        on_bar(ibar_runes, "ibar_runes", Kind::strip, 288, "the inventory bar's runes", "ibar");
    c.y = 8, c.strip = strip(8, 16);
    put(ibar_runes, c, kClassic);
  }
  {
    gh::ElementSpec c = on_bar(ibar_frags, "ibar_frags", Kind::strip, 194,
                               "the inventory bar's four best frag counts", "ibar");
    c.strip = strip(28, 8, 4);
    c.strip.text_at = Anchor::center, c.strip.plate_h = 7;
    c.strip.frame = ui::hex(0xffffff);
    put(ibar_frags, c, kClassic);
  }

  // The see-through bar's columns (hud_sbar 0): the guns owned and the four ammunition counts
  // stood over the inventory row at the bar's right end, or its left with hud_swap 1.
  for (const auto& [id, name, side] :
       {std::tuple{sbar_column, "sbar_column", Anchor::top_right},
        std::tuple{sbar_column_left, "sbar_column_left", Anchor::top_left}}) {
    gh::ElementSpec c =
        on_bar(id, name, Kind::strip, 0,
               "the see-through bar's column of guns and ammunition counts", "ibar");
    c.anchor = side;
    c.attach = side == Anchor::top_right ? Anchor::bottom_right : Anchor::bottom_left;
    c.strip = strip(0, 0);
    c.strip.vertical = true;
    c.strip.cross_align = side == Anchor::top_right ? 2 : 0;
    c.strip.text_at = Anchor::top_right, c.strip.text_dx = -11;
    put(id, c, kClassic);
  }

  // MODERN: the corners.
  e = {.id = "health_icon",
       .kind = Kind::picture,
       .anchor = Anchor::bottom_left,
       .help = "the health icon"};
  e.unit = 2;
  put(health_icon, e, kModern);
  auto beside = [](std::string_view name, Kind k, std::string_view parent, Anchor at, Anchor attach,
                   float x, float y, std::string_view help) {
    gh::ElementSpec c{.id = name, .kind = k, .anchor = at, .x = x, .y = y, .help = help};
    c.parent = parent, c.attach = attach;
    return c;
  };
  e = beside("health", Kind::big, "health_icon", Anchor::right, Anchor::left, 8, 0,
             "the health figure");
  e.scale = 0.62;
  as_digits(e, 2);
  put(health, e, kModern);
  e = beside("health_bar", Kind::bar, "health_icon", Anchor::top_left, Anchor::bottom_left, 0, -5,
             "the health bar");
  e.bar = {.w = 190, .h = 6};
  put(health_bar, e, kModern);
  e = {.id = "armor_icon",
       .kind = Kind::picture,
       .anchor = Anchor::bottom_left,
       .y = -0.03,
       .help = "the armour icon"};
  e.unit = 2;
  put(armour_icon, e, kModern);
  e = beside("armor", Kind::big, "armor_icon", Anchor::right, Anchor::left, 8, 0,
             "the armour figure");
  e.scale = 0.62;
  as_digits(e, 2);
  put(armour, e, kModern);
  e = beside("armor_bar", Kind::bar, "armor_icon", Anchor::top_left, Anchor::bottom_left, 0, -5,
             "the armour bar");
  e.bar = {.w = 190, .h = 6};
  put(armour_bar, e, kModern);
  e = beside("keys", Kind::strip, "armor_icon", Anchor::top_left, Anchor::bottom_left, 0, -16,
             "the keys");
  e.unit = 2, e.strip = strip(16, 16, 2);
  put(keys, e, kModern);
  e = {.id = "ammo_icon",
       .kind = Kind::picture,
       .anchor = Anchor::bottom_right,
       .help = "the ammunition icon"};
  e.unit = 2;
  put(ammo_icon, e, kModern);
  e = beside("ammo", Kind::big, "ammo_icon", Anchor::left, Anchor::right, -8, 0,
             "the ammunition figure");
  e.scale = 0.62;
  as_digits(e, 2);
  put(ammo, e, kModern);
  e = beside("stock", Kind::strip, "ammo_icon", Anchor::top_right, Anchor::bottom_right, 0, -6,
             "the four ammunition counts over the rounds");
  e.unit = 1.25f, e.strip = lined(2, 2);
  put(stock, e, kModern);
  // The guns in the corner over the ammunition (over the rounds when the stock is off).
  e = beside("guns", Kind::strip, "stock", Anchor::top_right, Anchor::bottom_right, 0, -6,
             "the guns over the ammunition");
  e.unit = 1.5f, e.strip = lined(2);
  put(guns, e, kModern);
  e = {.id = "powers", .kind = Kind::strip, .anchor = Anchor::right, .help = "the powerups"};
  e.unit = 2, e.strip = strip(16, 16, 4);
  e.strip.vertical = true, e.strip.text_at = Anchor::right, e.strip.text_dx = -19;
  put(powers, e, kModern);

  // COMPACT: an arch at the bottom centre: health's arc rising from the left and armour's from
  // the right, their figures inside it either side of the weapon in hand, the rounds by the right
  // foot of the arch, the keys and powerups either side of its top.
  e = {.id = "ring_health",
       .kind = Kind::ring,
       .anchor = Anchor::bottom,
       .help = "the health arc, the arch's left half"};
  e.ring = {.radius = 110, .width = 6, .from_deg = 242, .to_deg = 354};
  put(ring_health, e, kCompact);
  e = beside("ring_armor", Kind::ring, "ring_health", Anchor::center, Anchor::center, 0, 0,
             "the armour arc, the arch's right half");
  e.ring = {.radius = 110, .width = 6, .from_deg = 6, .to_deg = 118, .reverse = true};
  put(ring_armour, e, kCompact);
  // The figures hang from the armour's arc, which hangs from health's: the arch is one piece.
  e = beside("ring_health_value", Kind::readout, "ring_armor", Anchor::center, Anchor::bottom_right,
             -44, -4, "the health figure inside the arch, left");
  e.scale = 0.75;
  put(ring_health_value, e, kCompact);
  e = beside("ring_armor_value", Kind::readout, "ring_armor", Anchor::center, Anchor::bottom_left,
             44, -4, "the armour figure inside the arch, right");
  e.scale = 0.75;
  put(ring_armour_value, e, kCompact);
  e = beside("ring_ammo", Kind::readout, "ring_armor", Anchor::bottom_right, Anchor::bottom_left, 6,
             0, "the rounds by the arch's right foot");
  e.scale = 0.75;
  put(ring_ammo, e, kCompact);
  e = beside("ring_keys", Kind::strip, "ring_armor", Anchor::top, Anchor::bottom_right, -4, -2,
             "the keys over the arch, left of its top");
  e.unit = 1.5f, e.strip = strip(16, 16, 2);
  put(ring_keys, e, kCompact);
  e = beside("ring_powers", Kind::strip, "ring_armor", Anchor::top, Anchor::bottom_left, 4, -2,
             "the powerups over the arch, right of its top");
  e.unit = 1.5f, e.strip = strip(16, 16, 12);
  e.strip.text_at = Anchor::right, e.strip.text_dx = 9;
  put(ring_powers, e, kCompact);
  e = {.id = "ring_guns",
       .kind = Kind::strip,
       .anchor = Anchor::right,
       .help = "the guns, small, on the right edge"};
  e.unit = 1.5f, e.fit = 0.4f, e.strip = lined(2);
  put(ring_guns, e, kCompact);

  // ARENA: the competitive look. Health and armour big either side of the portrait at the bottom
  // centre, each with a thin bar over it; the rounds under the crosshair; the guns and the four
  // ammunition counts down the right edge; the powerups' seconds over the top.
  e = {.id = "arena_face",
       .kind = Kind::picture,
       .anchor = Anchor::bottom,
       .help = "the arena look's portrait"};
  e.unit = 2.5f;
  put(arena_face, e, kArena);
  auto by_face = [&](Id id, std::string_view name, Kind k, std::string_view parent, Anchor at,
                     Anchor attach, float x, float y, float unit, std::string_view help) {
    gh::ElementSpec c = beside(name, k, parent, at, attach, x, y, help);
    c.unit = unit;
    put(id, c, kArena);
    return c;
  };
  // Each figure as wide as its digits (no empty cells), so it hugs the portrait.
  e = by_face(arena_health, "arena_health", Kind::digits, "arena_face", Anchor::left, Anchor::right,
              -4, 0, 2.5f, "the arena look's health figure");
  e.digit_cells = 0;
  put(arena_health, e, kArena);
  e = by_face(arena_armour, "arena_armor", Kind::digits, "arena_face", Anchor::right, Anchor::left,
              4, 0, 2.5f, "the arena look's armour figure");
  e.digit_cells = 0;
  put(arena_armour, e, kArena);
  by_face(arena_armour_icon, "arena_armor_icon", Kind::picture, "arena_armor", Anchor::right,
          Anchor::left, 3, 0, 2.5f, "the arena look's armour icon");
  // The bars start at the portrait's side and run outwards, clear of the keys over it.
  e = by_face(arena_health_bar, "arena_health_bar", Kind::bar, "arena_health", Anchor::top_right,
              Anchor::bottom_right, 0, -3, 1, "the arena look's health bar");
  e.bar = {.w = 170, .h = 6};
  put(arena_health_bar, e, kArena);
  e = by_face(arena_armour_bar, "arena_armor_bar", Kind::bar, "arena_armor", Anchor::top_left,
              Anchor::bottom_left, 0, -3, 1, "the arena look's armour bar");
  e.bar = {.w = 170, .h = 6};
  put(arena_armour_bar, e, kArena);
  e = by_face(arena_keys, "arena_keys", Kind::strip, "arena_face", Anchor::top, Anchor::bottom, 0,
              -4, 2, "the arena look's keys over the portrait");
  e.strip = strip(16, 16, 2);
  put(arena_keys, e, kArena);
  e = by_face(arena_ammo, "arena_ammo", Kind::digits, "crosshair", Anchor::bottom, Anchor::top, 0,
              14, 1, "the arena look's rounds under the crosshair");
  e.alpha = 0.85, e.digit_cells = 0;
  put(arena_ammo, e, kArena);
  e = by_face(arena_ammo_icon, "arena_ammo_icon", Kind::picture, "arena_ammo", Anchor::left,
              Anchor::right, -3, 0, 1, "the arena look's ammunition icon by its rounds");
  put(arena_ammo_icon, e, kArena);
  e = {.id = "arena_guns",
       .kind = Kind::strip,
       .anchor = Anchor::right,
       .help = "the arena look's guns down the right edge"};
  e.unit = 1.5f, e.strip = lined(2);
  put(arena_guns, e, kArena);
  e = by_face(arena_stock, "arena_stock", Kind::strip, "arena_guns", Anchor::bottom_right,
              Anchor::top_right, 0, 8, 1.25f, "the arena look's four ammunition counts");
  e.strip = lined(2, 2);
  put(arena_stock, e, kArena);
  e = {.id = "arena_powers",
       .kind = Kind::strip,
       .anchor = Anchor::top,
       .help = "the arena look's powerups and their seconds"};
  e.unit = 2, e.strip = strip(16, 16, 22);
  e.strip.text_at = Anchor::right, e.strip.text_dx = 20, e.strip.text_size = 9;
  put(arena_powers, e, kArena);

  // TACTICAL: the hero-shooter look. Armour as a segmented shield bar over the health bar,
  // bottom left, health's figure beside them; the rounds big bottom right with the gun in hand
  // beside them, the four ammunition kinds over them and the guns as slots over those; the
  // powerups bottom centre.
  e = {.id = "tac_health",
       .kind = Kind::big,
       .anchor = Anchor::bottom_left,
       .help = "the tactical look's health figure"};
  e.scale = 0.7;
  put(tac_health, e, kTactical);
  auto tac = [&](Id id, gh::ElementSpec c) {
    put(id, c, kTactical);
    return c;
  };
  e = beside("tac_health_bar", Kind::bar, "tac_health", Anchor::bottom_right, Anchor::bottom_left,
             14, -12, "the tactical look's health bar");
  e.bar = {.ticks = 4, .w = 260, .h = 12};
  tac(tac_health_bar, e);
  e = beside("tac_armor_bar", Kind::bar, "tac_health_bar", Anchor::top_left, Anchor::bottom_left, 0,
             -5, "the tactical look's armour as a shield over the health bar");
  e.bar = {.ticks = 4, .w = 260, .h = 7};
  tac(tac_armour_bar, e);
  e = beside("tac_armor_icon", Kind::picture, "tac_armor_bar", Anchor::top_left,
             Anchor::bottom_left, 0, -6, "the tactical look's armour icon");
  e.unit = 1.25f;
  tac(tac_armour_icon, e);
  e = beside("tac_armor", Kind::readout, "tac_armor_bar", Anchor::top_left, Anchor::bottom_left, 38,
             -4, "the tactical look's armour figure");
  e.scale = 0.8;
  tac(tac_armour, e);
  e = beside("tac_keys", Kind::strip, "tac_armor_bar", Anchor::top_right, Anchor::bottom_right, 0,
             -6, "the tactical look's keys");
  e.unit = 1.5f, e.strip = strip(16, 16, 3);
  tac(tac_keys, e);
  e = {.id = "tac_ammo",
       .kind = Kind::big,
       .anchor = Anchor::bottom_right,
       .help = "the tactical look's rounds"};
  e.scale = 0.85;
  tac(tac_ammo, e);
  e = beside("tac_gun", Kind::picture, "tac_ammo", Anchor::left, Anchor::right, -14, 0,
             "the tactical look's gun in hand");
  e.unit = 3;
  tac(tac_gun, e);
  e = beside("tac_stock", Kind::strip, "tac_ammo", Anchor::top_right, Anchor::bottom_right, 0, -6,
             "the tactical look's four ammunition kinds");
  e.unit = 1.25f, e.strip = lined(2, 2);
  tac(tac_stock, e);
  e = beside("tac_guns", Kind::strip, "tac_stock", Anchor::top_right, Anchor::bottom_right, 0, -6,
             "the tactical look's guns as slots");
  e.unit = 1.75f, e.strip = lined(2);
  tac(tac_guns, e);
  e = {.id = "tac_powers",
       .kind = Kind::strip,
       .anchor = Anchor::bottom,
       .help = "the tactical look's powerups and their seconds"};
  e.unit = 2, e.strip = strip(16, 16, 14);
  e.strip.text_at = Anchor::bottom_right, e.strip.text_dy = 8, e.strip.text_size = 8;
  tac(tac_powers, e);

  // MINIMAL: figures only, small and a little faded, in the two bottom corners; the keys and the
  // powerups only while held. No guns, no portrait, no frags (the scoreboard has them).
  e = {.id = "min_health",
       .kind = Kind::readout,
       .anchor = Anchor::bottom_left,
       .alpha = 0.9,
       .help = "the minimal look's health"};
  e.scale = 0.9;
  put(min_health, e, kMinimal);
  e = beside("min_armor", Kind::readout, "min_health", Anchor::right, Anchor::left, 22, 0,
             "the minimal look's armour");
  put(min_armour, e, kMinimal);
  e = beside("min_armor_icon", Kind::picture, "min_armor", Anchor::right, Anchor::left, 4, 0,
             "the minimal look's armour type");
  e.unit = 1.25f, e.scale = 1 / 0.9;
  put(min_armour_icon, e, kMinimal);
  e = beside("min_keys", Kind::strip, "min_health", Anchor::top_left, Anchor::bottom_left, 0, -8,
             "the minimal look's keys");
  // A child takes its parent's scale: undo the figure's 0.9 so the icons are the keys' own size.
  e.unit = 2, e.scale = 1 / 0.9, e.strip = strip(16, 16, 3);
  put(min_keys, e, kMinimal);
  e = {.id = "min_ammo",
       .kind = Kind::readout,
       .anchor = Anchor::bottom_right,
       .alpha = 0.9,
       .help = "the minimal look's rounds"};
  e.scale = 0.9;
  put(min_ammo, e, kMinimal);
  e = beside("min_powers", Kind::strip, "min_ammo", Anchor::top_right, Anchor::bottom_right, 0, -8,
             "the minimal look's powerups and their seconds");
  e.unit = 2, e.scale = 1 / 0.9, e.strip = strip(16, 16, 22);
  e.strip.text_at = Anchor::right, e.strip.text_dx = -20, e.strip.text_size = 9;
  put(min_powers, e, kMinimal);

  e = {.id = "frags", .kind = Kind::readout, .anchor = Anchor::top_right, .help = "the frags"};
  put(frags, e, kModern | kCompact | kArena | kTactical);
  e = {.id = "notify",
       .kind = Kind::feed,
       .anchor = Anchor::top_left,
       .help = "the pickups and frags feed"};
  // The whole safe area's width, as the classic games print their notify lines across the
  // screen: a pickup or a server's line wraps only at the screen's edge (or its own newline).
  e.feed_size = 18, e.feed_w = kWholeWidth, e.feed_share = 1;
  put(notify, e, kAll);
  // The frag feed (genres/shooter/frag_feed.hpp), under the notify lines; off until asked for.
  e = {.id = "fragfeed",
       .kind = Kind::strip,
       .anchor = Anchor::top_left,
       .y = 0.2,  // clear of the notify lines, and kept under all of them (`under`)
       .show = false,
       .help = "the frag feed: killer, weapon and victim (hud_element fragfeed show 1 turns it on)",
       .under = "notify"};
  e.unit = 2, e.snap = true, e.strip = strip(0, 0, 4);
  e.strip.line_gap = 2, e.strip.text_size = kOverlayType;
  put(fragfeed, e, kAll);
  e = {.id = "chat",
       .kind = Kind::feed,
       .anchor = Anchor::bottom_left,  // the newest line lowest
       .y = -0.4,
       .help = "the last chat lines (scr_chathud)"};
  e.feed_size = 16, e.feed_w = 520, e.feed_share = 0.4f;
  put(chat, e, kAll);
  e = {.id = "center",
       .kind = Kind::banner,
       .anchor = Anchor::top,
       .y = 0.12,
       .scale = 0.5,
       .help = "the centre message"};
  // Half the banners' size and no plate: a level's words over the view, the world seen round them.
  e.banner_plate = false;
  e.under_corners = true;
  put(centre, e, kAll & ~kClassic);
  // The classic look's: 35% down the screen, as the classic games print it (the same size, no
  // plate).
  e.id = "classic_center";
  e.y = 0.35;
  put(classic_centre, e, kClassic);
  // The weapon group a number key opens (cl_weapongroups 1): a column on the right edge over the
  // corner's figures, best first, folding down into the weapon in hand.
  e = {.id = "wgroup",
       .kind = Kind::strip,
       .anchor = Anchor::bottom_right,
       .y = -0.3,
       .help = "the weapon group a number key opens (cl_weapongroups 1)"};
  e.unit = 3.5f, e.strip = lined(2, 3);
  e.strip.vertical = true, e.strip.text_at = Anchor::top_right, e.strip.text_dx = 2;
  e.strip.text_dy = -3;
  put(wgroup, e, kAll);
  // The team overlay (genres/shooter/team_overlay.hpp), a little up from the corner so it clears
  // a status bar as wide as the screen; off until asked for.
  e = {.id = "team",
       .kind = Kind::strip,
       .anchor = Anchor::bottom_right,
       .y = -0.13,
       .show = false,
       .help =
           "the team overlay: each teammate's place, health, armour, weapons and rounds "
           "(hud_element team show 1 turns it on)"};
  e.unit = 2, e.snap = true, e.strip = strip(0, 0, 5);
  e.strip.line_gap = 2, e.strip.align = 2, e.strip.text_size = kOverlayType;
  put(team, e, kAll);
  // Whose eyes a watcher sees through and the match's score, two lines over the middle of the
  // status bar (client/hud/hud_overlays.hpp fills them, only while watching). They stack on the
  // bottom anchor over whatever the look puts there, the score nearest the bar.
  e = {
      .id = "teamscores",
      .kind = Kind::strip,
      .anchor = Anchor::bottom,
      .y = -0.09,  // over the inventory bar too
      .help =
          "the teams' frags, or the leader's, while watching (hud_element teamscores show 0: off)"};
  e.unit = 2, e.snap = true, e.strip = strip(0, 0, 4);
  e.strip.text_size = kOverlayType, e.strip.align = 1;
  put(teamscores, e, kAll);
  e.id = "watching";
  e.help = "the watched player's name and frags, while watching (hud_element watching show 0: off)";
  put(watching, e, kAll);
  // The place the viewer stands in (client/hud/hud_overlays.hpp writes it), small and centred under
  // the crosshair's middle third; off until asked for.
  e = {.id = "place",
       .kind = Kind::strip,
       .anchor = Anchor::bottom,
       .y = -0.2,  // clear of a watcher's two lines
       .show = false,
       .help = "the place you stand in, by the map's names (hud_element place show 1 turns it on)"};
  e.unit = 2, e.snap = true, e.strip = strip(0, 0, 4);
  e.strip.text_size = kOverlayType, e.strip.align = 1;
  put(place, e, kAll);
  return t;
}

}  // namespace

namespace detail::layout {

const std::vector<Row>& rows() {
  static const std::vector<Row> kRows = table();
  return kRows;
}

}  // namespace detail::layout

}  // namespace shooters_edge::hud
