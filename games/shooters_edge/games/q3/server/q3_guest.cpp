// Quake III Arena's bots as guests in another game's match (q3_guest.hpp).
//
// ge:summary Quake III Arena's bot brain as a guest in Quake's or Quake II's match: the mirror
// ge:keywords q3 cr-bots guest-bots bot-brain mirror remix other-game-rules shadow-match
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_guest_test.cpp
#include "shooters_edge/games/q3/server/q3_guest.hpp"

#include <algorithm>
#include <cmath>

#include "bsp/cells.hpp"
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "shooter/entity.hpp"
#include "shooters_edge/games/q3/net/q3_space.hpp"
#include "shooters_edge/games/q3/server/q3_brain.hpp"
#include "shooters_edge/games/q3/server/q3_dressed.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/profiles/arsenal.hpp"

namespace shooters_edge::server {

namespace {

namespace gc = ge::classic;
namespace sb = ge::shooterbots;

// An item of the guest match and the host's entity are one when their middles are this near
// across and this near up and down (the guest's item is lifted onto a box about its middle).
constexpr float kPairAcross = 24, kPairUp = 48;

// An entity's middle: its box's, or its origin where the rules keep no box (Quake II's items).
sh::Vec3f middle(const sh::WorldEntity& e) {
  const sh::Vec3f size = e.absmax - e.absmin;
  return size.x > 0 || size.y > 0 || size.z > 0 ? (e.absmin + e.absmax) * 0.5f : e.origin;
}

bool shows(const sh::WorldEntity& e) { return !e.free && e.modelindex != 0 && e.back_in < 0; }

std::string_view model_name(const RulesCommon& host, int index) {
  const std::vector<std::string>& m = host.world.models;
  return index > 0 && static_cast<size_t>(index) < m.size() ? std::string_view(m[size_t(index)])
                                                            : std::string_view();
}

void put(Q3Game& game, Q3Ent& e, sh::Vec3f at) {
  e.r.origin = at;
  e.s.pos.kind = gc::kQ3TrStationary;
  for (int k = 0; k < 3; ++k) {
    e.s.pos.base[k] = at[k];
    e.s.pos.delta[k] = 0;
    e.s.origin[k] = at[k];
  }
  q3_link(game.space, e);
}

// Each item and mover of the guest match with the host's entity that is it.
void pair_up(Q3Guest& g, const RulesCommon& host) {
  Q3Game& game = g.q->game;
  const std::vector<sh::WorldEntity>& rows = host.world.entities;
  std::vector<bool> taken(rows.size(), false);
  const auto first = static_cast<size_t>(host.world.max_clients) + 1;  // the players' rows before
  for (int32_t n = gc::kQ3MaxClients; n < gc::kQ3MaxEntities; ++n) {
    Q3Ent& e = game.ents[n];
    if (!e.in_use) continue;
    if (e.item != 0) {
      int32_t best = -1;
      float best_d = kPairAcross;
      for (size_t h = first; h < rows.size(); ++h) {
        if (taken[h] || !shows(rows[h])) continue;
        const sh::Vec3f m = middle(rows[h]);
        const float dx = m.x - e.r.origin.x, dy = m.y - e.r.origin.y;
        const float across = std::sqrt(dx * dx + dy * dy);
        if (across > best_d || std::fabs(m.z - e.r.origin.z) > kPairUp) continue;
        best = static_cast<int32_t>(h);
        best_d = across;
      }
      if (best < 0) continue;
      taken[static_cast<size_t>(best)] = true;
      g.items.push_back({n, best, e.r.contents});
    } else if (e.r.brush_model) {
      const std::string inline_name = "*" + std::to_string(e.s.model);
      for (size_t h = first; h < rows.size(); ++h) {
        if (taken[h] || rows[h].free || model_name(host, rows[h].modelindex) != inline_name)
          continue;
        taken[h] = true;
        g.movers.push_back({n, static_cast<int32_t>(h), e.r.contents});
        break;
      }
    }
  }
  g.paired = true;
}

// Player `slot`'s numbers read by `arsenal` into their player state, each weapon in the slot that
// wears it.
void mirror_player(Q3Guest& g, int slot, const sh::WorldEntity& row, const sh::WorldClient& c,
                   const sb::BotArsenal& arsenal) {
  Q3Game& game = g.q->game;
  Q3Ent& e = game.ents[slot];
  gc::Q3PlayerState& ps = game.clients[slot].ps;
  sb::Stats st;
  st.arsenal = &arsenal;
  st.health = c.numbers.health;  // the arsenal reads only what differs between games
  st.armor = c.numbers.armour;
  st.armortype = c.numbers.armour_type;
  if (arsenal.read != nullptr) arsenal.read(c.numbers, st);
  for (int k = 0; k < 3; ++k) {
    ps.origin[k] = row.origin[k];
    ps.velocity[k] = row.velocity[k];
    ps.view_angles[k] = row.view_angles[k];
  }
  const bool alive = st.health > 0;
  ps.move_type = alive ? gc::kQ3MoveNormal : gc::kQ3MoveDead;
  ps.ground_entity = (row.flags & sh::kFlagOnGround) != 0 ? gc::kQ3EntityWorld : gc::kQ3EntityNone;
  ps.stats[gc::kQ3StatHealth] = static_cast<int32_t>(st.health);
  e.health = ps.stats[gc::kQ3StatHealth];
  ps.stats[gc::kQ3StatArmor] = static_cast<int32_t>(st.armor);
  ps.stats[gc::kQ3StatWeapons] = 0;
  std::fill(std::begin(ps.ammo), std::end(ps.ammo), 0);
  for (int32_t w = 1; w < gc::kQ3WeaponCount; ++w) {
    const int32_t key = q3_guest_weapon_key(*g.wear, w);
    for (const sb::BotWeapon& bw : arsenal.weapons) {
      if (key == 0 || bw.number != key) continue;
      if ((st.items & bw.bit) != 0) ps.stats[gc::kQ3StatWeapons] |= 1 << w;
      ps.ammo[w] =
          bw.ammo >= 0 && bw.ammo < sb::kMaxAmmo ? static_cast<int32_t>(st.ammo[bw.ammo]) : -1;
      if (st.weapon == bw.bit) ps.weapon = w;
    }
  }
  e.s.weapon = ps.weapon;
  e.r.angles = row.view_angles;
  for (int k = 0; k < 3; ++k) e.s.apos.base[k] = row.view_angles[k];
  e.s.ground_entity = ps.ground_entity;
  put(game, e, row.origin);
}

}  // namespace

int32_t q3_guest_weapon_key(const Q3Wear& wear, int32_t weapon) {
  if (weapon <= 0 || weapon >= gc::kQ3WeaponCount) return 0;
  const profiles::WeaponRow* row = wear.arm[weapon];
  if (row == nullptr) return 0;
  // Quake II's weapon is asked for by its own place in Quake II's list (its row's fire names it);
  // Quake's by the row's slot, which is Quake's own number key.
  if (profiles::fire_is_q2(row->fire))
    return static_cast<int32_t>(row->fire) - static_cast<int32_t>(profiles::kFireQ2First) + 1;
  return row->slot;
}

bool q3_guest_map(const std::function<bool(std::string_view, std::string&)>& read,
                  const std::string& name, sh::MapSpec& out, std::string& error) {
  std::string file;
  if (!read || !read("maps/" + name + ".bsp", file)) {
    error = "the map maps/" + name + ".bsp does not read";
    return false;
  }
  auto map = std::make_shared<ge::bsp::Map>();
  const std::vector<uint8_t> bytes(file.begin(), file.end());
  if (!ge::bsp::read_bsp(bytes, map.get(), &error)) return false;
  if (map->brushes.empty()) ge::bsp::cells_as_brushes(*map);
  out = sh::MapSpec{};
  out.name = name;
  out.brushes = std::move(map);
  return true;
}

bool q3_guest_open(Q3Guest& g, const sh::MapSpec& map, std::string_view game,
                   const Q3ServerOptions& opt, std::string& error) {
  g = Q3Guest{};
  g.game = std::string(game);
  g.wear = q3_wear(game);
  if (g.wear == nullptr || map.brushes == nullptr) {
    error = g.wear == nullptr ? "no weapons of " + g.game + " to wear" : "the map has no brushes";
    return false;
  }
  g.shadow = q3_runner(make_q3_server(opt));
  g.q = q3_of(g.shadow);
  g.shadow.console("sv_wear " + g.game);
  sh::MapSpec dressed;
  dressed.name = map.name;
  dressed.brushes = map.brushes;
  const std::string_view text = map.entities.empty() ? map.brushes->entity_text : map.entities;
  if (!q3_dressed_entities(text, game, dressed.entities, error)) return false;
  return g.shadow.start(dressed, error);
}

void q3_guest_mirror(Q3Guest& g, const RulesRunner& host, const sb::BotArsenal& arsenal) {
  if (g.q == nullptr || g.q->map == nullptr) return;
  const RulesCommon& h = *host;
  Q3Game& game = g.q->game;
  const auto ms = static_cast<int32_t>(h.world.time * 1000.0);
  g.q->time_ms = ms;
  game.level.time = ms;
  if (!g.paired && !h.world.entities.empty()) pair_up(g, h);
  const int clients = std::min<int>(sh::kMaxClients, gc::kQ3MaxClients);
  for (int slot = 0; slot < clients; ++slot) {
    const sh::WorldClient& c = h.world.clients[slot];
    const size_t row = static_cast<size_t>(slot) + 1;
    const bool in = c.active && !c.spectator && row < h.world.entities.size();
    if (in && !g.in[static_cast<size_t>(slot)]) g.shadow.connect(slot, c.name, false, false);
    if (!in && g.in[static_cast<size_t>(slot)]) g.shadow.drop(slot);
    g.in[static_cast<size_t>(slot)] = in;
    if (in) mirror_player(g, slot, h.world.entities[row], c, arsenal);
  }
  for (const Q3Guest::Pair& p : g.items) {
    Q3Ent& e = game.ents[p.guest];
    const bool on = shows(h.world.entities[static_cast<size_t>(p.host)]);
    e.r.sv_flags = on ? e.r.sv_flags & ~kQ3SvNoClient : e.r.sv_flags | kQ3SvNoClient;
    e.r.contents = on ? p.contents : 0;
  }
  for (const Q3Guest::Pair& p : g.movers) {
    const sh::WorldEntity& row = h.world.entities[static_cast<size_t>(p.host)];
    Q3Ent& e = game.ents[p.guest];
    e.r.angles = row.angles;
    put(game, e, row.origin);
  }
}

bool q3_guest_seat(Q3Guest& g, int slot, const std::string& character, float skill,
                   std::string& why) {
  if (g.q == nullptr || slot < 0 || slot >= static_cast<int>(g.in.size())) {
    why = "no such player slot";
    return false;
  }
  if (!g.in[static_cast<size_t>(slot)]) {  // let in ahead of the host's mirror
    g.shadow.connect(slot, "guest", false, false);
    g.in[static_cast<size_t>(slot)] = true;
  }
  return q3_brain_seat(*g.q, slot, character, skill, why);
}

sh::MoveCmd q3_guest_think(Q3Guest& g, int slot, int msec, const sh::Vec3f* turned) {
  sh::MoveCmd cmd;
  cmd.msec = static_cast<uint8_t>(std::clamp(msec, 0, 255));
  if (g.q == nullptr) return cmd;
  cmd = q3_brain_think(*g.q, slot, msec, turned);
  // The weapon asked for only while another is in hand: the host's rules take each ask anew.
  const int32_t held = g.q->game.clients[slot].ps.weapon;
  cmd.impulse =
      cmd.impulse == held ? 0 : static_cast<uint8_t>(q3_guest_weapon_key(*g.wear, cmd.impulse));
  return cmd;
}

void q3_guest_leave(Q3Guest& g, int slot) {
  if (g.q != nullptr) q3_brain_leave(q3_brains_of(*g.q), slot);
}

}  // namespace shooters_edge::server
