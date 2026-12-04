// Shooter's Edge's HUDs defined: the element table (every look's, each element tagged with the
// looks it belongs to), hud_style, and the frame's fill from the status and the art.
//
// ge:summary Shooter's Edge's HUDs defined: the table, hud_style and the fill
// ge:keywords hud layout table looks hud_style fill_hud classic modern compact status-bar
// ge:keywords inventory-bar face flash low-figures frags notify centre sizeup sizedown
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

namespace shooters_edge::hud {

namespace gh = ge::hud;
namespace ui = ge::ui;

namespace {

using gh::Anchor;
using gh::Kind;

constexpr std::array<std::string_view, kLooks> kLookNames = {"classic", "modern",   "compact",
                                                             "arena",   "tactical", "minimal"};
constexpr std::array<std::string_view, kAmmoKinds> kAmmoWords = {"SHELLS", "NAILS", "ROCKETS",
                                                                 "CELLS"};
constexpr std::string_view kFragsWord = "FRAGS";
// A feed's width past any screen's (reference px): the feed then spans its share of the safe area.
constexpr float kWholeWidth = 1e5f;
constexpr std::string_view kHealthWord = "HEALTH";
constexpr std::string_view kArmourWord = "ARMOR";
constexpr std::string_view kMeleeWord = "AXE";  // the weapon group's melee weapon (no picture)

constexpr uint8_t kClassic = 1, kModern = 2, kCompact = 4, kArena = 8, kTactical = 16,
                  kMinimal = 32, kAll = 63;

uint8_t bit(Look l) { return static_cast<uint8_t>(1 << static_cast<int>(l)); }

// The elements, in table order; `kIds` names each and its looks.
enum Id : uint8_t {
  crosshair,
  sbar,
  sbar_armour_icon,
  sbar_armour,
  sbar_face,
  sbar_health,
  sbar_ammo_icon,
  sbar_ammo,
  sbar_keys,
  sbar_team,
  sbar_team_frags,
  ibar,
  ibar_ammo,
  ibar_guns,
  ibar_items,
  ibar_runes,
  ibar_frags,
  sbar_column,
  sbar_column_left,
  health_icon,
  health,
  health_bar,
  armour_icon,
  armour,
  armour_bar,
  keys,
  ammo_icon,
  ammo,
  stock,
  guns,
  powers,
  ring_health,
  ring_armour,
  ring_health_value,
  ring_armour_value,
  ring_ammo,
  ring_keys,
  ring_powers,
  ring_guns,
  arena_face,
  arena_health,
  arena_armour,
  arena_armour_icon,
  arena_health_bar,
  arena_armour_bar,
  arena_keys,
  arena_ammo,
  arena_ammo_icon,
  arena_guns,
  arena_stock,
  arena_powers,
  tac_health,
  tac_health_bar,
  tac_armour_bar,
  tac_armour,
  tac_armour_icon,
  tac_keys,
  tac_ammo,
  tac_gun,
  tac_stock,
  tac_guns,
  tac_powers,
  min_health,
  min_armour,
  min_armour_icon,
  min_keys,
  min_ammo,
  min_powers,
  frags,
  notify,
  fragfeed,
  chat,
  centre,
  classic_centre,
  wgroup,
  team,
  teamscores,
  watching,
  kIdCount,
};

struct Row {
  gh::ElementSpec spec;
  uint8_t looks;
};

gh::StripShape strip(float cw, float ch, float gap = 0) {
  gh::StripShape s;
  s.cell_w = cw, s.cell_h = ch, s.gap = gap;
  return s;
}

// A loadout's or a stock's strip: each cell its picture's own size, in lines (`loadout_cells`),
// the lines aligned at `align` (0 start, 1 centre, 2 end), the gun in hand framed.
gh::StripShape lined(int align, float gap = 3) {
  gh::StripShape s = strip(0, 0, gap);
  s.line_gap = 4, s.align = align, s.text_size = 9;
  s.frame = ui::hex(0xffd36a);
  return s;
}

// The frag feed's and the team overlay's type, art px (a glyph sheet's cell).
constexpr float kOverlayType = 8;
// The art px a count cell takes: three figures of the strip's type.
constexpr float kCountW = 20;
// The see-through bar's column: a gun's slot and an ammunition's box (cut from the inventory bar),
// art px.
constexpr float kColumnGunW = 24, kColumnGunH = 16, kColumnBoxW = 42, kColumnBoxH = 11;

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
    c.strip.text_at = Anchor::top_right, c.strip.text_dx = -18;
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
       .y = 0.2,  // clear of the notify lines
       .show = false,
       .help = "the frag feed: killer, weapon and victim (hud_fragfeed_show 1 turns it on)"};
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
           "(hud_team_show 1 turns it on)"};
  e.unit = 2, e.snap = true, e.strip = strip(0, 0, 5);
  e.strip.line_gap = 2, e.strip.align = 2, e.strip.text_size = kOverlayType;
  put(team, e, kAll);
  // Whose eyes a watcher sees through and the match's score, two lines over the middle of the
  // status bar (client/hud_overlays.hpp fills them, only while watching). They stack on the
  // bottom anchor over whatever the look puts there, the score nearest the bar.
  e = {.id = "teamscores",
       .kind = Kind::strip,
       .anchor = Anchor::bottom,
       .y = -0.09,  // over the inventory bar too
       .help = "the teams' frags, or the leader's, while watching (hud_teamscores_show 0: off)"};
  e.unit = 2, e.snap = true, e.strip = strip(0, 0, 4);
  e.strip.text_size = kOverlayType, e.strip.align = 1;
  put(teamscores, e, kAll);
  e.id = "watching";
  e.help = "the watched player's name and frags, while watching (hud_watching_show 0: off)";
  put(watching, e, kAll);
  return t;
}

const std::vector<Row>& rows() {
  static const std::vector<Row> kRows = table();
  return kRows;
}

ui::Color low_or(bool low, ui::Color ok, const gh::Style& st) { return low ? st.bad : ok; }

ui::Color armour_colour(ArmourClass c) {
  switch (c) {
    case ArmourClass::light:
      return ui::hex(0x5ccf4a);
    case ArmourClass::medium:
      return ui::hex(0xf0c43a);
    case ArmourClass::heavy:
      return ui::hex(0xff5a40);
    case ArmourClass::none:
      break;
  }
  return ui::hex(0x9aa4ac);
}

// The portrait the status calls for (art.hpp).
const ui::Image* face_of(const Status& s, const HudArt& art) {
  const bool cloak = s.powered(Power::cloak), shield = s.powered(Power::shield);
  if (cloak && shield) return &art.face_cloak_shield;
  if (s.powered(Power::damage)) return &art.face_damage;
  if (cloak) return &art.face_cloak;
  if (shield) return &art.face_shield;
  const int band = s.health >= 100 ? kFaceBands - 1 : std::max(s.health, 0) / 20;
  const bool wince = s.t - s.hurt_at < 0.2;
  return &art.face[static_cast<size_t>(std::min(band, kFaceBands - 1))][wince ? 1 : 0];
}

