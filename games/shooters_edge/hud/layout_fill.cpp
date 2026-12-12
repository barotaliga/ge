// The HUD's frame filled from the status and the art: the counts, the face, the flashes, the
// loadout and the stock, the mission packs' bars and the overlays (layout.hpp's `fill_hud`).
//
// ge:summary The HUD's fill: each element's cells from the status and the art, for the look shown
// ge:keywords hud layout fill_hud fill status face flash low-figures loadout stock inventory-bar
// ge:keywords frags overlays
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

}  // namespace shooters_edge::hud
