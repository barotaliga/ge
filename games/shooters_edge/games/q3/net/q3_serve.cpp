// ge:summary Quake III Arena served: the rules' calls the kit's served match makes, and the
// ge:summary program's entry points over it
// ge:keywords q3 serve level frame baseline snapshot view portal restart console drop ping
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_serve_test.cpp
#include "shooters_edge/games/q3/net/q3_serve.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "gen3/serve_impl.hpp"
#include "server/admission.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/server/q3_mod_host.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/server/match_rules.hpp"

template struct ge::gen3::Serve<shooters_edge::net::Q3Serve, shooters_edge::net::Q3EndGame,
                                shooters_edge::server::Q3ClientText>;

namespace shooters_edge::net {
namespace {

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using ge::gen3::serve_pair;

std::vector<std::string_view> words_of(const std::vector<std::string>& owned) {
  return {owned.begin(), owned.end()};
}

}  // namespace

// THE RULES' CALLS.

void Q3Serve::rules_start(bool restart, uint32_t seed, std::string server_info) {
  game->set.server_info = std::move(server_info);  // the match log's first line
  sv::q3_game_start(*game, entities, collide, time, seed, restart);
}
void Q3Serve::rules_end() { sv::q3_game_end(*game); }
void Q3Serve::rules_frame(int32_t level_ms) { sv::q3_game_frame(*game, level_ms); }
int Q3Serve::rules_seats() const { return game->set.max_clients; }
bool Q3Serve::rules_has(int slot) const {
  return game->clients[slot].pers.connected != sv::Q3Connected::no;
}
void Q3Serve::rules_forget(int slot) { game->clients[slot].pers.connected = sv::Q3Connected::no; }
std::string Q3Serve::rules_connect(int slot, std::string info, bool first) {
  // A competition server's ruleset. A watcher here takes a side without connecting again, so
  // everyone who comes in keeps to it, whatever side they ask for.
  if (first)
    if (std::string why = ge::server::ruleset_refusal(
            config.ruleset, ge::gen3::info_get(info, gc::ruleset_info_key(true)), false);
        !why.empty())
      return why;
  if (first) voice.left(slot);
  game->user_info[slot] = std::move(info);
  return sv::q3_client_connect(*game, slot, first, false);
}
void Q3Serve::rules_begin(int slot, ge::gen3::ServeBegin how) {
  sv::q3_client_begin(*game, slot);
  if (how != ge::gen3::ServeBegin::again && size_t(slot) < command_time.size())
    command_time[size_t(slot)] = -1;
}
void Q3Serve::rules_move(int slot, const gc::Q3Command& cmd,
                         std::vector<ge::replay::PlayerCommand>& kept) {
  q3_serve_command(*this, slot, cmd, kept);
}
void Q3Serve::rules_words(int slot, const std::vector<std::string_view>& words) {
  if (gen3_voice_words(voice, host.end.slots[size_t(slot)].info, slot, words, rules_seats()))
    return;
  sv::q3_client_typed(*game, slot, words);
}
// A side is red's, blue's or the watchers'; in a game without teams nobody has a mate.
void Q3Serve::rules_tail(int slot, std::string_view parts) {
  const auto side = [this](int n) { return game->clients[n].ps.persistant[gc::kQ3PersTeam]; };
  gen3_voice_relay(
      voice, host.end, slot, {reinterpret_cast<const uint8_t*>(parts.data()), parts.size()},
      [&](int from, int to) {
        const int32_t a = side(from), b = side(to);
        Gen3VoicePair p;
        p.talk = {.talker_spectator = a == gc::kQ3TeamSpectator,
                  .listener_spectator = b == gc::kQ3TeamSpectator,
                  .same_team = a == b};  // with no sides, everyone: as the older games
        p.near_by =
            gen3_voice_near(voice.set, game->clients[from].ps.origin, game->clients[to].ps.origin);
        return p;
      });
}
void Q3Serve::rules_info(int slot, std::string info) {
  game->user_info[slot] = std::move(info);
  sv::q3_client_userinfo_changed(*game, slot);
}
void Q3Serve::rules_gone(int slot) { sv::q3_client_disconnect(*game, slot); }
bool Q3Serve::rules_console(const std::vector<std::string_view>& words) {
  return sv::q3_console_typed(*game, words);
}
ge::server::LobbyPhase Q3Serve::rules_phase() const { return sv::q3_match_phase(*game); }
std::vector<int32_t>& Q3Serve::rules_changed() { return game->config_changed; }
const std::string& Q3Serve::rules_text(int32_t n) const { return game->config[n]; }
std::vector<sv::Q3ClientText>& Q3Serve::rules_out() {
  if (bots_hear) bots_hear();
  return game->out;
}
std::vector<sv::Q3ClientText>& Q3Serve::rules_drops() { return game->drops; }
void Q3Serve::rules_out_read() { game->out_heard = 0; }
std::vector<sv::Q3Game::PortalChange>& Q3Serve::rules_doors() { return game->portals; }
std::string& Q3Serve::rules_printed() { return game->printed; }
std::vector<std::string>& Q3Serve::rules_console_lines() { return game->console; }
std::string& Q3Serve::rules_fault() { return game->fault; }
int Q3Serve::rules_entity_max() const { return gc::kQ3MaxEntities; }
int Q3Serve::rules_entity_count() const { return game->level.entity_count; }
bool Q3Serve::rules_linked(int n) const { return game->ents[n].r.linked; }
int32_t Q3Serve::rules_link_count(int n) const { return game->ents[n].r.link_count; }
void Q3Serve::rules_bounds(int n, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi) const {
  lo = game->ents[n].r.absmin;
  hi = game->ents[n].r.absmax;
}
Q3EntityState& Q3Serve::rules_state(int n) { return game->ents[n].s; }
const Q3EntityState& Q3Serve::rules_state(int n) const { return game->ents[n].s; }

ge::gen3::PickEnt Q3Serve::rules_pick(int n) const {
  const sv::Q3Ent& e = game->ents[n];
  ge::gen3::PickEnt p;
  p.linked = e.r.linked;
  p.flags = e.r.sv_flags;
  p.single_client = e.r.single_client;
  p.portal_range = e.s.generic1;
  p.origin = {e.s.origin[0], e.s.origin[1], e.s.origin[2]};
  p.far = {e.s.origin2[0], e.s.origin2[1], e.s.origin2[2]};
  return p;
}

gc::Q3PlayerState Q3Serve::rules_player(int slot) const {
  gc::Q3PlayerState player = game->clients[slot].ps;
  if (game->set.team_arena) q3_player_to_team_arena(player);
  return player;
}

ge::gen3::PickEye Q3Serve::rules_eye(const gc::Q3PlayerState& player) const {
  ge::gen3::PickEye eye;
  eye.self = player.client;
  eye.at = {player.origin[0], player.origin[1], player.origin[2] + float(player.view_height)};
  return eye;
}

// The rules' settings, as a browser is told them.
void Q3Serve::rules_info_pairs(std::string& info) const {
  const sv::Q3Settings& set = game->set;
  serve_pair(info, "g_gametype", std::to_string(set.game_type));
  serve_pair(info, "sv_maxclients", std::to_string(set.max_clients));
  serve_pair(info, "protocol", "68");
  serve_pair(info, "fraglimit", std::to_string(set.frag_limit));
  serve_pair(info, "timelimit", std::to_string(set.time_limit));
  serve_pair(info, "capturelimit", std::to_string(set.capture_limit));
  serve_pair(info, "dmflags", std::to_string(set.dm_flags));
  serve_pair(info, "g_needpass", set.password.empty() ? "0" : "1");
  if (!config.ruleset.empty()) serve_pair(info, "ruleset", config.ruleset);
  serve_pair(info, "g_maxGameClients", std::to_string(set.max_game_clients));
  serve_pair(info, "gamename", "baseq3");
  // Another game's map: a client of ours opens that game's files for it (client/remix/remix.hpp).
  // Our own things in the items' places: a client of ours draws them so, no other game needed.
  const bool ours = set.wear != nullptr && set.wear->id == ge::classic::kOwnThings;
  if (set.remixed || ours) serve_pair(info, "cr_enabled", "1");
  if (ours) serve_pair(info, "cr_items", std::string(ge::classic::kOwnThings));
  if (voice.set.on) serve_pair(info, kGen3ExtKey, std::to_string(kGeVoice));
  // The match's phase, as every game's server says it.
  serve_pair(info, "status", sv::phase_status(q3_serve_phase(*this)));
}

// What a client's own prediction runs by, in the order it is told: cheats, the game folder, the
// clients' sync, fixed steps and their length, and another game's weapons, physics or body boxes in
// play. A pair with nothing to say (no folder, none of another game's) is left out.
void Q3Serve::rules_system_pairs(std::string& info) const {
  const sv::Q3Settings& set = game->set;
  const auto bit = [](bool on) { return std::string(on ? "1" : "0"); };
  const auto id_of = [](const auto* other) {
    return other ? std::string(other->id) : std::string();
  };
  const std::pair<std::string_view, std::string> pairs[] = {
      {"sv_cheats", bit(set.cheats)},
      {"fs_game", host.end.game_folder},
      {"g_synchronousClients", bit(set.synchronous_clients)},
      {"pmove_fixed", bit(set.pmove_fixed)},
      {"pmove_msec", std::to_string(set.pmove_msec)},
      {"sv_wear", id_of(set.wear)},
      {"sv_physics", std::string(set.physics)},
      {"sv_body", id_of(set.body)},
  };
  for (const auto& [key, value] : pairs)
    if (!value.empty()) serve_pair(info, key, value);
}

// A player whose entity is flagged against it is not told the server info's changes.
bool Q3Serve::rules_no_info(int slot) const {
  return slot < game->level.max_clients &&
         (game->ents[slot].r.sv_flags & sv::kQ3SvNoServerInfo) != 0;
}
bool Q3Serve::rules_warmup_opens() const { return game->set.do_warmup; }
void Q3Serve::rules_warmup_until(int32_t level_ms) {
  game->config[sv::kQ3CsWarmup] = std::to_string(level_ms);
  game->config_changed.push_back(sv::kQ3CsWarmup);
}

// The single-player report goes to the person it is about when they play on this machine: the
// window that started this server shows it. Nobody else is told.
bool Q3Serve::rules_console_line(const std::string& line, const std::vector<std::string>& words) {
  if (words.empty() || !ge::gen3::same_word(words[0], "postgame")) return false;
  if (words.size() < 3) return true;
  const int32_t me = std::atoi(words[2].c_str());
  if (me < 0 || size_t(me) >= host.end.slots.size()) return true;
  const Q3ServerSlot& slot = host.end.slots[size_t(me)];
  if (slot.state >= Q3SlotState::connected && q3_this_machine(slot.address))
    q3_server_command(host.end, me, line);
  return true;
}

int32_t Q3Serve::rules_score(int slot) const {
  return game->clients[slot].ps.persistant[gc::kQ3PersScore];
}
const std::string& Q3Serve::rules_name(int slot) const { return game->clients[slot].pers.name; }
void Q3Serve::rules_set_ping(int slot, int32_t ms) { game->clients[slot].ps.ping = ms; }
int Q3Serve::rules_watches(int slot) const {
  if (game == nullptr || game->module) return -1;
  const server::Q3Session& s = game->clients[slot].sess;
  return s.team == gc::kQ3TeamSpectator && s.spectator == server::Q3Spectator::follow
             ? s.spectator_client
             : -1;
}
void Q3Serve::pump_in(int64_t now_us) { q3_host_frame(host, now_us); }
void Q3Serve::pump_out(int64_t now_us) { q3_host_flush(host, now_us); }

// THE PROGRAM'S ENTRY POINTS.

void q3_serve_command(Q3Serve& s, int n, const gc::Q3Command& cmd,
                      std::vector<ge::replay::PlayerCommand>& out) {
  if (s.command_time.size() <= size_t(n)) s.command_time.resize(size_t(n) + 1, -1);
  int32_t& last = s.command_time[size_t(n)];
  ge::replay::PlayerCommand c;
  c.player = uint32_t(n);
  c.msec = last < 0 ? 0u : uint32_t(std::clamp(cmd.server_time - last, 0, 1000));
  last = cmd.server_time;
  c.buttons = uint32_t(cmd.buttons);
  for (int k = 0; k < 3; k++) c.view[k] = gc::q3_short_to_angle(int16_t(cmd.angles[k]));
  c.move[0] = cmd.forward_move;
  c.move[1] = cmd.right_move;
  c.move[2] = cmd.up_move;
  c.select = cmd.weapon;
  // The move runs now: the weapon in hand after it, and a shot when it fired (its fire event).
  const gc::Q3PlayerState& ps = s.game->clients[n].ps;
  const int32_t before = ps.event_sequence;
  sv::q3_client_command_arrived(*s.game, n, cmd);
  c.weapon = ps.weapon > 0 ? uint32_t(ps.weapon) : 0u;
  for (int32_t k = before; k < ps.event_sequence && k - before < gc::kQ3MaxPlayerEvents; k++)
    if ((ps.events[k % gc::kQ3MaxPlayerEvents] & ~gc::kQ3EventBits) == gc::kQ3EvFireWeapon)
      c.fired = c.weapon;
  out.push_back(c);
}

bool q3_serve_open(Q3Serve& serve, ge::net::Transport& socket, const Q3ServeConfig& config,
                   std::string& error) {
  serve.config = config;
  if (!serve.game) {  // an owner may have made the rules already, its settings bound to them
    serve.game = std::make_unique<sv::Q3Game>();
    serve.game->set = config.rules;
  }
  serve.game->set.max_clients = config.host.server.max_clients;
  if (!q3_host_open(serve.host, socket, config.host, error)) return false;
  serve.serve_open(gc::kQ3MaxEntities, gc::kQ3MaxClients);
  return true;
}

bool q3_serve_level(Q3Serve& serve, std::string_view map_name, std::string_view entities,
                    const server::Q3Collide& collide, const ge::bsp::Map* map) {
  if (serve.running) serve.rules_end();
  serve.running = false;
  serve.collide = collide;
  serve.game->set.map_name = std::string(map_name);
  return serve.serve_level(map_name, entities, map);
}

void q3_serve_restart(Q3Serve& serve) { serve.serve_restart(); }

ge::server::LobbyPhase q3_serve_phase(const Q3Serve& serve) {
  if (serve.game == nullptr) return ge::server::LobbyPhase::warmup;
  return serve.serve_phase();
}

void q3_serve_settings_told(Q3Serve& serve) { serve.serve_settings_told(); }

void q3_serve_console(Q3Serve& serve, std::string_view line) { serve.serve_console(line); }

bool q3_serve_rules_take(Q3Serve& serve, std::string_view line) {
  if (!serve.running || !serve.game->module) return false;
  std::vector<std::string> owned;
  ge::gen3::line_words(line, owned);
  if (owned.empty() || !sv::q3_mod_console(*serve.game, words_of(owned))) return false;
  serve.serve_carry();
  serve.serve_run_console();
  return true;
}

bool q3_serve_view(Q3Serve& serve, int slot, Q3View& view) { return serve.serve_view(slot, view); }

void q3_serve_frame(Q3Serve& serve, int64_t now_us) { serve.serve_frame(now_us); }

}  // namespace shooters_edge::net
