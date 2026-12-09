// What Quake III Arena's HUD is fed (q3_hud_feed.hpp).
//
// ge:summary Quake III Arena's HUD feed: moments kept from player states, the item table's names
// ge:keywords q3 hud feed q3_hud_see q3_hud_fill q3_hud_names hud-memory low-ammo damage-side
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_feed_test.cpp
#include "shooters_edge/q3/client/q3_hud_feed.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>

#include "core/libm/libm.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/defs/q3_view.hpp"

namespace shooters_edge::client {

namespace {

namespace cl = ge::classic;
namespace lm = ge::core::libm;

constexpr double kTurn = 6.283185307179586;
constexpr int kLowAmmoMs = 5000;  // less fire than this left in every gun together: low

double radians(double degrees) { return degrees * (kTurn / 360.0); }

// A pair of coordinates read off axes turned by `degrees` in their plane.
struct Pair {
  double u, v;
};
Pair spin(double u, double v, double degrees) {
  const double c = lm::cos(radians(degrees)), s = lm::sin(radians(degrees));
  return {u * c + v * s, v * c - u * s};
}

// Where a blow came from on the view: across, -1 left .. 1 right, and up, -1 below .. 1 above.
// The wire sends the blow's heading as two angle bytes (both at their top: from nowhere, a fall,
// which is the middle). A unit step back along that heading is seen from the view by taking the
// view's yaw, pitch and roll off it in turn; the side is what is then to the left against what is
// ahead, the height what is up against how far it lies out along the floor of the view.
struct BlowPlace {
  float side = 0, up = 0;
};
BlowPlace blow_place(int yaw_byte, int pitch_byte, const float view[3]) {
  if (yaw_byte == 255 && pitch_byte == 255) return {};
  const double per_byte = 360.0 / 255.0;
  const Pair tipped = spin(-1, 0, pitch_byte * per_byte);       // ahead, up
  const Pair swung = spin(tipped.u, 0, -yaw_byte * per_byte);   // ahead, left
  const Pair unyawed = spin(swung.u, swung.v, view[1]);         // ahead, left
  const Pair unpitched = spin(unyawed.u, tipped.v, -view[0]);   // ahead, up
  const Pair unrolled = spin(unyawed.v, unpitched.v, view[2]);  // left, up
  const double out = std::max(std::sqrt(unpitched.u * unpitched.u + unrolled.u * unrolled.u), 0.1);
  return {static_cast<float>(std::clamp(-unrolled.u / std::max(unpitched.u, 0.1), -1.0, 1.0)),
          static_cast<float>(std::clamp(unrolled.v / out, -1.0, 1.0))};
}

// 0 enough, 1 low, 2 out: the fire left in the guns owned, the machine gun up.
int ammo_state(const cl::Q3PlayerState& ps) {
  int fire_ms = 0;
  for (int w = cl::kQ3Machinegun; w < cl::kQ3WeaponCount; ++w) {
    if (((ps.stats[cl::kQ3StatWeapons] >> w) & 1) == 0) continue;
    const bool slow = w == cl::kQ3RocketLauncher || w == cl::kQ3GrenadeLauncher ||
                      w == cl::kQ3Railgun || w == cl::kQ3Shotgun;
    fire_ms += ps.ammo[w] * (slow ? 1000 : 200);
    if (fire_ms >= kLowAmmoMs) return 0;
  }
  return fire_ms == 0 ? 2 : 1;
}

// A new place for the head to look, reached after a tenth of a second to two seconds.
void head_turns(Q3HudMemory& m, int time) {
  m.head_from[0] = m.head_to[0], m.head_from[1] = m.head_to[1];
  m.head_start = time;
  m.head_end = time + 100 + static_cast<int>(ge::core::next(m.random) * 2000.0);
  m.head_to[0] =
      180 + 20 * static_cast<float>(lm::cos(ge::core::range(m.random, -kTurn / 2, kTurn / 2)));
  m.head_to[1] = 5 * static_cast<float>(lm::cos(ge::core::range(m.random, -kTurn / 2, kTurn / 2)));
}

void item_picked(Q3HudMemory& m, int row, int time) {
  const auto items = cl::q3_items();
  if (row <= 0 || static_cast<size_t>(row) >= items.size()) return;
  m.pickup_item = row;
  m.pickup_since = time;
  if (items[static_cast<size_t>(row)].kind == cl::kQ3ItemPowerup) {
    m.power_gained = items[static_cast<size_t>(row)].tag;
    m.power_gained_since = time;
  }
}

}  // namespace

namespace {

// A reward kind: where the player's count of it is kept, and its medal.
struct RewardKind {
  int counter;
  const char* medal;
};
constexpr RewardKind kRewards[kQ3RewardKinds] = {
    {cl::kQ3PersCaptures, "medal_capture"},    {cl::kQ3PersImpressive, "medal_impressive"},
    {cl::kQ3PersExcellent, "medal_excellent"}, {cl::kQ3PersGauntletFrag, "medal_gauntlet"},
    {cl::kQ3PersDefend, "medal_defend"},       {cl::kQ3PersAssist, "medal_assist"},
};

// Counts that moved since the last look join the queue (none on a change of team, when the
// counts start over, or once the level has ended); the one on show gives way after its time.
void rewards(Q3HudMemory& m, const cl::Q3PlayerState& ps, int time) {
  const int team = ps.persistant[cl::kQ3PersTeam];
  const bool ended =
      ps.move_type == cl::kQ3MoveIntermission || ps.move_type == cl::kQ3MoveSoloIntermission;
  for (int kind = 0; kind < kQ3RewardKinds; ++kind) {
    const int32_t now = ps.persistant[kRewards[kind].counter];
    const auto at = static_cast<size_t>(kind);
    const bool moved = m.begun && now != m.reward_seen[at] && team == m.team && !ended;
    m.reward_seen[at] = now;
    if (!moved || static_cast<size_t>(m.rewards_waiting) >= m.reward_queue.size()) continue;
    m.reward_queue[static_cast<size_t>(m.rewards_waiting++)] = {kind, now};
  }
  m.team = team;
  const bool showing = m.reward >= 0 && time - m.reward_since < hud::kQ3RewardShownMs;
  if (showing || m.rewards_waiting == 0) return;
  m.reward = m.reward_queue[0].first;
  m.reward_count = m.reward_queue[0].second;
  m.reward_since = time;
  std::move(m.reward_queue.begin() + 1, m.reward_queue.begin() + m.rewards_waiting,
            m.reward_queue.begin());
  --m.rewards_waiting;
}

// A holdable used (or use pressed with none held): its words centred, "No item to use" when
// nothing answers to the number.
void item_used(Q3HudMemory& m, int event, int time) {
  const int32_t row = cl::q3_find_item(cl::kQ3ItemHoldable, event - cl::kQ3EvUseItem0);
  const auto items = cl::q3_items();
  if (event == cl::kQ3EvUseItem0 || row <= 0) {  // the number of no holdable
    q3_hud_centre(m, "No item to use", time);
    return;
  }
  q3_hud_centre(m, "Use " + std::string(items[static_cast<size_t>(row)].pickup_name), time);
}

}  // namespace

std::string_view q3_reward_icon(int kind) {
  return kind >= 0 && kind < kQ3RewardKinds ? kRewards[kind].medal : "";
}

bool q3_hud_see(Q3HudMemory& m, const cl::Q3PlayerState& ps, int time) {
  m.seen_at = time;
  m.attacker = ps.persistant[cl::kQ3PersAttacker];
  rewards(m, ps, time);
  const int ammo_now = ammo_state(ps);
  const bool warned = ammo_now != m.low_ammo && ammo_now != 0;
  if (m.begun) {
    if (ps.weapon != m.weapon) {
      m.selected = ps.weapon;
      m.select_since = time;
    }
    // The state holds its newest few events; the ones numbered after the last seen are new.
    const int first = std::max(m.event_sequence, ps.event_sequence - cl::kQ3MaxPlayerEvents);
    for (int n = first; n < ps.event_sequence; ++n) {
      const int at = n & (cl::kQ3MaxPlayerEvents - 1);
      const int event = ps.events[at] & ~cl::kQ3EventBits;
      if (event == cl::kQ3EvItemPickup || event == cl::kQ3EvGlobalItemPickup)
        item_picked(m, ps.event_parms[at], time);
      if (event >= cl::kQ3EvUseItem0 && event <= cl::kQ3EvUseItem15) item_used(m, event, time);
    }
    if (ps.damage_event != m.damage_event && ps.damage_count != 0) {
      m.hurt_since = time;
      m.attacker_since = time;
      const BlowPlace from = blow_place(ps.damage_yaw, ps.damage_pitch, ps.view_angles);
      m.hurt_side = from.side;
      m.hurt_up = from.up;
      m.hurt_kick = cl::q3_blow_kick(ps.damage_count, ps.stats[cl::kQ3StatHealth]);
      // The head snaps toward the blow, then finds somewhere new to look.
      m.head_to[0] = 180 + m.hurt_side * 45;
      head_turns(m, time);
    }
  } else {
    m.selected = ps.weapon;
  }
  if (time >= m.head_end) head_turns(m, std::max(m.head_end, time - 2100));
  m.begun = true;
  m.weapon = ps.weapon;
  m.event_sequence = ps.event_sequence;
  m.damage_event = ps.damage_event;
  m.low_ammo = ammo_now;
  return warned;
}

void q3_hud_centre(Q3HudMemory& m, std::string_view text, int time, int y, int cell) {
  m.centre = text;
  m.centre_since = time;
  m.centre_y = y;
  m.centre_cell = cell;
}

void q3_hud_team_chat(Q3HudMemory& m, std::string_view text, int time, int lines, int ms) {
  const int room = std::min(lines, hud::kQ3TeamChatMost);
  if (room <= 0 || ms <= 0) {
    m.team_chat.clear();
    return;
  }
  char colour = '7';
  std::string line;
  int letters = 0;
  size_t space = std::string::npos;  // in `line`: the last space, where a long line breaks
  char space_colour = colour;        // the colour at that space
  const auto close = [&] {           // the line so far ends; the next begins in the colour now
    m.team_chat.push_back({std::exchange(line, std::string{'^', colour}), time});
    letters = 0, space = std::string::npos;
  };
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '\x19') continue;  // the mark a chat line's name ends with
    if (c == '^' && i + 1 < text.size() && text[i + 1] != '^') {
      colour = text[++i];
      line += '^', line += colour;
      continue;
    }
    if (letters == hud::kQ3TeamChatWidth) {
      if (space == std::string::npos) {
        close();
      } else {  // the words after the space go on, in the colour they were in
        std::string rest = line.substr(space + 1);
        line.resize(space);
        const char now = colour;
        colour = space_colour;
        close();
        colour = now;
        line += rest;
        letters = hud::q3_hud_text_length(rest);
      }
    }
    if (c == ' ') space = line.size(), space_colour = colour;
    line += c;
    ++letters;
  }
  if (letters > 0) m.team_chat.push_back({std::move(line), time});
  if (m.team_chat.size() > static_cast<size_t>(room))
    m.team_chat.erase(m.team_chat.begin(), m.team_chat.end() - static_cast<std::ptrdiff_t>(room));
}