gh::Cell cell_of(const ui::Image* image, bool show = true) {
  gh::Cell c;
  c.image = image;
  c.show = show;
  return c;
}

// The flash frame a pickup `since` seconds ago shows (ten a second, twice through), or -1 once
// the second is over.
int flash_frame(double since) {
  return since >= 0 && since < 1 ? static_cast<int>(since * 10) % kFlashFrames : -1;
}

// The seconds since gun `k` was picked up: the status's own time, else the rise of its bit in the
// items word (bit k for the guns in the HUD's order).
double picked_since(const Status& s, const Hud* hud, int k) {
  const double since = s.t - s.picked_at[static_cast<size_t>(k)];
  if (flash_frame(since) >= 0 || hud == nullptr) return since;
  return s.t - hud->rose_at[static_cast<size_t>(k)];
}

// A gun's picture on the classic row: lit in hand, flashing for a second after its pickup.
const ui::Image* gun_picture(const Status& s, const HudArt& art, int k, const Hud* hud = nullptr) {
  const auto i = static_cast<size_t>(k);
  if (const int frame = flash_frame(picked_since(s, hud, k)); frame >= 0)
    return &art.gun_flash[i][static_cast<size_t>(frame)];
  return static_cast<int>(s.weapon) == k + 1 ? &art.gun_lit[i] : &art.gun[i];
}

// A pack gun's picture: its flash frame, else lit in hand or plain.
const ui::Image* pack_gun(const GunPictures& g, bool lit, double since) {
  if (const int frame = flash_frame(since); frame >= 0) return &g.flash[static_cast<size_t>(frame)];
  return lit ? &g.lit : &g.plain;
}

bool has_bit(uint32_t word, int bit) { return (word >> bit & 1u) != 0; }

// THE MISSION PACKS' STATUS BAR (art.hpp's `pack`), off the items word as each pack's program
// fills it (status.hpp): what the pack changes on the classic bar.
struct PackBar {
  std::array<const ui::Image*, kGuns> gun{};  // each slot's picture
  std::array<bool, kGuns> gun_shown{};
  std::vector<gh::Cell> extra_guns;  // after the seven (Scourge of Armagon's laser and hammer)
  std::array<gh::Cell, 2> items;     // the item row's two cells after the powerups
  bool keys_on_bar = false;          // the keys stacked on the main bar
  const ui::Image* armour = nullptr;
  const ui::Image* ammo = nullptr;
  const ui::Image* inventory_bar = nullptr;
  uint8_t runes = 0;
};

// Scourge of Armagon: the laser cannon (bit 23) and Mjolnir (bit 7) after the beam gun, the
// proximity gun (bit 16) sharing the grenade launcher's slot, the wetsuit (bit 24) and empathy
// shields (bit 25) on the item row, the keys moved to the main bar, the runes from bits 28-31.
void armagon_bar(const Status& s, const HudArt& art, const Hud& hud, PackBar& b) {
  const uint32_t w = s.items;
  const auto since = [&](int bit) { return s.t - hud.rose_at[static_cast<size_t>(bit)]; };
  const auto gun = [&](ArmagonGun g, int bit) {
    return pack_gun(art.armagon_gun[static_cast<size_t>(g)], s.in_hand == 1u << bit, since(bit));
  };
  constexpr int kLaser = 23, kHammer = 7, kLauncher = 4, kProx = 16;
  b.extra_guns = {cell_of(gun(ArmagonGun::laser, kLaser), has_bit(w, kLaser)),
                  cell_of(gun(ArmagonGun::hammer, kHammer), has_bit(w, kHammer))};
  const bool launcher = has_bit(w, kLauncher), prox = has_bit(w, kProx);
  const bool launcher_on = s.in_hand == 1u << kLauncher || flash_frame(since(kLauncher)) >= 0;
  const bool prox_on = s.in_hand == 1u << kProx || flash_frame(since(kProx)) >= 0;
  if (launcher && prox)
    b.gun[kLauncher] =
        launcher_on ? gun(ArmagonGun::launcher_and_prox, kLauncher)
        : prox_on   ? gun(ArmagonGun::prox_and_launcher, kProx)
                    : &art.armagon_gun[static_cast<size_t>(ArmagonGun::prox_and_launcher)].plain;
  else if (prox)
    b.gun[kLauncher] = gun(ArmagonGun::prox, kProx);
  b.gun_shown[kLauncher] = launcher || prox;
  b.items = {cell_of(&art.armagon_item[0], has_bit(w, 24)),
             cell_of(&art.armagon_item[1], has_bit(w, 25))};
  b.keys_on_bar = true;
  b.runes = static_cast<uint8_t>(w >> 28 & 15u);
}

// Dissolution of Eternity: a pack gun in hand drawn over its base slot (no flash), the inventory
// bar by the family in hand, the armour (bits 23-25) and the ammunition icon off the moved bits,
// the power shield (bit 29) and anti-grav belt (bit 30) on the item row, no runes.
void eternity_bar(const Status& s, const HudArt& art, PackBar& b) {
  const uint32_t w = s.items;
  for (size_t k = 0; k < 5; ++k)
    if (s.in_hand == 4096u << k) {
      b.gun[k + 2] = &art.eternity_gun[k];
      b.gun_shown[k + 2] = true;
    }
  b.inventory_bar = &art.eternity_bar[s.in_hand >= 4096 ? 0 : 1];
  b.armour = has_bit(w, 25)   ? &art.armour[2]
             : has_bit(w, 24) ? &art.armour[1]
             : has_bit(w, 23) ? &art.armour[0]
                              : nullptr;
  // The first ammunition held: the base four, then lava nails, plasma, multi rockets (bits 26-28;
  // the pack's pictures for the last two are named crosswise).
  constexpr std::array<int, 7> kAmmoBits = {7, 8, 9, 10, 26, 27, 28};
  for (size_t k = 0; k < kAmmoBits.size() && b.ammo == nullptr; ++k)
    if (has_bit(w, kAmmoBits[k])) b.ammo = k < 4 ? &art.ammo[k] : &art.eternity_ammo[k - 4];
  b.items = {cell_of(&art.eternity_item[0], has_bit(w, 29)),
             cell_of(&art.eternity_item[1], has_bit(w, 30))};
}

// A palette colour by index (white with no palette).
ui::Color palette_colour(const HudArt& art, int index) {
  if (art.palette.size() != 768 || index < 0 || index > 255) return {1, 1, 1, 1};
  const size_t at = static_cast<size_t>(index) * 3;
  return {static_cast<float>(art.palette[at]) / 255.0f,
          static_cast<float>(art.palette[at + 1]) / 255.0f,
          static_cast<float>(art.palette[at + 2]) / 255.0f, 1};
}

