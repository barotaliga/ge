// Classic remix's worn bar (q2_worn_bar.hpp).
//
// ge:summary Classic remix's worn bar: the classic status as Quake II's stats, its bar run
// ge:keywords remix worn-bar worn_stats run_worn_bar q2-hud
// ge:skill ui shooter
// ge:test tests/shooters_edge_remix_test.cpp
#include "shooters_edge/q2/client/q2_worn_bar.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "shooter/brush_contents.hpp"
#include "shooters_edge/client/classic_pictures.hpp"
#include "shooters_edge/client/timedemo.hpp"
#include "shooters_edge/profiles/thing_labels.hpp"
#include "shooters_edge/q2/defs/q2_bar_stats.hpp"
#include "shooters_edge/q2/defs/q2_move.hpp"
#include "shooters_edge/q2/server/q2_bar.hpp"
#include "shooters_edge/q2/server/q2_items.hpp"
#include "shooters_edge/q2/server/q2_native.hpp"
#include "shooters_edge/q2/server/q2_own_arms.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

// The pictures the stats name, by index (0 none), and the weapons' names a pickup shows.
constexpr std::string_view kImages[] = {"",
                                        "i_health",
                                        "a_shells",
                                        "a_bullets",
                                        "a_grenades",
                                        "a_rockets",
                                        "a_slugs",
                                        "i_jacketarmor",
                                        "i_combatarmor",
                                        "i_bodyarmor",
                                        "w_shotgun",
                                        "w_sshotgun",
                                        "w_machinegun",
                                        "w_chaingun",
                                        "w_glauncher",
                                        "w_rlauncher",
                                        "w_railgun",
                                        "p_quad",
                                        "p_invulnerability",
                                        "p_envirosuit",
                                        "w_blaster",
                                        "w_hyperblaster",
                                        "w_bfg",
                                        "a_cells"};
enum Image : uint8_t {
  kNone,
  kHealth,
  kShells,
  kBullets,
  kGrenades,
  kRockets,
  kSlugs,
  kJacket,
  kCombat,
  kBody,
  kGunFirst,  // the guns' icons, in hud::Weapon's order from the shotgun
  kQuad = kGunFirst + hud::kGuns,
  kInvulnerable,
  kSuit,
  kBlaster,
  kHyperblaster,
  kBfg,
  kCells,
  kPicked,  // the thing last picked up, by its own icon
};
constexpr std::string_view kGunNames[hud::kGuns] = {
    "Shotgun",          "Super Shotgun",   "Machinegun", "Chaingun",
    "Grenade Launcher", "Rocket Launcher", "Railgun"};
constexpr int kItemNames = 1056;  // the item name strings' first index
constexpr double kBlowS = 0.1;    // how long the blow just taken lights its field: a server frame
constexpr double kUnwatchedS = 1.0;  // a bar not drawn for longer starts over

// Quake II's nine by the numbers they have in Quake III Arena's rules (`hud::Status::lent`, none
// first): the ammunition's icon each shows.
constexpr int16_t kLentAmmo[] = {kNone,    kNone,    kBullets, kShells, kGrenades,
                                 kRockets, kBullets, kSlugs,   kCells,  kCells};

int16_t ammo_icon(hud::Weapon w) {
  switch (w) {
    case hud::Weapon::shotgun:
    case hud::Weapon::double_shotgun:
      return kShells;
    case hud::Weapon::nailgun:
    case hud::Weapon::heavy_nailgun:
      return kBullets;
    case hud::Weapon::grenade_launcher:
      return kGrenades;
    case hud::Weapon::rocket_launcher:
      return kRockets;
    case hud::Weapon::beam_gun:
      return kSlugs;
    case hud::Weapon::melee:
      break;
  }
  return kNone;
}

