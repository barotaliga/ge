// Return to Castle Wolfenstein served (rtcw_serve.hpp): the rules' calls the kit's served match
// makes, the host on a socket, both releases instantiated.
//
// ge:summary Return to Castle Wolfenstein served: the rules' calls, the host, both releases
// ge:keywords rtcw serve rules-calls host pick level frame
// ge:skill net shooter gen3
// ge:test tests/rtcw_serve_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"
#include "shooters_edge/classic/match_log.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_move.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "gen3/serve_impl.hpp"
#include "server/admission.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_arms.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_gate.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_log.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_settings.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_stage.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_opening.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_save.hpp"
#include "shooters_edge/server/match_rules.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using ge::gen3::serve_pair;

template <RtcwRelease R>
void RtcwServe<R>::rules_start(bool restart, uint32_t seed, const std::string& server_info) {
  if (!restart) rules.rounds = {};
  if (this->config.settings) sv::rtcw_match_settings_start(*this->config.settings, settings_told);
  const std::vector<std::string> before = std::exchange(rules.texts, {});
  sv::rtcw_rules_start(rules, this->entities, collide, this->time, seed);
  // Without the rules' own name here the original release's client leaves as it loads.
  constexpr int32_t kTextTrack = 2, kTextPlace = 3, kTextRules = 12;
  if (!rules.game.single()) {
    sv::rtcw_set_text(rules, kTextRules, "RTCW-MP");
    sv::rtcw_set_text(rules, kTextTrack, rules.level.music);
    sv::rtcw_set_text(rules, kTextPlace, rules.level.message);
  }
  sv::rtcw_match_logs(rules, gc::kLogRule);
  sv::rtcw_match_logs(rules, gc::log_begins(server_info));
  if (!restart) return;
  // The players stay: they are told what the level said before and says no more or otherwise.
  for (size_t n = 0; n < std::min(before.size(), rules.texts.size()); ++n)
    if (before[n] != rules.texts[n]) rules.texts_changed.push_back(int32_t(n));
}
template <RtcwRelease R>
void RtcwServe<R>::rules_end() {
  sv::rtcw_rules_end(rules);
}
template <RtcwRelease R>
void RtcwServe<R>::rules_frame(int32_t level_ms) {
  // A level read from a save waits for its player: its clock stands meanwhile.
  if (rules.held)
    this->time = rules.game.level_time;
  else
    sv::rtcw_rules_frame(rules, level_ms);
  // Another game's movement from this frame on: the players' windows are told before they move.
  if (rules.set.physics != physics_told) {
    physics_told = rules.set.physics;
    this->serve_settings_told();
  }
  if (this->config.settings)
    sv::rtcw_match_settings_tell(*this->config.settings, settings_told, rules.out);
  // Voice switched on or off: the windows are told, and agree to it or let it go.
  if (voice.told != voice.set.on) {
    voice.told = voice.set.on;
    this->serve_settings_told();
  }
  if (rules.campaign.leave != sv::RtcwLeaveNow::kNothing) leaves = rules.campaign.leave;
  for (sv::RtcwOwnSave& s : std::exchange(rules.saves, {})) {
    if (s.slot == sv::kRtcwSaveCurrent) last_save = s.bytes;
    saves.push_back(std::move(s));
  }
  // A round whose end has been shown makes room for the next, on the same map; a warmup's end too.
  if (rules.match.round.over && this->restart_at == 0) {
    // A stopwatch's first half is followed by its second on the same map, whatever comes after.
    const bool done = rules.match.round.shown_ms != 0 && !rules.rounds.second;
    if (goes_on && done) {
      goes_on = false;
      rules.console.emplace_back("vstr nextmap");
    } else {
      this->restart_at = level_ms;
    }
  }
  if (!bots) return;
  std::vector<sv::RtcwBotCommand> thought;
  sv::rtcw_match_bots_think(rules, *bots, thought);
  for (const sv::RtcwBotCommand& c : thought) rules_move(c.slot, c.command, this->commands);
}
template <RtcwRelease R>
int RtcwServe<R>::rules_seats() const {
  return rules.set.max_clients;
}
template <RtcwRelease R>
bool RtcwServe<R>::rules_has(int slot) const {
  return size_t(slot) < rules.seats.size() &&
         rules.seats[size_t(slot)].state != sv::RtcwSeatState::kEmpty;
}
template <RtcwRelease R>
void RtcwServe<R>::rules_forget(int slot) {
  rules.seats[size_t(slot)].state = sv::RtcwSeatState::kEmpty;
}
template <RtcwRelease R>
std::string RtcwServe<R>::rules_connect(int slot, std::string info, bool first) {
  if constexpr (R == RtcwRelease::kSingle) {
    return sv::rtcw_rules_connect(rules, slot, std::move(info), first);
  } else {
    const ge::net::Address& from = host.end.slots[size_t(slot)].address;
    const bool at_home = ge::gen3::this_machine(from);
    std::string why = sv::rtcw_match_refusal(
        rules, at_home ? std::string() : ge::net::to_string(from), info, first);
    // A competition server's ruleset. A watcher takes a side without connecting again, so everyone
    // who comes in keeps to it.
    if (first && why.empty())
      why = ge::server::ruleset_refusal(
          this->config.ruleset, ge::gen3::info_get(info, gc::ruleset_info_key(true)), false);
    if (why.empty()) why = sv::rtcw_rules_connect(rules, slot, std::move(info), first);
    if (why.empty()) rules.match.players[size_t(slot)].at_home = at_home;
    if (first) voice.left(slot);
    return why;
  }
}
template <RtcwRelease R>
void RtcwServe<R>::rules_begin(int slot, ge::gen3::ServeBegin how) {
  if (how == ge::gen3::ServeBegin::resumed)
    sv::rtcw_rules_resume(rules, slot);
  else
    sv::rtcw_rules_begin(rules, slot);
  // The client's first message may still carry its last moves of the level before, whose clock ran
  // further than this one's: the moves to come are not measured against those.
  this->serve_end().slots[size_t(slot)].last_move.server_time = 0;
}
template <RtcwRelease R>
bool RtcwServe<R>::rules_restore(int32_t& level_ms) {
  if (!sv::rtcw_load(rules, resume_from, resume_name, rules.fault)) return false;
  level_ms = rules.game.level_time;
  // The doors open in the save: a leaf standing open no longer tells which areas it parts.
  if (rules.game.sight.map.map != nullptr) this->sight = rules.game.sight.map;
  // The saved player's seat is his who joins: nobody sits in it yet, and none leaves it first.
  rules_forget(0);
  return true;
}