std::string seconds(double s) { return std::to_string(static_cast<int>(s + 0.999)); }

// The guns by the ammunition they fire, two to a kind but the beam gun alone (its picture is the
// width of two): the 2-2-2-1 lines.
constexpr std::array<std::array<int, 2>, kAmmoKinds> kGunsOf = {{{0, 1}, {2, 3}, {4, 5}, {6, -1}}};

// A count cell: three figures' width, the count against the picture beside it (its right edge;
// a mirrored strip flips it to the left).
gh::Cell count_cell(int value, ui::Color ink, const gh::Style& st, bool low) {
  gh::Cell c;
  c.w = kCountW;
  c.h = 8;
  c.text = std::to_string(std::min(value, 999));
  c.text_color = low ? st.bad : ink;
  c.text_at = static_cast<int>(Anchor::right);
  return c;
}

// THE LOADOUT: the guns as a strip's cells, by `g` (layout.hpp's hud_guns): a row (or a column),
// two to a line by ammunition (pairs), or each line led by its ammunition's count and icon. The
// one in hand lit and framed (a new one flashing); one not owned dim, or an empty slot that keeps
// its place when `all_guns` is off. An ammunition with no gun of its own owned keeps its count
// only while `all_ammo` is on.
void loadout_cells(gh::Content& c, Grouping g, bool column, const Status& s, const HudArt& art,
                   bool all_guns, bool all_ammo, ui::Color ink, const gh::Style& st) {
  c.face = &art.count_face;
  c.cells.clear();
  auto gun = [&](int k, bool breaks) {
    const auto w = static_cast<Weapon>(k + 1);
    gh::Cell cell;
    cell.image = gun_picture(s, art, k);
    cell.framed = s.weapon == w;
    cell.alpha = s.has(w) ? 1.0f : 0.25f;
    cell.show = s.has(w) || all_guns;
    cell.breaks = breaks;
    c.cells.push_back(cell);
  };
  if (g == Grouping::row) {
    for (int k = 0; k < kGuns; ++k) gun(k, column && k > 0);
    return;
  }
  const Ammo held = ammo_of(s.weapon);
  for (size_t a = 0; a < kAmmoKinds; ++a) {
    bool first = true;
    if (g == Grouping::ammo) {
      const bool owned = s.has(static_cast<Weapon>(kGunsOf[a][0] + 1)) ||
                         (kGunsOf[a][1] >= 0 && s.has(static_cast<Weapon>(kGunsOf[a][1] + 1)));
      const bool shown = all_ammo || owned || static_cast<size_t>(held) == a;
      gh::Cell n = count_cell(s.ammo[a], ink, st, s.ammo[a] <= 10);
      n.show = shown;
      n.breaks = a > 0;
      c.cells.push_back(n);
      gh::Cell icon;
      icon.image = &art.ammo[a];
      icon.show = shown;
      icon.alpha = s.ammo[a] > 0 ? 1.0f : 0.35f;
      c.cells.push_back(icon);
      first = false;
    }
    for (const int k : kGunsOf[a]) {
      if (k < 0) continue;
      gun(k, first && a > 0);
      first = false;
    }
  }
}

// THE WEAPON GROUP (status.hpp's GroupShow): its weapons down a column, best first, the one asked
// for lit (framed while the group is open); one without a shot's ammunition faded. Folding, the
// others shrink and fade into the lit one; folded, the lit one alone, a gold `+` on its corner
// while its group holds another weapon carried. The melee weapon has no picture: its word.
void group_cells(gh::Content& c, const Status& s, const HudArt& art, ui::Color ink) {
  const GroupShow& g = s.group;
  c.on &= g.on && g.count > 0 && !s.dead;
  c.face = &art.count_face;
  c.cells.clear();
  if (!c.on) return;
  for (int i = 0; i < g.count; ++i) {
    const bool lit = i == g.lit;
    if (!lit && g.open <= 0) continue;
    const Weapon w = g.weapons[static_cast<size_t>(i)];
    gh::Cell cell;
    if (w == Weapon::melee) {
      cell.w = 24, cell.h = 16;
      cell.text = std::string(kMeleeWord);
      cell.text_at = static_cast<int>(Anchor::center);
      cell.text_color = ink;
    } else {
      const auto k = static_cast<size_t>(w) - 1;
      cell.image = lit ? &art.gun_lit[k] : &art.gun[k];
    }
    cell.alpha = g.ready[static_cast<size_t>(i)] ? 1.0f : 0.4f;
    if (!lit) {  // folding: shrinks to nothing and fades
      cell.h = 16 * g.open;
      cell.alpha *= g.open;
    }
    cell.framed = lit && g.open > 0 && g.count > 1;
    cell.plate = cell.plate_low = {0, 0, 0, 0.45f};  // a dark backing so it reads on any wall
    if (lit && g.more && g.open <= 0) {
      if (w == Weapon::melee) {
        cell.text += "+";
      } else {
        cell.text = "+";  // the second weapon's mark on the corner
        cell.text_color = ui::hex(0xffd36a);
      }
    }
    c.cells.push_back(cell);
  }
}

// THE STOCK: the four ammunition counts, each a count and its icon (the kind in hand framed): all
// four while `all_ammo` is on, else the kind in hand alone. In a `column` one to a line, else two
// (shells and nails over rockets and cells: narrow enough for an upright phone).
void stock_cells(gh::Content& c, bool column, const Status& s, const HudArt& art, bool all_ammo,
                 ui::Color ink, const gh::Style& st) {
  c.face = &art.count_face;
  c.cells.clear();
  const Ammo held = ammo_of(s.weapon);
  for (size_t a = 0; a < kAmmoKinds; ++a) {
    if (!all_ammo && static_cast<size_t>(held) != a) continue;
    gh::Cell n = count_cell(s.ammo[a], ink, st, s.ammo[a] <= 10);
    const size_t shown_before = c.cells.size() / 2;
    n.breaks = shown_before > 0 && (column || shown_before % 2 == 0);
    c.cells.push_back(n);
    gh::Cell icon;
    icon.image = &art.ammo[a];
    icon.framed = static_cast<size_t>(held) == a;
    icon.alpha = s.ammo[a] > 0 ? 1.0f : 0.35f;
    c.cells.push_back(icon);
  }
}

}  // namespace

Ammo ammo_of(Weapon w) {
  switch (w) {
    case Weapon::shotgun:
    case Weapon::double_shotgun:
      return Ammo::shells;
    case Weapon::nailgun:
    case Weapon::heavy_nailgun:
      return Ammo::nails;
    case Weapon::grenade_launcher:
    case Weapon::rocket_launcher:
      return Ammo::rockets;
    case Weapon::beam_gun:
      return Ammo::cells;
    case Weapon::melee:
      break;
  }
  return Ammo::none;
}

std::string_view look_name(Look l) { return kLookNames[static_cast<size_t>(l)]; }

namespace {
constexpr std::array<std::string_view, 3> kGroupingNames = {"ammo", "pairs", "row"};
}  // namespace