void q3_hud_names(hud::Q3HudInput& in) {
  const auto items = cl::q3_items();
  const auto row = [&](cl::Q3ItemKind kind, int tag) -> const cl::Q3Item& {
    return items[static_cast<size_t>(cl::q3_find_item(kind, tag))];  // row 0: all empty
  };
  for (int w = 1; w < hud::kQ3HudSlots; ++w) {
    const auto at = static_cast<size_t>(w);
    const cl::Q3Item& gun = row(cl::kQ3ItemWeapon, w);
    const cl::Q3Item& rounds = row(cl::kQ3ItemAmmo, w);
    in.weapon_icon[at] = gun.icon;
    in.weapon_name[at] = gun.pickup_name;
    in.ammo_model[at] = rounds.models[0];
  }
  for (int p = 1; p < hud::kQ3HudSlots; ++p)
    in.power_icon[static_cast<size_t>(p)] = row(cl::kQ3ItemPowerup, p).icon;
  const int flags[4] = {0, cl::kQ3PowerRedFlag, cl::kQ3PowerBlueFlag, cl::kQ3PowerNeutralFlag};
  for (size_t f = 1; f < 4; ++f) {
    const cl::Q3Item& flag = row(cl::kQ3ItemTeam, flags[f]);
    in.flag_model[f] = flag.models[0];
    in.flag_icon[f] = flag.icon;
  }
}