// The command run now, and kept as a recording's commands track holds it.
template <RtcwRelease R>
void RtcwServe<R>::rules_move(int slot, const gc::RtcwCommand& cmd,
                              std::vector<ge::replay::PlayerCommand>& kept) {
  const int32_t before = rules.seats[size_t(slot)].last.server_time;
  const int32_t events = rules.game.clients[size_t(slot)].event_sequence;
  sv::rtcw_rules_move(rules, slot, cmd);
  ge::replay::PlayerCommand c;
  c.player = uint32_t(slot);
  c.msec = before <= 0 ? 0u : uint32_t(std::clamp(cmd.server_time - before, 0, 1000));
  c.buttons = cmd.buttons | uint32_t(cmd.weapon_buttons) << 8;
  for (int k = 0; k < 3; ++k) c.view[k] = float(cmd.angles[k] & 65535) * 360.0f / 65536.0f;
  c.move[0] = cmd.forward_move;
  c.move[1] = cmd.right_move;
  c.move[2] = cmd.up_move;
  c.select = cmd.weapon;
  const int32_t weapon = rules.game.clients[size_t(slot)].weapon;
  c.weapon = weapon > 0 ? uint32_t(weapon) : 0u;
  if (sv::rtcw_fired_since(rules, slot, events)) c.fired = c.weapon;
  kept.push_back(c);
}