std::string_view grouping_name(Grouping g) { return kGroupingNames[static_cast<size_t>(g)]; }

Grouping grouping_from(std::string_view word, Grouping fallback) {
  for (size_t i = 0; i < kGroupingNames.size(); ++i)
    if (kGroupingNames[i] == word) return static_cast<Grouping>(i);
  return fallback;
}

Look look_from(std::string_view word) {
  for (size_t i = 0; i < kLookNames.size(); ++i)
    if (kLookNames[i] == word) return static_cast<Look>(i);
  return Look::classic;
}

gh::Style hud_style() {
  gh::Style st;
  const gh::Face face = gh::Face::bitmap(ge::charset::FontId::square);
  st.value_face = st.caption_face = st.big_face = face;
  st.caption = ui::hex(0xe9d9b8);
  st.shadow = ui::hex(0x0a0604, 0.9f);
  st.plate = ui::hex(0x140c08, 0.6f);
  st.track = ui::hex(0xffffff, 0.22f);
  st.good = ui::hex(0x8ee06a);
  st.bad = ui::hex(0xff4a38);
  st.accent = ui::hex(0xffd36a);
  return st;
}

gh::Style hud_style(const HudArt& art) {
  gh::Style st = hud_style();
  if (art.glyphs.empty()) return st;
  const gh::Face face = gh::Face::glyph_sheet(art.glyphs);
  st.value_face = st.caption_face = st.big_face = face;
  return st;
}

Hud make_hud() {
  Hud hud;
  for (const Row& r : rows()) hud.layout.add(r.spec);
  return hud;
}

void add_cvars(ge::console::Console& con, Hud& hud) {
  ge::hud::add_crosshair_cvars(con.cvars(), hud.crosshair);
  ge::hud::add_readout_cvars(con.cvars(), hud.readouts);
  ge::hud::add_draw_commands(con, hud.readouts.draws);  // draw, undraw
  hud.readouts.console = &con;
  // The rest is the shell's own HUD (client/cvar_layers.hpp's layers).
  ge::console::CvarLayer shell(con.cvars(), "shell");
  con.cvars().bind(
      {.name = "hud_style",
       .fallback = std::string(look_name(Look::classic)),
       .help = "The HUD's look.",
       .kind = ge::console::CvarKind::text,
       .values = "classic: the status bar (the default); modern: the corners; compact: an arch at "
                 "the bottom centre; arena: big figures bottom centre, guns and ammunition down "
                 "the right; tactical: shield over health bottom left, the loadout bottom right; "
                 "minimal: small figures",
       .related = "hud_scale hud_alpha viewsize"},
      &hud.look);
  con.cvars().bind(
      {.name = "viewsize",
       .fallback = "100",
       .help = "How much of the status bars is drawn.",
       .kind = ge::console::CvarKind::integer,
       .min = 100,
       .max = 120,
       .values = "100: every one (the default); 110: the classic look's status bar without its "
                 "inventory bar; 120: none, the crosshair and the messages staying",
       .related = "sizeup sizedown"},
      &hud.viewsize);
  // sizeup and sizedown: viewsize ten more or ten less, held in its own range (the default
  // configs bind them to = and -).
  for (const auto& [word, step] : {std::pair<const char*, int>{"sizeup", 10}, {"sizedown", -10}})
    con.add_command(
        word,
        std::string(word) + ": Makes the view " + (step > 0 ? "bigger" : "smaller") + " by 10.",
        [step](ge::console::Console& c, const ge::console::Args&) {
          if (const ge::console::Cvar* v = c.cvars().find("viewsize"))
            c.cvars().set("viewsize", std::to_string(static_cast<int>(v->number) + step),
                          ge::console::Source::local);
        });
  con.cvars().bind(
      {.name = "hud_sbar",
       .fallback = "1",
       .help = "How solid the classic look's status bar and inventory bar panels are.",
       .kind = ge::console::CvarKind::number,
       .min = 0,
       .max = 1,
       .values = "0: no panels, their pieces alone over the world, the guns in a column; between: "
                 "the panels that see-through over a full-height view (0.5: half); 1: the panels "
                 "whole, the view over them (the default)"},
      &hud.sbar);
  con.cvars().bind({.name = "hud_fragfeed_lines",
                    .fallback = "4",
                    .help = "How many lines the frag feed shows at most.",
                    .kind = ge::console::CvarKind::integer,
                    .min = 1,
                    .max = 16,
                    .values = "1: the newest line alone; 4: four lines, the oldest dropped first "
                              "(the default); 16: the most",
                    .related = "hud_fragfeed_show hud_fragfeed_time"},
                   &hud.fragfeed_lines);
  con.cvars().bind({.name = "hud_fragfeed_time",
                    .fallback = "4",
                    .help = "How long a line of the frag feed stays before it fades, in seconds.",
                    .kind = ge::console::CvarKind::number,
                    .min = 0.5,
                    .max = 60,
                    .values = "0.5: gone at once; 4: a line stays four seconds, then fades (the "
                              "default); 60: the longest",
                    .related = "hud_fragfeed_show hud_fragfeed_lines"},
                   &hud.fragfeed_time);
  con.cvars().bind({.name = "hud_team_self",
                    .fallback = "1",
                    .help = "Whether the team overlay has a row for you too.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: your teammates alone; 1: you too (the default)",
                    .related = "hud_team_show"},
                   &hud.team_self);
  con.cvars().bind({.name = "hud_names_short",
                    .fallback = "0",
                    .help = "Whether a clan's tag is cut from the front of its players' names on "
                            "the frag feed, the team overlay and the watching line.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: every name whole (the default); 1: the front players of a "
                              "team share, up to its last mark, is left out",
                    .related = "hud_names_prefixes hud_fragfeed_show hud_team_show"},
                   &hud.names_short);
  con.cvars().bind({.name = "hud_names_prefixes",
                    .fallback = "",
                    .help = "Tags cut from the front of any player's name on the frag feed, the "
                            "team overlay and the watching line, with spaces between them.",
                    .kind = ge::console::CvarKind::text,
                    .values = "TAGS: a name that starts with one is shown without it, as "
                              "\"[sa] koff.\"; empty: none (the default)",
                    .related = "hud_names_short"},
                   &hud.names_prefixes);
  con.cvars().bind(
      {.name = "hud_swap",
       .fallback = "0",
       .help = "The side the see-through classic bar's column of guns and ammunition stands on.",
       .kind = ge::console::CvarKind::boolean,
       .values = "0: the right edge (the default); 1: the left edge",
       .related = "hud_style"},
      &hud.swap);
  con.cvars().bind(
      {.name = "hud_vitals",
       .fallback = "left",
       .help =
           "The side of the screen health and armour stand on, in every look but the classic one.",
       .kind = ge::console::CvarKind::text,
       .values = "left: the left (the default); right: the right, the whole look mirrored",
       .related = "hud_style"},
      &hud.vitals);
  con.cvars().bind(
      {.name = "hud_guns",
       .fallback = "look",
       .help = "How the guns are laid out.",
       .kind = ge::console::CvarKind::text,
       .values = "ammo: two to a line by ammunition, each line led by its count; pairs: the same "
                 "lines, the counts apart; row: one row; look: each look's own (the default)"},
      &hud.guns);
  con.cvars().bind({.name = "hud_guns_all",
                    .fallback = "1",
                    .help = "Whether every gun is shown, those not owned dim.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: the guns owned alone; 1: every gun (the default)"},
                   &hud.guns_all);
  con.cvars().bind({.name = "hud_ammo_all",
                    .fallback = "1",
                    .help = "Whether all four ammunition counts are shown.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: the ammunition in hand alone; 1: all four (the default)"},
                   &hud.ammo_all);
  gh::add_hud_cvars(con, hud.layout);
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {{"sizeup", "sizedown viewsize"},
                                                              {"sizedown", "sizeup viewsize"}};
  for (const auto& [word, related] : kRelated) con.set_related(word, related);
}

