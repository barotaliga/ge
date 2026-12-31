// Quake III Arena's HUD over another game's rules (q3_worn_bar.hpp).
//
// ge:summary The rules' player as a Quake III Arena state, its moments found, its HUD's input made
// ge:keywords q3 remix worn-bar q3_worn_step q3_worn_of q3_worn_input q3_worn_keys
// ge:skill ui shooter classic
// ge:test tests/shooters_edge_q3_worn_bar_test.cpp
#include "shooters_edge/games/q3/client/q3_worn_bar.hpp"

#include <algorithm>
#include <cmath>

#include "shooters_edge/games/q3/client/q3_lent_names.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

Q3Worn q3_worn_of(const hud::Status& st, const profiles::RemixArsenal* worn) {
  Q3Worn w;
  w.health = st.dead ? std::min(st.health, 0) : st.health;
  w.armour = st.armour;
  w.frags = st.frags;
  if (st.lent.set) {
    w.weapon = st.lent.in_hand;
    w.weapon_bits = int(st.lent.carried);
    w.ammo = st.lent.ammo;
  }
  const auto held = worn != nullptr ? worn->held : std::span<const std::string_view>{};
  for (size_t slot = 0; slot < held.size(); ++slot) {  // the slots in hud::Weapon's order
    const int32_t arm = q3_lent_weapon(held[slot]);
    if (arm <= 0 || arm >= hud::kQ3HudSlots) continue;
    const auto gun = static_cast<hud::Weapon>(slot);
    if (st.has(gun)) w.weapon_bits |= 1 << arm;
    if (st.weapon == gun) w.weapon = arm;
    w.ammo[size_t(arm)] = hud::ammo_of(gun) == hud::Ammo::none ? -1 : st.ammo_for(gun);
  }
  const auto left = [&st](hud::Power p) { return st.power_s[size_t(p)]; };
  // As the things on the map wear them: the pentagram and the suit are both the battle suit.
  w.power_s[gc::kQ3PowerQuad] = left(hud::Power::damage);
  w.power_s[gc::kQ3PowerBattleSuit] = std::max(left(hud::Power::shield), left(hud::Power::suit));
  w.power_s[gc::kQ3PowerInvisibility] = left(hud::Power::cloak);
  return w;
}

namespace {

void event(gc::Q3PlayerState& ps, int32_t kind, int32_t parm) {
  const int at = ps.event_sequence++ & (gc::kQ3MaxPlayerEvents - 1);
  ps.events[at] = kind;
  ps.event_parms[at] = parm;
}

}  // namespace

void q3_worn_step(Q3WornBar& bar, const Q3Worn& now, const hud::Status& st, std::string_view centre,
                  double t) {
  const int time = 1 + int(std::lround(t * 1000));  // 0 is "never" to the HUD
  if (time < bar.time) bar = Q3WornBar{};           // another level's clock
  gc::Q3PlayerState& ps = bar.state;
  const Q3Worn before = bar.begun ? bar.seen : now;
  ps.weapon = now.weapon;
  ps.stats[gc::kQ3StatHealth] = now.health;
  ps.stats[gc::kQ3StatArmor] = now.armour;
  ps.stats[gc::kQ3StatWeapons] = now.weapon_bits;
  ps.persistant[gc::kQ3PersScore] = now.frags;
  ps.persistant[gc::kQ3PersAttacker] = -1;
  ps.move_type = now.health > 0 ? gc::kQ3MoveNormal : gc::kQ3MoveDead;
  for (size_t k = 0; k < now.ammo.size(); ++k) {
    ps.ammo[k] = now.ammo[k];
    ps.powerups[k] = now.power_s[k] > 0 ? time + int(std::lround(now.power_s[k] * 1000)) : 0;
  }
  const auto held = size_t(std::clamp(now.weapon, 0, hud::kQ3HudSlots - 1));
  if (now.weapon == before.weapon && now.ammo[held] < before.ammo[held]) bar.shot_at = time;
  const int wait = bar.shot_at + gc::q3_refire_ms(now.weapon) - time;
  const bool firing = bar.shot_at != 0 && wait > 0;
  ps.weapon_state = firing ? gc::kQ3WeaponFiring : gc::kQ3WeaponReady;
  ps.weapon_time = firing ? wait : 0;
  if (const int blood = hud::blow_took(before.health, now.health); blood > 0) {
    ++ps.damage_event;
    ps.damage_count = blood + hud::blow_took(before.armour, now.armour);
    ps.damage_yaw = ps.damage_pitch = 255;  // from nowhere the rules say
  }
  if (st.picked_at_s != bar.picked) {
    bar.picked = st.picked_at_s;
    const std::string names[] = {std::string(st.picked_model)};
    const Q3LentTable table = q3_lent_table(names);
    if (bar.begun && !table.rows.empty() && table.rows[0].item > 0)
      event(ps, gc::kQ3EvItemPickup, table.rows[0].item);
  }
  hud::q3_hud_see(bar.memory, ps, time);
  bar.memory.hurt_kick = 0;       // the blood on the view is cr_hurt's
  bar.memory.attacker_since = 0;  // and nobody's head is shown for a blow by a monster
  if (centre != bar.centre) {
    bar.centre = centre;
    if (!centre.empty()) hud::q3_hud_centre(bar.memory, centre, time);
  }
  bar.seen = now;
  bar.time = time;
  bar.begun = true;
}

void q3_worn_input(const Q3WornBar& bar, const hud::Status& st, bool match, std::string_view figure,
                   hud::Q3HudInput& in) {
  hud::q3_hud_names(in);
  hud::q3_hud_fill(bar.memory, bar.state, bar.time, in);
  in.faces.resize(1);
  const std::string folder = "models/players/" + std::string(figure);
  in.faces[0].head_model = folder + "/head.md3";
  in.faces[0].head_icon = folder + "/icon_default";
  in.faces[0].playing = true;
  if (!match) {
    in.score = hud::kQ3NoScore;
    return;
  }
  in.leader = st.board.empty() ? in.score : st.board[0].frags;
  if (st.board.size() > 1) in.runner_up = st.board[1].frags;
}

void q3_worn_keys(const hud::Status& st, const hud::HudArt& keys, Q3HudArt& art,
                  std::vector<hud::Q3HudOp>& ops) {
  constexpr float kSide = 32, kRune = 16, kGap = 4;
  float y = 96;
  const auto show = [&](std::string_view name, const ge::ui::Image& image, float side) {
    if (image.empty()) return;
    if (art.pictures.find(name) == art.pictures.end())
      art.pictures[std::string(name)].image = image;
    hud::Q3HudOp& op = ops.emplace_back();
    op.kind = hud::Q3HudOp::Kind::picture;
    op.anchor = hud::Q3Anchor::right;
    op.name = name;
    op.w = op.h = side;
    op.x = hud::kQ3FieldWidth - side - kGap, op.y = y;
    y += side + kGap;
  };
  if (st.key_silver) show("se/key_silver", keys.key[0], kSide);
  if (st.key_gold) show("se/key_gold", keys.key[1], kSide);
  constexpr std::string_view kRunes[] = {"se/rune1", "se/rune2", "se/rune3", "se/rune4"};
  for (size_t k = 0; k < keys.rune.size(); ++k)
    if ((st.runes >> k & 1) != 0) show(kRunes[k], keys.rune[k], kRune);
}

}  // namespace shooters_edge::client