template <RtcwRelease R>
void RtcwServe<R>::rules_words(int slot, const std::vector<std::string_view>& words) {
  const std::string& info = host.end.slots[size_t(slot)].info;
  if (!gen3_voice_words(voice, info, slot, words, rules_seats()))
    sv::rtcw_rules_typed(rules, slot, words);
}
// What he says goes where he aims it: everyone, his side, those who stand near, or one player. The
// fallen who wait are still of their side, and stand where they fell.
template <RtcwRelease R>
void RtcwServe<R>::rules_tail(int slot, std::string_view parts) {
  const auto pair = [this](int from, int to) {
    const int32_t talks = rules.seats[size_t(from)].team, hears = rules.seats[size_t(to)].team;
    const auto& clients = rules.game.clients;
    Gen3VoicePair out;
    out.near_by =
        gen3_voice_near(voice.set, clients[size_t(from)].origin, clients[size_t(to)].origin);
    out.talk.same_team = talks == hears;
    out.talk.talker_spectator = talks == sv::kRtcwTeamSpectator;
    out.talk.listener_spectator = hears == sv::kRtcwTeamSpectator;
    return out;
  };
  const auto* const bytes = reinterpret_cast<const uint8_t*>(parts.data());
  gen3_voice_relay(voice, host.end, slot, std::span(bytes, parts.size()), pair);
}
template <RtcwRelease R>
void RtcwServe<R>::rules_info(int slot, std::string info) {
  sv::rtcw_rules_info(rules, slot, std::move(info));
}
template <RtcwRelease R>
void RtcwServe<R>::rules_gone(int slot) {
  sv::rtcw_rules_gone(rules, slot);
}
template <RtcwRelease R>
bool RtcwServe<R>::rules_console(const std::vector<std::string_view>& words) {
  return rules.game.single() ? sv::rtcw_save_ordered(rules, words)
                             : sv::rtcw_match_ordered(rules, words);
}
template <RtcwRelease R>
bool RtcwServe<R>::rules_console_line(const std::string& /*line*/,
                                      const std::vector<std::string>& words) {
  if (!this->config.settings || words.size() != 2) return false;
  ge::console::Cvar* setting = this->config.settings->find(words[0]);
  if (!setting) return false;
  this->config.settings->set(*setting, words[1], ge::console::Source::local);
  return true;
}
template <RtcwRelease R>
void RtcwServe<R>::rules_warmup_until(int32_t level_ms) {
  constexpr int32_t kTextCount = 5;
  if (!rules.game.single()) sv::rtcw_set_text(rules, kTextCount, std::to_string(level_ms));
}
template <RtcwRelease R>
ge::server::LobbyPhase RtcwServe<R>::rules_phase() const {
  using ge::server::LobbyPhase;
  if (sv::rtcw_match_fought(rules)) return LobbyPhase::match;
  switch (rules.rounds.stage) {
    case sv::RtcwStage::kCounting:
      return LobbyPhase::countdown;
    case sv::RtcwStage::kShown:
      return LobbyPhase::intermission;
    default:
      return LobbyPhase::warmup;
  }
}

template <RtcwRelease R>
void RtcwServe<R>::rules_bounds(int n, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi) const {
  lo = rules.game.ents[size_t(n)].r.absmin;
  hi = rules.game.ents[size_t(n)].r.absmax;
}
template <RtcwRelease R>
ge::gen3::PickEnt RtcwServe<R>::rules_pick(int n) const {
  return sv::rtcw_pick_ent(rules.game.ents[size_t(n)], rules.game.level_time);
}
template <RtcwRelease R>
ge::gen3::PickEye RtcwServe<R>::rules_eye(const Player& player) const {
  ge::gen3::PickEye eye;
  eye.self = player.client;
  eye.at = sv::rtcw_eye(player);
  eye.camera = (rules.game.ents[size_t(player.client)].s.flags & gc::kRtcwFlagViewingCamera) != 0;
  return eye;
}