namespace {

// The elements viewsize 120 and a free spectator keep: the crosshair and the words.
bool stays(size_t i) {
  return i == crosshair || i == notify || i == chat || i == centre || i == classic_centre ||
         i == fragfeed || i == team || i == watching || i == teamscores;
}

// The weapon words the classic games' death lines name, by the HUD's gun (status.hpp's order).
constexpr std::array<std::string_view, kGuns> kGunWords = {"sg", "ssg", "ng", "sng",
                                                           "gl", "rl",  "lg"};

// The column a strip's lines are aligned on, by the side of the screen its anchor is on.
int align_of(const gh::Element& e) {
  const std::optional<Anchor> a = gh::anchor_from(e.place.anchor);
  return a ? static_cast<int>(*a) % 3 : e.spec.strip.align;
}

// The frag feed's and the team overlay's cells (genres/shooter), in the art's plain type, each
// aligned on its anchor's side.
void overlay_cells(Hud& hud, gh::Content& feed, gh::Content& table, const HudArt& art, double t) {
  gh::Layout& L = hud.layout;
  hud.fragfeed.configure(static_cast<size_t>(std::max(hud.fragfeed_lines, 1)), hud.fragfeed_time);
  hud.fragfeed.expire(t);
  feed.cells.clear();
  feed.face = &art.plain_face;
  if (L[fragfeed].place.show && !hud.fragfeed.lines().empty()) {
    hud.frag_icons.clear();
    for (size_t k = 0; k < kGuns; ++k)
      if (!art.gun[k].empty()) hud.frag_icons.push_back({kGunWords[k], &art.gun[k]});
    ge::shooter::FragLook look;
    look.text_size = kOverlayType;
    look.icons = hud.frag_icons;
    look.shown = [](const void* ctx, std::string_view name) {
      return shown_name(*static_cast<const Hud*>(ctx), name);
    };
    look.ctx = &hud;
    ge::shooter::frag_cells(hud.fragfeed, t, art.plain_face, look, feed.cells);
    L[fragfeed].spec.strip.align = align_of(L[fragfeed]);
  }
  feed.on &= !feed.cells.empty();
  table.cells.clear();
  table.face = &art.plain_face;
  if (L[team].place.show && !hud.team_rows.empty()) {
    ge::shooter::TeamLook look;
    look.text_size = kOverlayType;
    ge::shooter::team_cells(hud.team_rows, art.plain_face, look, table.cells);
    L[team].spec.strip.align = align_of(L[team]);
  }
  table.on &= !table.cells.empty();
}

// One line of words as a strip's single cell, in the art's plain type; off when there are none.
void line_cell(gh::Content& c, const std::string& text, const HudArt& art) {
  c.cells.clear();
  c.face = &art.plain_face;
  c.on &= !text.empty();
  if (!c.on) return;
  gh::Cell& cell = c.cells.emplace_back();
  cell.w = gh::text_width(art.plain_face, kOverlayType, text), cell.h = kOverlayType;
  cell.text = text;
  cell.text_color = {1, 1, 1, 1};
  cell.text_at = static_cast<int>(Anchor::center);
}

}  // namespace