void q3_hud_aim(Q3HudMemory& m, int client, int time) {
  if (client < 0) return;
  m.aimed_at = client, m.aimed_since = time;
}

int q3_hud_target(const Q3HudMemory& m) {
  constexpr int kNamedForMs = 1000;
  return m.aimed_at >= 0 && m.seen_at - m.aimed_since <= kNamedForMs ? m.aimed_at : -1;
}

int q3_hud_last_attacker(const Q3HudMemory& m) { return m.attacker_since != 0 ? m.attacker : -1; }

int q3_hud_clock(Q3HudClock& c, int time, double t_s) {
  if (c.came_s < 0 || time < c.snapshot || time - c.snapshot > 1000) {  // the first, or a cut
    c = Q3HudClock{.snapshot = time, .gap_ms = c.gap_ms, .came_s = t_s, .shown = time};
    return time;
  }
  if (time != c.snapshot) {
    c.gap_ms = std::clamp(time - c.snapshot, 1, 200);
    c.snapshot = time, c.came_s = t_s;
  }
  const double since_ms = std::clamp((t_s - c.came_s) * 1000.0, 0.0, double(c.gap_ms));
  c.shown = std::max(c.shown, time + static_cast<int>(std::lround(since_ms)));
  return c.shown;
}

void q3_hud_fill(const Q3HudMemory& m, const cl::Q3PlayerState& ps, int time, hud::Q3HudInput& in) {
  const auto items = cl::q3_items();
  in.time = time;
  in.client = ps.client;
  in.health = ps.stats[cl::kQ3StatHealth];
  in.armour = ps.stats[cl::kQ3StatArmor];
  in.weapon = ps.weapon;
  in.weapon_bits = ps.stats[cl::kQ3StatWeapons];
  in.firing = ps.weapon_state == cl::kQ3WeaponFiring && ps.weapon_time > 100;
  for (size_t i = 0; i < static_cast<size_t>(hud::kQ3HudSlots); ++i) {
    in.ammo[i] = ps.ammo[i];
    in.power_until[i] = ps.powerups[i];
  }
  in.team = ps.persistant[cl::kQ3PersTeam];
  in.score = ps.persistant[cl::kQ3PersScore];
  in.flag = ps.powerups[cl::kQ3PowerRedFlag] != 0       ? 1
            : ps.powerups[cl::kQ3PowerBlueFlag] != 0    ? 2
            : ps.powerups[cl::kQ3PowerNeutralFlag] != 0 ? 3
                                                        : 0;
  in.watching = in.team == cl::kQ3TeamSpectator;
  in.following = (ps.move_flags & cl::kQ3MfFollow) != 0;
  in.intermission =
      ps.move_type == cl::kQ3MoveIntermission || ps.move_type == cl::kQ3MoveSoloIntermission;
  const int held = ps.stats[cl::kQ3StatHoldable];
  in.holdable_icon = held > 0 && static_cast<size_t>(held) < items.size()
                         ? items[static_cast<size_t>(held)].icon
                         : std::string_view{};
  in.attacker = ps.persistant[cl::kQ3PersAttacker];
  in.aimed_at = m.aimed_at, in.aimed_since = m.aimed_since;

  in.select_since = m.select_since;
  in.selected = m.selected;
  in.pickup_since = m.pickup_since;
  if (m.pickup_item > 0 && static_cast<size_t>(m.pickup_item) < items.size()) {
    in.pickup_icon = items[static_cast<size_t>(m.pickup_item)].icon;
    in.pickup_name = items[static_cast<size_t>(m.pickup_item)].pickup_name;
  }
  in.pickup_swell_since = m.pickup_since;
  in.hurt_since = m.hurt_since;
  in.hurt_side = m.hurt_side;
  in.hurt_up = m.hurt_up;
  in.hurt_kick = m.hurt_kick;
  in.attacker_since = m.attacker_since;
  in.power_gained = m.power_gained;
  in.power_gained_since = m.power_gained_since;
  in.low_ammo = m.low_ammo;
  in.reward_icon = q3_reward_icon(m.reward);
  in.reward_count = m.reward_count;
  in.reward_since = m.reward_since;
  in.centre = m.centre;
  in.centre_since = m.centre_since;
  in.centre_y = m.centre_y;
  in.centre_cell = m.centre_cell;
  in.team_chat = m.team_chat;
  // The head eases from one look to the next.
  float part = 1;
  if (m.head_end > m.head_start)
    part = std::clamp(
        static_cast<float>(time - m.head_start) / static_cast<float>(m.head_end - m.head_start),
        0.0F, 1.0F);
  part = part * part * (3 - 2 * part);
  in.head_yaw = m.head_from[0] + (m.head_to[0] - m.head_from[0]) * part;
  in.head_pitch = m.head_from[1] + (m.head_to[1] - m.head_from[1]) * part;
}

}  // namespace shooters_edge::client