// The rules' settings, as a browser is told them.
template <RtcwRelease R>
void RtcwServe<R>::rules_info_pairs(std::string& info) const {
  serve_pair(info, "g_gametype", std::to_string(rules.set.game_type));
  serve_pair(info, "sv_maxclients", std::to_string(rules.set.max_clients));
  serve_pair(info, "protocol", std::to_string(gc::rtcw_protocol(R)));
  serve_pair(info, "g_gameskill", std::to_string(rules.set.skill));
  if (this->config.settings) sv::rtcw_match_settings_show(*this->config.settings, info);
  // The clock and the waves are the map's own where its script sets them: what is played counts.
  if (this->running && !rules.game.single()) {
    const double minutes = rules.match.round.limit_minutes;
    const bool whole = minutes == std::floor(minutes);
    ge::gen3::packet_info_set(info, "timelimit",
                              whole ? std::to_string(int64_t(minutes)) : std::to_string(minutes));
    ge::gen3::packet_info_set(info, "g_redlimbotime", std::to_string(rules.match.wave_ms[0]));
    ge::gen3::packet_info_set(info, "g_bluelimbotime", std::to_string(rules.match.wave_ms[1]));
  }
  if (voice.set.on) serve_pair(info, kGen3ExtKey, std::to_string(kGeVoice));
  if (sv::rtcw_match_asks_password(rules.set)) serve_pair(info, "g_needpass", "1");
  if (!this->config.ruleset.empty()) serve_pair(info, "ruleset", this->config.ruleset);
  serve_pair(info, "gamename", "main");
  // Another game's map, or its things in a match: a client of ours opens that game's files for
  // them (client/remix/remix.hpp).
  const bool ours = rules.set.items_look == "se";
  const bool match = !rules.game.single();
  const bool worn = match && gc::rtcw_worn(rules.set.wear, R) != nullptr;
  const bool moves = match && gc::rtcw_worn_move(rules.set.physics) != nullptr;
  const bool shaped = match && ge::shooter::body_boxes(rules.set.body) != nullptr;
  const bool hooks = match && rules.flag.hooks, techs = rules.flag.techs;
  if (rules.set.foreign || ours || worn || moves || shaped || hooks || techs)
    serve_pair(info, "cr_enabled", "1");
  if (worn) serve_pair(info, "cr_items", rules.set.wear);
  if (moves) serve_pair(info, "cr_physics", rules.set.physics);
  if (shaped) serve_pair(info, "cr_player_collision", rules.set.body);
  if (hooks) serve_pair(info, "cr_grapple", rules.set.grapple);
  if (techs) serve_pair(info, "cr_techs", rules.set.techs);
  if (ours) serve_pair(info, "cr_items_look", rules.set.items_look);
  serve_pair(info, "status", sv::phase_status(this->serve_phase()));
}
template <RtcwRelease R>
void RtcwServe<R>::rules_system_pairs(std::string& info) const {
  serve_pair(info, "sv_cheats", rules.set.cheats ? "1" : "0");
  if (gc::rtcw_worn(rules.set.wear, R) != nullptr) serve_pair(info, "sv_wear", rules.set.wear);
  if (gc::rtcw_worn_move(rules.set.physics) != nullptr)
    serve_pair(info, "sv_physics", rules.set.physics);
  if (ge::shooter::body_boxes(rules.set.body) != nullptr)
    serve_pair(info, "sv_body", rules.set.body);
  if (rules.game.single() && !rules.set.monsters.empty()) {
    serve_pair(info, "sv_monsters", rules.set.monsters);
    if (!rules.set.monsters_match) serve_pair(info, "cr_monsters_match", "0");
  }
  if constexpr (R == RtcwRelease::kMulti) {
    serve_pair(info, "pmove_fixed", rules.set.cuts_moves ? "1" : "0");
    serve_pair(info, "pmove_msec", std::to_string(rules.set.step_ms));
    // The mod's folder, which a player's program changes to.
    if (const std::string& mod = host.end.game_folder; !mod.empty())
      serve_pair(info, "fs_game", mod);
  }
  // What the notebook's reports and marks go by.
  if constexpr (R == RtcwRelease::kSingle) {
    serve_pair(info, "g_enableBreath", rules.set.breath);
    constexpr int kObjectivesShown = 8;
    if (const std::string episode = sv::rtcw_episode(rules); !episode.empty())
      serve_pair(info, "g_episode", episode);
    for (int n = 1; n <= kObjectivesShown; ++n)
      if ((rules.campaign.mission.met >> (n - 1) & 1U) != 0)
        serve_pair(info, "g_objective" + std::to_string(n), "1");
  }
}
template <RtcwRelease R>
bool RtcwServe<R>::rules_no_info(int slot) const {
  return slot < rules.set.max_clients &&
         (rules.game.ents[size_t(slot)].r.sv_flags & sv::kRtcwSvNoServerInfo) != 0;
}