void fill_hud(Hud& hud, const Status& s, const HudArt& art) {
  const gh::Style st = hud_style();
  const Look look = look_from(hud.look);
  hud.layout.mirror = hud.vitals == "right";
  const uint8_t mine = bit(look);
  gh::Layout& L = hud.layout;
  for (size_t i = 0; i < L.size(); ++i) {
    gh::Content& c = L[i].content;
    c.on = (rows()[i].looks & mine) != 0;
    c.density = art.density;
    c.color = {1, 1, 1, 1};
    c.alt = false;
  }
  auto at = [&](Id id) -> gh::Content& { return L.content(id); };
  const bool shield = s.powered(Power::shield);
  const Ammo held = ammo_of(s.weapon);
  const int rounds = s.ammo_for(s.weapon);
  const bool low_health = s.health <= 25, low_armour = s.armour <= 25, low_ammo = rounds <= 10;
  // The items word's rises: each gun's pickup flash (status.hpp).
  if (s.items != 0 || hud.items_seen != 0) {
    const uint32_t rose = s.items & ~hud.items_seen;
    for (int b = 0; b < 32; ++b)
      if (has_bit(rose, b)) hud.rose_at[static_cast<size_t>(b)] = s.t;
    hud.items_seen = s.items;
  }
  PackBar pack;
  for (int k = 0; k < kGuns; ++k) {
    pack.gun[static_cast<size_t>(k)] = gun_picture(s, art, k, &hud);
    pack.gun_shown[static_cast<size_t>(k)] = s.has(static_cast<Weapon>(k + 1));
  }
  pack.runes = s.runes;
  const bool packed = s.items != 0 || s.in_hand != 0;
  if (packed && art.pack == Pack::armagon) armagon_bar(s, art, hud, pack);
  if (packed && art.pack == Pack::eternity) eternity_bar(s, art, pack);
  // The ammunition icon off the word's ammunition bits (7-10) as the program sets them, a pack's
  // own weapon in hand included.
  if (packed && art.pack != Pack::eternity)
    for (size_t k = 0; k < kAmmoKinds && pack.ammo == nullptr; ++k)
      if (has_bit(s.items, 7 + static_cast<int>(k))) pack.ammo = &art.ammo[k];
  const ui::Image* armour_pic = shield                   ? &art.armour_shield
                                : pack.armour != nullptr ? pack.armour
                                : s.armour_class == ArmourClass::none
                                    ? nullptr
                                    : &art.armour[static_cast<size_t>(s.armour_class) - 1];
  const ui::Image* ammo_pic = pack.ammo != nullptr ? pack.ammo
                              : held == Ammo::none ? nullptr
                                                   : &art.ammo[static_cast<size_t>(held)];
  const int shown_rounds = s.current_ammo >= 0 ? s.current_ammo : rounds;
  const std::string armour_figure = shield ? "666" : std::to_string(s.armour);
  const ui::Color count_ink = art.glyphs.empty() ? art.count_color : ui::Color{1, 1, 1, 1};

  fill_crosshair(at(crosshair), hud.crosshair, art, s.dead, s.health);

  // CLASSIC.
  at(sbar).image = &art.bar;
  at(sbar_armour_icon).image = armour_pic;
  at(sbar_armour).sheet = &art.sheet;
  at(sbar_armour).value = armour_figure;
  at(sbar_armour).alt = !shield && low_armour;
  at(sbar_face).image = face_of(s, art);
  {
    // Scourge of Armagon's keys on the bar; Dissolution of Eternity's team border over the
    // portrait in a team game (teamplay 4 to 6, the pack's capture modes).
    gh::Content& k = at(sbar_keys);
    k.cells = {cell_of(&art.key[0], s.key_silver), cell_of(&art.key[1], s.key_gold)};
    k.on &= pack.keys_on_bar;
    const bool team = art.pack == Pack::eternity && !art.team_border.empty() && s.multiplayer &&
                      s.teamplay >= 4 && s.teamplay <= 6;
    at(sbar_team).image = &art.team_border;
    at(sbar_team).on &= team;
    at(sbar_face).on &= !team;
    gh::Content& f = at(sbar_team_frags);
    f.on &= team;
    f.face = s.shirt == 0 ? &art.count_face : &art.plain_face;
    f.cells.assign(1, {});
    f.cells[0].plate = palette_colour(art, std::max(s.shirt, 0) * 16 + 8);
    f.cells[0].plate_low = palette_colour(art, std::max(s.pants, 0) * 16 + 8);
    f.cells[0].text = std::to_string(std::clamp(s.frags, -99, 999));
  }
  at(sbar_health).sheet = &art.sheet;
  at(sbar_health).value = std::to_string(s.health);
  at(sbar_health).alt = low_health;
  at(sbar_ammo_icon).image = ammo_pic;
  at(sbar_ammo).sheet = &art.sheet;
  at(sbar_ammo).value = std::to_string(shown_rounds);
  at(sbar_ammo).alt = shown_rounds <= 10;
  at(ibar).image = pack.inventory_bar != nullptr ? pack.inventory_bar : &art.inventory_bar;
  {
    gh::Content& c = at(ibar_ammo);
    c.face = &art.count_face;
    c.cells.assign(kAmmoKinds, {});
    for (size_t k = 0; k < kAmmoKinds; ++k) {
      c.cells[k].text = std::to_string(std::min(s.ammo[k], 999));
      c.cells[k].text_color = count_ink;
    }
  }
  {
    gh::Content& c = at(ibar_guns);
    c.cells.assign(kGuns, {});
    for (size_t k = 0; k < kGuns; ++k) c.cells[k] = cell_of(pack.gun[k], pack.gun_shown[k]);
    c.cells.insert(c.cells.end(), pack.extra_guns.begin(), pack.extra_guns.end());
  }
  {
    // The see-through bar's column, top to bottom: each gun's slot (owned or a gap), cut to 24
    // art px; each ammunition's box cut from the inventory bar with its count.
    gh::Content& c = at(sbar_column);
    c.face = &art.count_face;
    c.cells.clear();
    for (int k = 0; k < kGuns; ++k) {
      gh::Cell cell =
          cell_of(pack.gun[static_cast<size_t>(k)], pack.gun_shown[static_cast<size_t>(k)]);
      cell.w = kColumnGunW, cell.h = kColumnGunH;
      cell.part = {0, 0, kColumnGunW, kColumnGunH};
      c.cells.push_back(cell);
    }
    for (size_t k = 0; k < kAmmoKinds; ++k) {
      gh::Cell cell = cell_of(&art.inventory_bar);
      cell.w = kColumnBoxW, cell.h = kColumnBoxH;
      cell.part = {3 + 48 * static_cast<float>(k), 0, kColumnBoxW, kColumnBoxH};
      cell.text = std::to_string(std::min(s.ammo[k], 999));
      cell.text_color = count_ink;
      c.cells.push_back(cell);
    }
    at(sbar_column_left).face = c.face;
    at(sbar_column_left).cells = c.cells;
  }
  {
    gh::Content& c = at(ibar_items);
    c.cells.assign(2 + kPowers, {});
    c.cells[0] = cell_of(&art.key[0], s.key_silver && !pack.keys_on_bar);
    c.cells[1] = cell_of(&art.key[1], s.key_gold && !pack.keys_on_bar);
    for (int k = 0; k < kPowers; ++k)
      c.cells[2 + static_cast<size_t>(k)] =
          cell_of(&art.power[static_cast<size_t>(k)], s.powered(static_cast<Power>(k)));
    if (pack.items[0].image != nullptr)
      c.cells.insert(c.cells.end(), pack.items.begin(), pack.items.end());
  }
  {
    gh::Content& c = at(ibar_runes);
    c.cells.assign(4, {});
    for (int k = 0; k < 4; ++k)
      c.cells[static_cast<size_t>(k)] =
          cell_of(&art.rune[static_cast<size_t>(k)], (pack.runes >> k & 1) != 0);
  }
  {
    gh::Content& c = at(ibar_frags);
    c.face = &art.count_face;
    c.cells.clear();
    for (size_t k = 0; k < std::min<size_t>(s.board.size(), 4); ++k) {
      const FragRow& r = s.board[k];
      gh::Cell cell;
      cell.plate = r.top, cell.plate_low = r.bottom;
      cell.framed = r.me;
      cell.text = std::to_string(r.frags);
      cell.text_color = {1, 1, 1, 1};
      c.cells.push_back(cell);
    }
    c.on &= !c.cells.empty();
  }

  // MODERN.
  at(health_icon).image = art.health.empty() ? face_of(s, art) : &art.health;
  at(health).value = std::to_string(s.health);
  at(health).color = low_or(low_health, st.ink, st);
  at(health_bar).level = std::clamp(static_cast<float>(s.health) / 100.0f, 0.0f, 1.0f);
  at(health_bar).color = low_or(low_health, st.good, st);
  at(armour_icon).image = armour_pic != nullptr ? armour_pic : &art.armour[0];
  at(armour_icon).color = armour_pic != nullptr ? ui::Color{1, 1, 1, 1} : ui::Color{1, 1, 1, 0.35f};
  at(armour).value = armour_figure;
  at(armour).color = low_or(!shield && low_armour, st.ink, st);
  at(armour_bar).level = std::clamp(static_cast<float>(s.armour) / 200.0f, 0.0f, 1.0f);
  at(armour_bar).color = armour_colour(s.armour_class);
  auto key_cells = [&](gh::Content& c) {
    c.cells.clear();
    if (s.key_silver) c.cells.push_back(cell_of(&art.key[0]));
    if (s.key_gold) c.cells.push_back(cell_of(&art.key[1]));
    c.on &= !c.cells.empty();
  };
  key_cells(at(keys));
  at(ammo_icon).image = ammo_pic;
  at(ammo_icon).on &= ammo_pic != nullptr;
  at(ammo).value = std::to_string(rounds);
  at(ammo).caption = held == Ammo::none ? "" : std::string(kAmmoWords[static_cast<size_t>(held)]);
  at(ammo).color = low_or(low_ammo && held != Ammo::none, st.ink, st);
  at(ammo).on &= held != Ammo::none;
  // The loadouts and the stocks, by each look's grouping unless hud_guns names one.
  auto grouping = [&](Grouping own) { return grouping_from(hud.guns, own); };
  const bool all_guns = hud.guns_all != 0, all_ammo = hud.ammo_all != 0;
  auto loadout = [&](Id id, Grouping own, bool column) {
    loadout_cells(at(id), grouping(own), column, s, art, all_guns, all_ammo, count_ink, st);
  };
  // A stock shows unless its look's loadout already leads each line with the counts.
  auto stock_of = [&](Id id, Grouping own, bool column) {
    stock_cells(at(id), column, s, art, all_ammo, count_ink, st);
    at(id).on &= grouping(own) != Grouping::ammo && !at(id).cells.empty();
  };
  loadout(guns, Grouping::pairs, false);
  stock_of(stock, Grouping::pairs, false);
  auto power_cells = [&](gh::Content& c) {
    c.face = &art.count_face;
    c.cells.clear();
    for (int k = 0; k < kPowers; ++k) {
      const double left = s.power_s[static_cast<size_t>(k)];
      if (left <= 0) continue;
      gh::Cell cell = cell_of(&art.power[static_cast<size_t>(k)]);
      cell.text = seconds(left);
      cell.text_color = left < 5 ? st.bad : count_ink;
      // Its last five seconds blink.
      if (left < 5 && gh::blink(s.t, 2) == false) cell.alpha = 0.35f;
      c.cells.push_back(cell);
    }
    c.on &= !c.cells.empty();
  };
  power_cells(at(powers));

  // COMPACT.
  at(ring_health).level = std::clamp(static_cast<float>(s.health) / 100.0f, 0.0f, 2.0f);
  at(ring_health).color = low_or(low_health, st.good, st);
  at(ring_health).over = ui::hex(0x6ad0ff);
  at(ring_armour).level = std::clamp(static_cast<float>(s.armour) / 200.0f, 0.0f, 1.0f);
  at(ring_armour).color = armour_colour(s.armour_class);
  at(ring_health_value).value = std::to_string(s.health);
  at(ring_health_value).color = low_or(low_health, st.ink, st);
  at(ring_armour_value).value = armour_figure;
  at(ring_armour_value).color = armour_colour(s.armour_class);
  at(ring_ammo).value = held == Ammo::none ? "-" : std::to_string(rounds);
  at(ring_ammo).caption =
      held == Ammo::none ? "" : std::string(kAmmoWords[static_cast<size_t>(held)]);
  at(ring_ammo).color = low_or(low_ammo && held != Ammo::none, st.ink, st);
  key_cells(at(ring_keys));
  power_cells(at(ring_powers));
  loadout(ring_guns, Grouping::pairs, false);
  for (const Id id :
       {ring_health, ring_armour, ring_health_value, ring_armour_value, ring_ammo, ring_keys})
    at(id).on &= !s.dead;

  // hud_sbar 0: the classic look's pieces with neither bar's panel under them, the guns and the
  // ammunition counts out of the inventory row into a column up the right edge (hud_swap 1: the
  // left); hud_sbar 1: the row, no column.
  // Between, the panels at that opacity under the row.
  if (hud.sbar <= 0) {
    at(sbar).color = at(ibar).color = ui::Color{1, 1, 1, 0};
    at(ibar_guns).on = at(ibar_ammo).on = false;
    at(hud.swap != 0 ? sbar_column : sbar_column_left).on = false;
  } else {
    at(sbar).color = at(ibar).color =
        ui::Color{1, 1, 1, static_cast<float>(std::min(hud.sbar, 1.0))};
    at(sbar_column).on = at(sbar_column_left).on = false;
  }

  // ARENA.
  at(arena_face).image = face_of(s, art);
  at(arena_health).sheet = &art.sheet;
  at(arena_health).value = std::to_string(s.health);
  at(arena_health).alt = low_health;
  at(arena_armour).sheet = &art.sheet;
  at(arena_armour).value = armour_figure;
  at(arena_armour).alt = !shield && low_armour;
  at(arena_armour_icon).image = armour_pic != nullptr ? armour_pic : &art.armour[0];
  at(arena_armour_icon).color =
      armour_pic != nullptr ? ui::Color{1, 1, 1, 1} : ui::Color{1, 1, 1, 0.35f};
  at(arena_health_bar).level = at(health_bar).level;
  at(arena_health_bar).color = at(health_bar).color;
  at(arena_armour_bar).level = at(armour_bar).level;
  at(arena_armour_bar).color = at(armour_bar).color;
  key_cells(at(arena_keys));
  at(arena_ammo).sheet = &art.sheet;
  at(arena_ammo).value = std::to_string(rounds);
  at(arena_ammo).alt = low_ammo;
  at(arena_ammo).on &= held != Ammo::none && !s.dead;
  at(arena_ammo_icon).image = ammo_pic;
  at(arena_ammo_icon).on &= ammo_pic != nullptr && !s.dead;
  loadout(arena_guns, Grouping::ammo, true);
  stock_of(arena_stock, Grouping::ammo, true);
  power_cells(at(arena_powers));

  // TACTICAL.
  at(tac_health).value = std::to_string(s.health);
  at(tac_health).color = low_or(low_health, st.ink, st);
  at(tac_health_bar).level = at(health_bar).level;
  at(tac_health_bar).color = at(health_bar).color;
  at(tac_armour_bar).level = at(armour_bar).level;
  at(tac_armour_bar).color = at(armour_bar).color;
  at(tac_armour_icon).image = at(armour_icon).image;
  at(tac_armour_icon).color = at(armour_icon).color;
  at(tac_armour).value = armour_figure;
  at(tac_armour).color = !shield && low_armour ? st.bad : armour_colour(s.armour_class);
  key_cells(at(tac_keys));
  at(tac_ammo).value = held == Ammo::none ? "-" : std::to_string(rounds);
  at(tac_ammo).caption = at(ammo).caption;
  at(tac_ammo).color = at(ammo).color;
  at(tac_gun).image =
      s.weapon == Weapon::melee ? nullptr : &art.gun_lit[static_cast<size_t>(s.weapon) - 1];
  at(tac_gun).on &= s.weapon != Weapon::melee;
  stock_of(tac_stock, Grouping::pairs, false);
  loadout(tac_guns, Grouping::pairs, false);
  power_cells(at(tac_powers));

  // MINIMAL.
  at(min_health).value = std::to_string(s.health);
  at(min_health).caption = std::string(kHealthWord);
  at(min_health).color = low_or(low_health, st.ink, st);
  at(min_armour).value = armour_figure;
  at(min_armour).caption = std::string(kArmourWord);
  at(min_armour).color = !shield && low_armour ? st.bad
                         : s.armour_class == ArmourClass::none && !shield
                             ? ui::Color{1, 1, 1, 0.5f}
                             : armour_colour(s.armour_class);
  at(min_armour_icon).image = at(armour_icon).image;
  at(min_armour_icon).color = at(armour_icon).color;
  key_cells(at(min_keys));
  at(min_ammo).value = at(ammo).value;
  at(min_ammo).caption = at(ammo).caption;
  at(min_ammo).color = at(ammo).color;
  at(min_ammo).on &= held != Ammo::none;
  power_cells(at(min_powers));

  at(frags).value = std::to_string(s.frags);
  at(frags).caption = std::string(kFragsWord);
  hud.notify.expire(s.t);
  at(notify).feed = &hud.notify;
  at(notify).t = s.t;
  at(notify).on &= !hud.notify.lines().empty();
  if (hud.chat != nullptr) hud.chat->expire(s.t);  // the chat lines on screen (scr_chathud)
  at(chat).feed = hud.chat;
  at(chat).t = s.t;
  at(chat).on &= hud.chat != nullptr && !hud.chat->lines().empty();
  overlay_cells(hud, at(fragfeed), at(team), art, s.t);
  line_cell(at(watching), hud.watching, art);
  line_cell(at(teamscores), hud.teamscores, art);
  // viewsize: 110 drops the inventory bar (its pieces hang from it), 120 every status element.
  if (hud.viewsize >= 110)
    for (const Id id : {ibar, ibar_ammo, ibar_guns, ibar_items, ibar_runes, ibar_frags, sbar_column,
                        sbar_column_left})
      at(id).on = false;
  if (hud.viewsize >= 120)
    for (size_t i = 0; i < L.size(); ++i)
      if (!stays(i)) L[i].content.on = false;

  group_cells(at(wgroup), s, art, count_ink);

  at(centre).value = hud.centre;
  at(centre).on &= !hud.centre.empty() && s.t < hud.centre_until;
  // The classic look cuts each line at 40 characters, as the classic games do.
  std::string cut;
  for (size_t at_ = 0; at_ <= hud.centre.size();) {
    size_t end = hud.centre.find('\n', at_);
    if (end == std::string::npos) end = hud.centre.size();
    cut.append(hud.centre, at_, std::min<size_t>(end - at_, 40));
    if (end < hud.centre.size()) cut += '\n';
    at_ = end + 1;
  }
  at(classic_centre).value = cut;
  at(classic_centre).on &= !hud.centre.empty() && s.t < hud.centre_until;
  // A spectator flying free has no body of his own: none of a player's figures, only the
  // crosshair and the words (his strip is drawn in the bar's place, client/scores.hpp).
  if (s.free_spectator)
    for (size_t i = 0; i < L.size(); ++i)
      if (!stays(i)) L[i].content.on = false;
}