// The classic gun each of Quake II's weapons wears, in its weapon order (as kQ2AsQ1's
// view models): the blaster the shotgun, the shotguns the double, the machinegun and chaingun the
// nailguns, the launchers theirs, the hyperblaster, railgun and BFG the beam, the hand grenades
// the grenade launcher; The Reckoning's ion ripper the beam, its phalanx the rocket launcher, its
// trap the grenade launcher; Ground Zero's chainfist the shotgun (as the blaster), its ETF rifle
// the nailgun, its prox launcher and tesla the grenade launcher, its plasma beam and disruptor the
// beam. Quake's own eight, fired whole (q2/server/q2_quake_arms.hpp), are themselves; Quake III
// Arena's nine (q2_arena_arms.hpp) the gun of the role each plays.
constexpr hud::Weapon kWorn[server::kSqWeaponCount] = {hud::Weapon::shotgun,
                                                       hud::Weapon::double_shotgun,
                                                       hud::Weapon::double_shotgun,
                                                       hud::Weapon::nailgun,
                                                       hud::Weapon::heavy_nailgun,
                                                       hud::Weapon::grenade_launcher,
                                                       hud::Weapon::rocket_launcher,
                                                       hud::Weapon::beam_gun,
                                                       hud::Weapon::beam_gun,
                                                       hud::Weapon::beam_gun,
                                                       hud::Weapon::grenade_launcher,
                                                       hud::Weapon::beam_gun,
                                                       hud::Weapon::rocket_launcher,
                                                       hud::Weapon::grenade_launcher,
                                                       hud::Weapon::shotgun,
                                                       hud::Weapon::nailgun,
                                                       hud::Weapon::grenade_launcher,
                                                       hud::Weapon::beam_gun,
                                                       hud::Weapon::beam_gun,
                                                       hud::Weapon::grenade_launcher,
                                                       hud::Weapon::melee,
                                                       hud::Weapon::shotgun,
                                                       hud::Weapon::double_shotgun,
                                                       hud::Weapon::nailgun,
                                                       hud::Weapon::heavy_nailgun,
                                                       hud::Weapon::grenade_launcher,
                                                       hud::Weapon::rocket_launcher,
                                                       hud::Weapon::beam_gun,
                                                       hud::Weapon::melee,
                                                       hud::Weapon::nailgun,
                                                       hud::Weapon::double_shotgun,
                                                       hud::Weapon::grenade_launcher,
                                                       hud::Weapon::rocket_launcher,
                                                       hud::Weapon::beam_gun,
                                                       hud::Weapon::beam_gun,
                                                       hud::Weapon::heavy_nailgun,
                                                       hud::Weapon::beam_gun};

}  // namespace

hud::Status q2_joined_status(const DemoState& s, double t) {
  using server::SqAmmo;
  hud::Status h = demo_status(s, t);
  h.keyed.set = true;
  const auto item_number = [&s](std::string_view name) {
    for (size_t i = 1; i < s.item_names.size(); i++)
      if (s.item_names[i] == name) return static_cast<int>(i);
    return -1;
  };
  // The server's list numbered as the game's own is (its keys where they stand): then an item goes
  // by its number, since a server that wears another game's things names them that game's way.
  constexpr gc::Q2Pack kPacks[] = {gc::Q2Pack::base, gc::Q2Pack::reckoning, gc::Q2Pack::ground_zero,
                                   gc::Q2Pack::ctf};
  const gc::Q2Pack* own_list = nullptr;
  for (const gc::Q2Pack& pack : kPacks)
    if (s.item_names.size() == static_cast<size_t>(server::sq_numbers(pack)))
      if (const int key = server::sq_number_of("key_data_cd", pack);
          s.item_names[static_cast<size_t>(key)] == server::sq_numbered(key, pack).name)
        own_list = &pack;
  const auto number_of = [&](const char* classname, std::string_view name) {
    const int n = own_list != nullptr ? server::sq_number_of(classname, *own_list) : 0;
    return n > 0 ? n : item_number(name);
  };
  const auto count = [&s](int item) {
    return item >= 0 && static_cast<size_t>(item) < s.inventory.size()
               ? static_cast<int>(s.inventory[static_cast<size_t>(item)])
               : 0;
  };
  const auto ammo_item = [&number_of](SqAmmo a) {
    for (const server::SqItem& it : server::kSqItems)
      if (it.kind == server::SqKind::ammo && it.ammo == a)
        return number_of(it.classname, it.pickup);
    return -1;
  };
  const bool known = !s.inventory.empty();
  const int gun = s.stats[kStatWeapon];
  const int held_weapon = gun > 0 && static_cast<size_t>(gun) < s.models.size()
                              ? server::sq_weapon_of_model(s.models[size_t(gun)])
                              : -1;
  for (int k = 0; k < server::kSqWeaponCount; k++) {
    const server::SqWeaponRow& r = server::kSqWeapons[size_t(k)];
    if (r.arsenal != server::SqArsenal::own) continue;  // never on Quake II's keys
    if (k == held_weapon) h.keyed.in_hand = k + 1;
    const int have = r.ammo == SqAmmo::none || !known ? -1 : count(ammo_item(r.ammo));
    h.keyed.ammo[static_cast<size_t>(k) + 1] = have;
    if (known && r.item != nullptr && count(number_of(r.item, r.name)) <= 0) continue;
    if (!known && r.pack != gc::Q2Pack::base) continue;  // a pack's only when the server says
    h.keyed.carried |= 1u << (k + 1);
    if (have < 0 || have >= r.per_shot) h.keyed.ready |= 1u << (k + 1);
  }
  return h;
}