template <RtcwRelease R>
int RtcwServe<R>::rules_watches(int slot) const {
  if constexpr (R == RtcwRelease::kSingle)
    return -1;  // one player, and nobody else to watch
  else
    return size_t(slot) < rules.match.players.size() ? rules.match.players[size_t(slot)].follows
                                                     : -1;
}

// Every datagram that came read by the server end through the host, then its timers.
template <RtcwRelease R>
void RtcwServe<R>::pump_in(int64_t now_us) {
  gen3_host_frame(host, now_us);
}
template <RtcwRelease R>
void RtcwServe<R>::pump_out(int64_t now_us) {
  gen3_host_flush(host, now_us);
}

template <RtcwRelease R>
bool rtcw_serve_open(RtcwServe<R>& serve, ge::net::Transport& socket, const RtcwServeConfig& config,
                     std::string& error) {
  const int max_clients = config.host.server.max_clients;
  if (max_clients < 1 || max_clients > kRtcwMaxClients) {
    error = "a server takes 1 to " + std::to_string(kRtcwMaxClients) + " players";
    return false;
  }
  serve.config = config;
  serve.rules.set = config.rules;
  serve.rules.set.release = R;
  serve.rules.set.max_clients = max_clients;
  if (config.settings && R == RtcwRelease::kMulti)
    sv::rtcw_match_settings_add(*config.settings, serve.rules.set);
  if (!config.password.empty()) rtcw_serve_password(serve, config.password);
  if (!gen3_host_open(serve.host, socket, config.host, error)) return false;
  // A level's player is the server's own: he floods nobody. A scene tells where its camera is every
  // frame, and what he says between two of those (the briefing is up, the scene is to be skipped)
  // has to arrive.
  if (R == RtcwRelease::kSingle) serve.host.end.config.flood_protect = false;
  if (R == RtcwRelease::kMulti) {
    // Picking a side, a place, asking for the scores or the menu opened over a match played alone
    // is taken however fast it comes.
    serve.host.end.config.words = {.gap_ms = 800,
                                   .free = {"team", "setspawnpt", "score", "menupause"},
                                   .free_starts_wait = false};
    gen3_voice_paced(serve.host.end.config.words);
    // Marked so a client puts the name and the reason in its own language apart.
    serve.host.end.leave_line = [](std::string_view name, std::string_view reason) {
      return "[lof]" + std::string(name) + "^7 [lon]" + std::string(reason) + "\n";
    };
  }
  serve.serve_open(gc::kRtcwMaxEntities, kRtcwMaxClients);
  return true;
}

template <RtcwRelease R>
void rtcw_serve_password(RtcwServe<R>& serve, const std::string& password) {
  serve.config.password = serve.rules.set.password = password;
  if (!serve.config.settings) return;
  if (ge::console::Cvar* kept = serve.config.settings->find("g_password"))
    serve.config.settings->set(*kept, password, ge::console::Source::code);
}

template <RtcwRelease R>
bool rtcw_serve_level(RtcwServe<R>& serve, std::string_view map_name, std::string_view entities,
                      const server::RtcwCollide& collide, const ge::bsp::Map* map) {
  serve.collide = collide;
  serve.leaves = server::RtcwLeaveNow::kNothing;
  serve.last_save.clear();
  serve.rules.set.map_name = std::string(map_name);
  return serve.serve_level(map_name, entities, map);
}

template <RtcwRelease R>
void rtcw_serve_bot_map(RtcwServe<R>& serve, std::unique_ptr<ge::gen3::Aas> aas) {
  if (!serve.bots) serve.bots = std::make_unique<sv::RtcwMatchBots>();
  sv::rtcw_match_bots_level(*serve.bots, std::move(aas));
  serve.rejoin = [&serve](bool restart) {
    // Another level's bot map is no use: they stand until they are given this one's.
    if (!restart) sv::rtcw_match_bots_level(*serve.bots, nullptr);
    sv::rtcw_match_bots_rejoin(serve.rules, *serve.bots);
  };
}

template <RtcwRelease R>
int rtcw_serve_bot_joins(RtcwServe<R>& serve, const sv::RtcwBotJoin& how) {
  auto& slots = serve.host.end.slots;
  if (!serve.bots) return -1;
  for (int slot = int(std::min(slots.size(), serve.rules.seats.size())) - 1; slot >= 0; --slot) {
    if (slots[size_t(slot)].state != ge::gen3::SlotState::free || serve.rules_has(slot)) continue;
    if (!sv::rtcw_match_bot_joins(serve.rules, *serve.bots, slot, how)) return -1;
    serve.host.end.bots |= uint64_t{1} << slot;
    return slot;
  }
  return -1;
}