void keep_overlays_only(Hud& hud) {
  gh::Layout& L = hud.layout;
  for (size_t i = 0; i < L.size(); ++i)
    if (i != chat && i != fragfeed && i != team && i != watching && i != teamscores)
      L[i].content.on = false;
}

void set_roster(Hud& hud, std::span<const std::string> names, std::span<const std::string> teams,
                int me, bool teamplay) {
  for (size_t i = 0; i < hud.names.size(); ++i) {
    // Assigned only when changed: a name's string is not copied every frame.
    const std::string_view n = i < names.size() ? std::string_view(names[i]) : std::string_view();
    const std::string_view t = i < teams.size() ? std::string_view(teams[i]) : std::string_view();
    if (hud.names[i] != n) hud.names[i] = std::string(n);
    if (hud.teams[i] != t) hud.teams[i] = std::string(t);
  }
  hud.me = me;
  hud.teamplay = teamplay;
}

std::string_view shown_name(const Hud& hud, std::string_view name) {
  for (size_t i = 0; i < hud.names.size(); ++i)
    if (hud.names[i] == name) return hud.shown[i].empty() ? name : std::string_view(hud.shown[i]);
  return name;
}

bool told_frag(Hud& hud, std::string_view line, double t) {
  if (hud.obituaries.size() == 0) return false;
  std::optional<ge::shooter::Obituary> o = hud.obituaries.read(line, hud.names);
  if (!o) return false;
  hud.fragfeed.push(std::move(*o), ge::shooter::Roster{hud.names, hud.teams, hud.me, hud.teamplay},
                    t);
  return hud.layout[fragfeed].place.show;
}

