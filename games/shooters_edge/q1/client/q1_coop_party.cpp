// The co-op party on the listen server (q1_coop_party.hpp states what it does).
//
// ge:summary The co-op party: companions seated, their graph per map, their packets each frame
// ge:keywords party_add party_remove party_enter party_packets companion coop nav-graph map-nav
// ge:skill shooter bots
// ge:test tests/shooters_edge_campaign_view_test.cpp
#include "shooters_edge/q1/client/q1_coop_party.hpp"

#include <array>

#include "shooters_edge/q1/bots/q1_arsenal.hpp"
#include "shooters_edge/q1/bots/q1_maps.hpp"

namespace sb = ge::shooterbots;

namespace shooters_edge::client {

namespace {

constexpr double kHz = 72;  // the campaign host's frames a second

bool ensure_graph(Party& p, const sv::Campaign& c, const sv::MapSpec& map, std::string& error) {
  if (p.nav && p.graph_of == map.name && p.graph_at == c.history.size()) return true;
  const sv::QcServer* q = sv::qc_of(c.server);
  if (!q) {
    error = "Bots join only a coop game. Type \"coopgame\" to start one.";
    return false;
  }
  auto nav = std::make_unique<bots::MapNav>();
  if (!bots::build_map_nav(*q, map, bots::quake_maps(), "info_player_start", *nav, error,
                           bots::campaign_nav_settings())) {
    error += ". Bots can't play on this map; try coop on another.";
    return false;
  }
  p.nav = std::move(nav);
  p.graph_of = map.name;
  p.graph_at = c.history.size();
  return true;
}

void make(Party& p, const sv::RulesCommon& s, const sv::MapSpec& map, int slot) {
  PartyMate& m = *p.mates[static_cast<size_t>(slot)];
  m.fighter = bots::Fighter();
  m.sequence = 0;
  for (sh::MoveCmd& cmd : m.cmds) cmd = {};
  m.fighter.features = sb::features_of(m.skill);
  bots::fighter_init(m.fighter, p.nav->graph, s, slot, map.entities.c_str(), m.skill,
                     sb::traits_of(m.skill, sb::Temper::balanced), kHz,
                     p.seed + 31u * static_cast<uint32_t>(slot), bots::first_arsenal());
  m.fighter.bot.yaw = s.world.entities[static_cast<size_t>(slot) + 1].view_angles.y;
  m.fighter.bot.pilot.world = &p.nav->world;
  m.fighter.bot.pilot.pilot.set.swim_waits = true;  // a parked lift waited for in the water
  if (p.nav->swim.leading > 0) m.fighter.swim = &p.nav->swim;
  m.fighter.trap = &p.nav->trap;
  if (m.work)
    sb::party_work_init(*m.work, m.fighter, *p.nav, s, map);
  else
    bots::escort_init(m.fighter, s, slot, 0);
}

}  // namespace

int party_size(const Party& p) {
  int n = 0;
  for (const auto& m : p.mates) n += m ? 1 : 0;
  return n;
}

int party_add(Party& p, sv::Campaign& c, const sv::MapSpec& map, sb::AimSkill skill,
              std::string& error, bool helper) {
  if (!c.server) {
    error = "No game is running. Type \"coopgame\" to start a coop game.";
    return -1;
  }
  if (party_size(p) >= kPartyMost) {
    error = "The party is full (" + std::to_string(kPartyMost) + " players).";
    return -1;
  }
  const sv::RulesCommon& s = *c.server;
  int slot = -1;
  for (int i = 1; i < sh::kMaxClients && i < s.sv.set.maxclients; i++)
    if (!c.players[i].active && !s.clients[i].active) {
      slot = i;
      break;
    }
  if (slot < 0) {
    error = "The server is full.";
    return -1;
  }
  if (!ensure_graph(p, c, map, error)) return -1;
  auto m = std::make_unique<PartyMate>();
  m->skill = skill;
  if (helper) m->work = std::make_unique<sb::PartyWork>();
  m->name = "mate" + std::to_string(++p.named);
  const std::string name = m->name;
  p.mates[static_cast<size_t>(slot)] = std::move(m);
  sv::campaign_join(c, slot, name);
  make(p, *c.server, map, slot);
  return slot;
}

bool party_remove(Party& p, sv::Campaign& c) {
  for (int i = sh::kMaxClients - 1; i > 0; i--) {
    if (!p.mates[static_cast<size_t>(i)]) continue;
    if (c.server) c.server.drop(i);
    c.players[i].active = false;
    p.mates[static_cast<size_t>(i)].reset();
    return true;
  }
  return false;
}

void party_enter(Party& p, sv::Campaign& c, const sv::MapSpec& map, std::string& error) {
  if (party_size(p) == 0 || !c.server) return;
  p.round.share = sb::Party();  // the new map's steps
  if (!ensure_graph(p, c, map, error)) {
    while (party_remove(p, c)) {
    }
    error = "the companions leave: " + error;
    return;
  }
  for (int i = 1; i < sh::kMaxClients; i++)
    if (p.mates[static_cast<size_t>(i)] && c.server->clients[i].active) make(p, *c.server, map, i);
}

void party_packets(Party& p, const sv::RulesCommon& s, int msec, std::vector<sh::Packet>& out) {
  p.stranded.clear();
  // The helpers' split of the map, round the people (every player not a companion).
  std::array<bool, sh::kMaxClients> bot{};
  std::array<sb::WayThrough*, sh::kMaxClients> helpers{};
  for (int i = 0; i < sh::kMaxClients; i++)
    if (const auto& m = p.mates[static_cast<size_t>(i)]; m) {
      bot[static_cast<size_t>(i)] = true;
      helpers[static_cast<size_t>(i)] = m->work ? &m->work->way : nullptr;
    }
  sb::party_round(p.round, p.nav.get(), s, bot, helpers);
  for (int i = 1; i < sh::kMaxClients; i++) {
    if (!p.mates[static_cast<size_t>(i)] || !s.clients[i].active) continue;
    PartyMate& m = *p.mates[static_cast<size_t>(i)];
    if (m.work)
      sb::party_work_plan(*m.work, m.fighter, *p.nav, s, i + 1, s.sv.time, p.round.people);
    else  // an escort leaves what heals to the people too (party.hpp)
      sb::party_leave_items(m.fighter, s, i + 1, p.round.people);
    m.cmds[0] = m.cmds[1];
    m.cmds[1] = m.cmds[2];
    m.cmds[2] = bots::fighter_command(m.fighter, s, i, msec);
    if (m.work)
      sb::party_work_command(*m.work, m.fighter, *p.nav, s, i + 1, s.sv.time, p.round.people,
                             m.cmds[2]);
    // Stuck where nothing leads out: a new start, as a person asks for one (party.hpp); the
    // window sends the word (`stranded`).
    if (m.work &&
        sb::party_stranded(m.work->strand, m.fighter, *p.nav, s, i + 1, s.sv.time, p.round.people))
      p.stranded.push_back(i);
    sh::Packet pk;
    pk.client = i;
    pk.sequence = ++m.sequence;
    for (int k = 0; k < 3; k++) pk.cmds[k] = m.cmds[k];
    out.push_back(pk);
  }
}

}  // namespace shooters_edge::client