void worn_hud_reset(WornHud& h, const RemixFiles& remix) {
  h.bar.pictures.clear();
  h.art = {};
  if (remix.looks == nullptr) return;
  h.art = load_classic_pictures(remix.files, false).hud;
  h.art.finish();
}

hud::Status worn_status(const server::Q2Server& sq, double t) {
  using server::SqAmmo;
  hud::Status s;
  s.t = t;
  const server::Q2Player& p = sq.players[0];
  const server::SqBody& b = p.body;
  s.health = static_cast<int>(p.health);
  s.dead = !p.alive;
  s.armour = b.armour_count;
  s.armour_class = static_cast<hud::ArmourClass>(b.armour);  // jacket, combat, body: light up
  const auto ammo = [&b](SqAmmo a) { return b.ammo[static_cast<int>(a)]; };
  const int w = std::clamp(p.hand.weapon, 0, server::kSqWeaponCount - 1);
  const server::SqAmmo held = server::kSqWeapons[size_t(w)].ammo;
  s.ammo = {ammo(SqAmmo::shells), ammo(SqAmmo::bullets),
            ammo(held == SqAmmo::grenades ? SqAmmo::grenades : SqAmmo::rockets),
            ammo(held == SqAmmo::slugs ? SqAmmo::slugs : SqAmmo::cells)};
  for (int k = 0; k < server::kSqWeaponCount; k++)  // the melee weapon has no place on the bar
    if (server::sq_holds(b, k) && kWorn[k] != hud::Weapon::melee)
      s.owned = static_cast<uint8_t>(s.owned | (1u << (static_cast<int>(kWorn[k]) - 1)));
  s.weapon = kWorn[w];
  // The body (scripts' values): the move's velocity in eighths of a unit a second.
  const float vx = static_cast<float>(p.move.velocity[0]) * 0.125f,
              vy = static_cast<float>(p.move.velocity[1]) * 0.125f;
  s.speed = std::sqrt(vx * vx + vy * vy);
  s.in_air = !p.on_ground && p.alive;
  s.crouched = (p.move.flags & ge::classic::kSqDucked) != 0;
  s.water_level = p.water_level;
  s.liquid = p.water_level == 0                            ? 0
             : (p.water_type & ge::shooter::kSqLava) != 0  ? 3
             : (p.water_type & ge::shooter::kSqSlime) != 0 ? 2
             : (p.water_type & ge::shooter::kSqWater) != 0 ? 1
                                                           : 0;
  // Quake II's own weapon keys (key k + 1 asks for weapon k): the quick weapon and the groups;
  // with Quake's weapons fired whole, Quake's own eight keys (unset).
  const bool own = b.worn == server::SqArsenal::own;
  s.keyed.set = own;
  s.keyed.in_hand = w + 1;
  for (int k = 0; k < server::kSqArenaFirst && own; k++) {
    const server::SqWeaponRow& r = server::kSqWeapons[size_t(k)];
    const int have = r.ammo == SqAmmo::none ? -1 : ammo(r.ammo);
    s.keyed.ammo[static_cast<size_t>(k) + 1] = have;
    if (!server::sq_holds(b, k)) continue;
    s.keyed.carried |= 1u << (k + 1);
    if (have < 0 || have >= server::sq_own_cost(k, b.ours)) s.keyed.ready |= 1u << (k + 1);
  }
  if (b.worn != server::SqArsenal::own) {
    const int first = server::sq_arsenal_first(b.worn);
    s.lent.set = true;
    s.lent.in_hand = w >= first && w < first + server::sq_arsenal_size(b.worn) ? w - first + 1 : 0;
    for (int k = 0; k < server::sq_arsenal_size(b.worn); k++) {
      const server::SqAmmo rounds = server::kSqWeapons[size_t(first + k)].ammo;
      s.lent.ammo[size_t(k) + 1] = rounds == SqAmmo::none ? -1 : ammo(rounds);
      s.lent.held[size_t(k) + 1] = server::kSqWeapons[size_t(first + k)].view_model;
      if (server::sq_holds(b, first + k)) s.lent.carried |= 1u << (k + 1);
    }
  } else if (sq.lent != nullptr) {  // a lender's, in the places of the game's own
    s.lent.set = true;
    const int places = std::min(server::kSqArenaFirst, int(s.lent.held.size()) - 1);
    s.lent.in_hand = w < places ? w + 1 : 0;
    for (int k = 0; k < places; k++) {
      const server::SqWeaponRow& r = server::kSqWeapons[size_t(k)];
      const server::SqLentArm* arm = server::sq_lent_arm(sq.lent, k);
      s.lent.ammo[size_t(k) + 1] = r.ammo == SqAmmo::none ? -1 : ammo(r.ammo);
      s.lent.held[size_t(k) + 1] = arm != nullptr ? arm->row->held : std::string_view(r.view_model);
      if (server::sq_holds(b, k)) s.lent.carried |= 1u << (k + 1);
    }
  }
  const double now = sq.level_time;
  const auto left = [now](double until) { return until > now ? until - now : 0.0; };
  s.power_s[size_t(hud::Power::damage)] = left(p.quad_until);
  s.power_s[size_t(hud::Power::shield)] = left(p.invulnerable_until);
  s.power_s[size_t(hud::Power::suit)] = left(p.suit_until);
  s.frags = static_cast<int>(p.frags);
  return s;
}