bool team_overlay_on(const Hud& hud) { return hud.layout[team].place.show; }

gh::ElementPlace place_chat_px(Hud& hud, const gh::Frame& f, double x, double y, int scale) {
  gh::Element& e = hud.layout[chat];
  const gh::ElementPlace kept = e.place;
  const double px = std::max(scale, 1);
  const double sw = std::max(f.safe.w, 1.0f), sh = std::max(f.safe.h, 1.0f);
  e.place.parent.clear();
  e.place.x = (x * px - f.safe.x) / sw;
  if (y < 0) {  // the foot that far up from the screen's bottom
    e.place.anchor = std::string(gh::anchor_name(gh::Anchor::bottom_left));
    e.place.y = (f.height + y * px - (f.safe.y + f.safe.h)) / sh;
  } else {  // the top that far down from the screen's top
    e.place.anchor = std::string(gh::anchor_name(gh::Anchor::top_left));
    e.place.y = (y * px - f.safe.y) / sh;
  }
  e.place.attach = e.place.anchor;
  return kept;
}

void restore_chat(Hud& hud, const gh::ElementPlace& kept) { hud.layout[chat].place = kept; }

float status_lift(const Hud& hud, int height) {
  if (hud.sbar < 1 || height <= 0) return 0;  // a see-through bar covers nothing
  const gh::Layout& L = hud.layout;
  const gh::Element& bar = L[sbar];
  if (!bar.shown) return 0;
  float top = bar.drawn.y;
  if (L[ibar].shown) top = std::min(top, L[ibar].drawn.y);
  return std::clamp((static_cast<float>(height) - top) / static_cast<float>(height), 0.0f, 1.0f);
}

float status_bar_unit(const Hud& hud) {
  const gh::Element& bar = hud.layout[sbar];
  return hud.sbar > 0 && bar.shown ? bar.drawn_unit : 0;
}

double view_over_bars(Hud& hud, int height) {
  const float share = status_lift(hud, height);
  hud.layout.view_rise = share * static_cast<float>(height) * 0.5f;
  return share;
}

}  // namespace shooters_edge::hud