bool rtcw_serve_bot_leaves(RtcwMpServe& serve, int slot) {
  if (!serve.bots || slot < 0 || size_t(slot) >= serve.bots->all.size() ||
      !serve.bots->all[size_t(slot)].in)
    return false;
  serve.bots->all[size_t(slot)] = {};
  std::vector<sv::RtcwMatchGone>& gone = serve.rules.match.gone;
  const size_t before = gone.size();
  serve.rules_gone(slot);
  if (gone.size() > before) gone.back().bot = true;
  serve.host.end.bots &= ~(uint64_t{1} << slot);
  return true;
}

template void rtcw_serve_password(RtcwSpServe&, const std::string&);
template void rtcw_serve_password(RtcwMpServe&, const std::string&);
template void rtcw_serve_bot_map(RtcwSpServe&, std::unique_ptr<ge::gen3::Aas>);
template void rtcw_serve_bot_map(RtcwMpServe&, std::unique_ptr<ge::gen3::Aas>);
template int rtcw_serve_bot_joins(RtcwSpServe&, const sv::RtcwBotJoin&);
template int rtcw_serve_bot_joins(RtcwMpServe&, const sv::RtcwBotJoin&);
bool rtcw_serve_saved(RtcwSpServe& serve, std::span<const uint8_t> save, std::string_view name,
                      std::string_view entities, const server::RtcwCollide& collide,
                      const ge::bsp::Map* map) {
  sv::RtcwSaveHead head;
  if (!sv::rtcw_save_head(save, name, head, serve.fault)) return false;
  serve.collide = collide;
  serve.leaves = sv::RtcwLeaveNow::kNothing;
  serve.last_save.assign(save.begin(), save.end());
  serve.rules.set.map_name = head.map;
  serve.rules.set.skill = head.skill;
  serve.resume_from = save;
  serve.resume_name = std::string(name);
  const bool ok = serve.serve_level_resumed(head.map, entities, map);
  serve.resume_from = {};
  return ok;
}

RtcwServePassage rtcw_serve_passage(RtcwSpServe& serve) {
  RtcwServePassage out;
  out.how = std::exchange(serve.leaves, sv::RtcwLeaveNow::kNothing);
  if (out.how == sv::RtcwLeaveNow::kNextMap) {
    out.map = serve.rules.campaign.mission.next_map;
    serve.rules.set.carried = serve.rules.campaign.carried;
  }
  if (out.how != sv::RtcwLeaveNow::kRestart) return out;
  const std::string entities = serve.entities;
  const std::vector<uint8_t> save = std::exchange(serve.last_save, {});
  if (save.empty())
    rtcw_serve_level(serve, std::string(serve.map_name), entities, serve.collide, serve.sight.map);
  else
    rtcw_serve_saved(serve, save, "the last save", entities, serve.collide, serve.sight.map);
  return out;
}

template struct RtcwServe<RtcwRelease::kSingle>;
template struct RtcwServe<RtcwRelease::kMulti>;
template bool rtcw_serve_open(RtcwSpServe&, ge::net::Transport&, const RtcwServeConfig&,
                              std::string&);
template bool rtcw_serve_open(RtcwMpServe&, ge::net::Transport&, const RtcwServeConfig&,
                              std::string&);
template bool rtcw_serve_level(RtcwSpServe&, std::string_view, std::string_view,
                               const server::RtcwCollide&, const ge::bsp::Map*);
template bool rtcw_serve_level(RtcwMpServe&, std::string_view, std::string_view,
                               const server::RtcwCollide&, const ge::bsp::Map*);

}  // namespace shooters_edge::net

template struct ge::gen3::Serve<shooters_edge::net::RtcwSpServe, shooters_edge::net::RtcwSpEndGame,
                                shooters_edge::server::RtcwClientText>;
template struct ge::gen3::Serve<shooters_edge::net::RtcwMpServe, shooters_edge::net::RtcwMpEndGame,
                                shooters_edge::server::RtcwClientText>;