namespace {

// The name and the picture of what he took last; none for a thing of another game's.
profiles::ThingLabel picked_label(const hud::Status& st) {
  const profiles::ThingLabel label = profiles::thing_label(st.picked_model, 0);
  return label.icon.starts_with("pics/") ? label : profiles::ThingLabel{};
}

}  // namespace

std::array<int16_t, hud::kLayoutStats> worn_stats(const hud::Status& st, bool match, int blow) {
  gc::Q2BarSight p;
  p.health_pic = kHealth;
  p.health = st.health;
  const auto lent = static_cast<size_t>(std::max(st.lent.in_hand, 0));
  const bool nine = st.lent.set && lent < std::size(kLentAmmo);
  p.ammo_pic = nine ? kLentAmmo[lent] : ammo_icon(st.weapon);
  if (p.ammo_pic != kNone) p.ammo = nine ? st.lent.ammo[lent] : st.ammo_for(st.weapon);
  if (st.armour_class != hud::ArmourClass::none) {
    p.armour_pic = kJacket + static_cast<int>(st.armour_class) - 1;
    p.armour = st.armour;
  }
  int latest = -1;
  for (int g = 0; g < hud::kGuns; g++)
    if (st.picked_at[size_t(g)] > 0 &&
        (latest < 0 || st.picked_at[size_t(g)] > st.picked_at[size_t(latest)]))
      latest = g;
  if (latest >= 0) {
    p.picked_pic = kGunFirst + latest;
    p.picked_name = kItemNames + latest;
    p.picked_ago = st.t - st.picked_at[size_t(latest)];
  }
  // Anything else he took, by its own name and icon.
  if (st.picked_at_s > 0 && st.t - st.picked_at_s < gc::kQ2PickupS &&
      !picked_label(st).name.empty()) {
    p.picked_pic = kPicked;
    p.picked_name = kItemNames + hud::kGuns;
    p.picked_ago = st.t - st.picked_at_s;
  }
  constexpr std::pair<hud::Power, int> kPowers[] = {
      {hud::Power::damage, kQuad}, {hud::Power::shield, kInvulnerable}, {hud::Power::suit, kSuit}};
  for (const auto& [power, icon] : kPowers)
    if (st.powered(power)) {
      p.timer_pic = icon;
      p.timer_left = st.power_s[size_t(power)];
      break;
    }
  if (match) p.frags = st.frags;
  p.blow = blow;
  return gc::q2_bar_stats(p);
}

int WornBlow::watch(const hud::Status& st) {
  if (st.t < t || st.t - t > kUnwatchedS) *this = {.health = st.health, .armour = st.armour};
  const bool alive_on = st.health <= health;  // no spawn between
  const int now = (hud::blow_took(health, st.health) > 0 ? gc::kQ2BlowHealth : 0) |
                  (alive_on && hud::blow_took(armour, st.armour) > 0 ? gc::kQ2BlowArmour : 0);
  if (now != 0) {
    bits = now;
    at = st.t;
  }
  health = st.health;
  armour = st.armour;
  t = st.t;
  return st.t - at < kBlowS ? bits : 0;
}

std::string_view worn_image(int index) {
  return index > 0 && index < static_cast<int>(std::size(kImages)) ? kImages[size_t(index)]
                                                                   : std::string_view();
}

void run_worn_bar(Q2Bar& bar, const hud::Status& st, bool match, int64_t frame, int width,
                  int height) {
  bar.ops.clear();
  static const std::string kProgram[2] = {server::sq_bar_program(false),
                                          server::sq_bar_program(true)};
  const std::array<int16_t, hud::kLayoutStats> stats = worn_stats(st, match, bar.blow.watch(st));
  const int scale = q2_bar_scale(bar, width, height);
  hud::LayoutInput in;
  in.program = kProgram[match ? 1 : 0];
  in.stats = std::span<const int16_t>(stats);
  in.width = width / scale;
  in.height = height / scale;
  in.frame = frame;
  in.self = 0;
  const profiles::ThingLabel picked = picked_label(st);
  in.ctx = &picked;
  in.string = [](const void* context, int index) -> std::string_view {
    const auto& taken = *static_cast<const profiles::ThingLabel*>(context);
    if (index == hud::kLayoutImages + kPicked) {
      std::string_view icon = taken.icon;
      icon.remove_prefix(std::min(icon.size(), std::string_view("pics/").size()));
      return icon.substr(0, icon.rfind('.'));
    }
    if (index == kItemNames + hud::kGuns) return taken.name;
    if (index >= hud::kLayoutImages && index < hud::kLayoutImages + 256)
      return worn_image(index - hud::kLayoutImages);
    if (index >= kItemNames && index < kItemNames + hud::kGuns)
      return kGunNames[index - kItemNames];
    return {};
  };
  hud::run_layout(in, bar.ops);
}

bool draw_worn_bar(ge::ui::DrawList& dl, Q2Bar& bar, const profiles::RemixArsenal* worn,
                   const hud::Status& st, bool match, int width, int height,
                   const ge::hud::CrosshairSettings* crosshair, std::string_view centre) {
  if (worn == nullptr || worn->items != "q2") return false;
  run_worn_bar(bar, st, match, static_cast<int64_t>(st.t * 10), width, height);
  // The game's own HUD is not drawn under this bar, so its crosshair and centre print are here.
  if (crosshair != nullptr) draw_q2_crosshair(dl, bar, *crosshair, width, height, st.health);
  add_q2_screen(bar, 0, centre, width, height);
  draw_q2_bar(dl, bar, q2_bar_scale(bar, width, height));
  return true;
}

const server::RulesWorld* q2_bar_world(const server::RulesRunner* rules, int64_t& frame) {
  frame = 0;
  if (rules == nullptr) return nullptr;
  if (const server::Q2Server* sq = server::q2_of(*rules)) {
    frame = sq->frame_number;
    return &sq->world;
  }
  if (const server::NativeQ2* ns = server::native_q2_of(*rules)) {
    frame = ns->frame_number;
    return &ns->world;
  }
  return nullptr;
}

bool draw_q2_bars(ge::ui::DrawList& dl, Q2Bar& own, Q2Bar& worn, const server::RulesRunner* rules,
                  const SearchPath& files, const RemixFiles& remix, const hud::Status& st,
                  bool match, const ge::hud::CrosshairSettings* crosshair, std::string_view centre,
                  double t, int width, int height) {
  int64_t frame = 0;
  const server::RulesWorld* world = q2_bar_world(rules, frame);
  // A hosted mod of Quake II's on this game's maps: its bar's pictures from its folder over the
  // Quake II's packs, or another game's things worn, whose pictures are in its own packs (the
  // remix's files for both); the game's own files otherwise.
  const bool hosted = rules != nullptr && server::native_q2_of(*rules) != nullptr;
  const bool both = (hosted || remix.arms != nullptr) && !remix.files.vfs.sources.empty();
  const SearchPath* bar_files = both ? &remix.files : &files;
  if (own.files != bar_files) {
    own.files = bar_files;
    own.pictures.clear();  // read again from the other packs
  }
  if (world == nullptr || remix.looks != nullptr)
    return draw_worn_bar(dl, worn, remix.worn, st, match, width, height, crosshair, centre);
  own.now = t;  // the inventory's cursor blinks by it
  run_q2_bar(own, *world, 0, frame, width, height);
  if (crosshair != nullptr) draw_q2_crosshair(dl, own, *crosshair, width, height, st.health);
  add_q2_screen(own, 0, centre, width, height);
  draw_q2_bar(dl, own, q2_bar_scale(own, width, height));
  draw_q2_hit_marker(dl, own, st.hits, width, height);  // cl_hit_markers, as on a server
  return true;
}

void bar_pictures(Q2Bar& bar, const ClassicPictures& pics) {
  bar.pictures.clear();
  bar.cache = pics.cache;
  bar.own_things = pics.own_things;
  bar.remix_crosshair = pics.crosshair;
  if (!pics.letters_swapped || pics.menu.glyphs.empty()) return;
  BarPicture& letters = bar.pictures["pics/conchars.pcx"];  // drawn before the pack's is read
  letters.image = pics.menu.glyphs;
  letters.k = static_cast<int>(pics.menu.density);
}

}  // namespace shooters_edge::client
