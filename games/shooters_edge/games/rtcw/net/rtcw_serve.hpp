// RETURN TO CASTLE WOLFENSTEIN SERVED: the game's rules (server/rtcw_game_rules.hpp) behind the
// kit's served match (gen3/serve.hpp) on a transport, one type per release. The kit does the
// server's whole round (levels and their baselines, frames, what each client is sent, restarts,
// the menu's pause); this file hands it the rules' calls, the release's pick rules and a host.
//
// THE PATTERN FOR A GAME ON THE KIT'S SERVED MATCH. A game writes its rules over its own state, a
// host that puts the kit's server end on a transport, and one type deriving from `Serve` whose
// calls are each a line onto the rules; it instantiates the kit's templates once
// (rtcw_serve.cpp, with gen3/serve_impl.hpp). Program entry points are the kit's own
// (`serve_level`, `serve_frame`, `serve_view`), called on the type.
//
// - **The host** (`RtcwHost`): the shared host (net/gen3_host.hpp) on the release's end game: the
//   server end on a socket, every datagram read each pass, the engine's native link offered beside
//   the classic wire as `sv_protocol` says (`config.host.protocol`).
// - **What a client is sent**: the release's flags (rtcw_pick.hpp). The campaign's release sends
//   a player's own body and an entity's event of this frame though unseen: its server takes only
//   the player on this machine, which is when the game does so.
// - **A level** (`rtcw_serve_level`): the map's name, entity text, collision and visibility; in
//   single player also its two script files.
//
// ge:summary Return to Castle Wolfenstein served: its rules behind the kit's served match, a host
// ge:summary on a transport, each release's pick rules
// ge:keywords rtcw serve served-match host rules-calls pick-rules unseen level frame
// ge:keywords rtcw_serve_open rtcw_serve_level
// ge:skill net shooter gen3
// ge:test tests/rtcw_serve_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"
#include "gen3/pick.hpp"
#include "gen3/serve.hpp"
#include "net/transport.hpp"
#include "replay/commands.hpp"
#include "server/match.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_net.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_bots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_pick.hpp"
#include "shooters_edge/net/gen3_host.hpp"
#include "shooters_edge/net/gen3_voice.hpp"

namespace shooters_edge::net {

// The shared host: the server end on a socket, with the engine's native link beside the classic
// wire as sv_protocol says.
template <RtcwRelease kRelease>
using RtcwHost = Gen3Host<RtcwEndGame<kRelease>>;

// What the numbers of a command kept for a recording mean (`rules_move`): its eight buttons, then
// its eight weapon buttons, and the weapons from number 1 on.
inline constexpr const char* kRtcwCommandButtons =
    "attack talk use_holdable gesture walking sprint activate any attack2 zoom quick_grenade "
    "reload lean_left lean_right drop";
inline constexpr const char* kRtcwCommandWeapons =
    "knife luger mp40 mauser fg42 grenade panzerfaust venom flamethrower tesla speargun knife2 "
    "colt thompson garand bar pineapple rocket_launcher sniper_rifle snooper_scope venom_full "
    "speargun_co2 fg42_scope bar2 sten medic_syringe ammo artillery silencer akimbo cross "
    "dynamite dynamite2 prox monster_attack1 monster_attack2 monster_attack3 smoke_trail "
    "gauntlet sniper mortar very_big_explosion medkit pliers smoke_grenade "
    "binoculars";

struct RtcwServeConfig {
  Gen3HostConfig host;
  server::RtcwRulesSettings rules;  // max_clients is taken from host.server
  int32_t frame_ms = 50;            // the rules' step: twenty a second
  uint32_t seed = 1;
  std::string host_name = "Shooter's Edge";
  std::string keywords, version;
  std::string password;  // what a client from another machine must bring to be let in ("": nothing)
  std::string ruleset;   // multiplayer: sv_ruleset, what everyone keeps to ("": any)
  // Multiplayer: the operator's registry, whose values the match then plays by in place of the
  // numbers in `rules` (rtcw_match_settings.hpp); it must outlive the server. Null: `rules` alone.
  ge::console::Cvars* settings = nullptr;
};

template <RtcwRelease kRelease>
struct RtcwServe
    : ge::gen3::Serve<RtcwServe<kRelease>, RtcwEndGame<kRelease>, server::RtcwClientText> {
  using Entity = ge::classic::RtcwEntityState;
  using Player = ge::classic::RtcwPlayerState;

  RtcwServeConfig config;
  RtcwHost<kRelease> host;
  server::RtcwGameRules rules;
  server::RtcwCollide collide;
  std::vector<std::string> settings_told;  // what the players know the settings to be
  std::string physics_told;                // and whose movement they were last told of
  // Multiplayer: the server's own players (null: none has been let in yet).
  std::unique_ptr<server::RtcwMatchBots> bots;
  Gen3VoiceDesk
      voice;  // multiplayer: who talks to whom (off in the campaign, which has no setting)
  // Multiplayer, set by the host while another map follows: a match whose end has been shown
  // asks once for `vstr nextmap` (in `asked`) where it would start again on the same map.
  bool goes_on = false;
  // Single player: the save a level is being resumed from, and what refusals call it.
  std::span<const uint8_t> resume_from;
  std::string resume_name;
  // Single player: how the level is to be left, once it is (rtcw_serve_passage takes it), and the
  // last save of it, which a failure and a death go back to.
  server::RtcwLeaveNow leaves = server::RtcwLeaveNow::kNothing;
  std::vector<uint8_t> last_save;
  std::vector<server::RtcwOwnSave> saves;  // what the level saved of itself, for the host to keep

  static constexpr ge::gen3::PickRules kPick =
      server::rtcw_pick_rules(kRelease == RtcwRelease::kSingle);

  // The rules' calls (gen3/serve.hpp names each), grouped by what they answer.
  // Entities and sight: the game state read straight off `rules.game`.
  int rules_entity_max() const { return ge::classic::kRtcwMaxEntities; }
  int rules_entity_count() const { return rules.entity_count; }
  Entity& rules_state(int n) { return rules.game.ents[size_t(n)].s; }
  const Entity& rules_state(int n) const { return rules.game.ents[size_t(n)].s; }
  bool rules_linked(int n) const { return rules.game.ents[size_t(n)].r.linked; }
  int32_t rules_link_count(int n) const { return rules.game.ents[size_t(n)].r.link_count; }
  void rules_bounds(int n, ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi) const;
  ge::gen3::PickEnt rules_pick(int n) const;
  // As the client is sent it: the heat of a weapon that has none is no number at all, of which the
  // wire carries the low byte.
  Player rules_player(int slot) const {
    Player sent = rules.game.clients[size_t(slot)];
    sent.weapon_heat &= 0xff;
    return sent;
  }
  ge::gen3::PickEye rules_eye(const Player& player) const;
  std::vector<server::RtcwDoor>& rules_doors() { return rules.doors; }
  // The campaign's release sends a body it cannot see (its own, an event of this frame): not drawn.
  void rules_unseen(Entity& copy) { copy.flags |= ge::classic::kRtcwFlagNoDraw; }

  // A level and its clock.
  void rules_start(bool restart, uint32_t seed, const std::string& server_info);
  void rules_frame(int32_t level_ms);
  void rules_end();
  bool rules_restore(int32_t& level_ms);
  ge::server::LobbyPhase rules_phase() const;
  bool rules_warmup_opens() const { return false; }
  void rules_warmup_until(int32_t level_ms);

  // Seats: a client's way in, its commands and words, its way out.
  int rules_seats() const;
  bool rules_has(int slot) const;
  std::string rules_connect(int slot, std::string info, bool first);
  void rules_begin(int slot, ge::gen3::ServeBegin how);
  void rules_move(int slot, const ge::classic::RtcwCommand& cmd,
                  std::vector<ge::replay::PlayerCommand>& kept);
  void rules_words(int slot, const std::vector<std::string_view>& words);
  void rules_tail(int slot, std::string_view parts);
  void rules_info(int slot, std::string info);
  void rules_gone(int slot);
  void rules_forget(int slot);
  int32_t rules_score(int slot) const { return rules.game.clients[size_t(slot)].persistant[0]; }
  const std::string& rules_name(int slot) const { return rules.seats[size_t(slot)].name; }
  void rules_set_ping(int slot, int32_t ms) { rules.seats[size_t(slot)].ping = ms; }
  bool rules_no_info(int slot) const;
  // Multiplayer: the player `slot` watches through his eyes; -1: he plays, flies free or waits.
  int rules_watches(int slot) const;
  // The bots' commands are among the clients' already.
  std::span<const ge::replay::PlayerCommand> rules_more_commands() const { return {}; }

  // Words the rules hand out: numbered texts, lines to clients, the console.
  std::vector<int32_t>& rules_changed() { return rules.texts_changed; }
  const std::string& rules_text(int32_t n) const { return rules.texts[size_t(n)]; }
  std::vector<server::RtcwClientText>& rules_out() { return rules.out; }
  void rules_out_read() {}
  std::vector<server::RtcwClientText>& rules_drops() { return rules.drops; }
  std::string& rules_printed() { return rules.printed; }
  std::string& rules_fault() { return rules.fault; }
  bool rules_console(const std::vector<std::string_view>& words);
  std::vector<std::string>& rules_console_lines() { return rules.console; }
  // A setting's name and its new value, as a vote asks for it.
  bool rules_console_line(const std::string& line, const std::vector<std::string>& words);
  void rules_info_pairs(std::string& info) const;
  void rules_system_pairs(std::string& info) const;

  // The host the kit's round runs on.
  ge::gen3::ServerEnd<RtcwEndGame<kRelease>>& serve_end() { return host.end; }
  const ge::gen3::ServerEnd<RtcwEndGame<kRelease>>& serve_end() const { return host.end; }
  std::function<std::string(int, const std::string&)>& serve_admit() { return host.admit; }
  void pump_in(int64_t now_us);
  void pump_out(int64_t now_us);
};

using RtcwSpServe = RtcwServe<RtcwRelease::kSingle>;
using RtcwMpServe = RtcwServe<RtcwRelease::kMulti>;

// The server end opened on `socket` with no level yet. False with `error` when it cannot be.
template <RtcwRelease kRelease>
bool rtcw_serve_open(RtcwServe<kRelease>& serve, ge::net::Transport& socket,
                     const RtcwServeConfig& config, std::string& error);
// Starts `map_name`: `entities` its entity text, `collide` the collision it is played through
// (it must outlive the level), `map` its visibility (null: everything is seen). The map's script
// files are `config.rules`' (single player). False with `serve.fault` when the rules cannot start.
template <RtcwRelease kRelease>
bool rtcw_serve_level(RtcwServe<kRelease>& serve, std::string_view map_name,
                      std::string_view entities, const server::RtcwCollide& collide,
                      const ge::bsp::Map* map);
// What a client from another machine must have to be let in from now on ("": nothing).
template <RtcwRelease kRelease>
void rtcw_serve_password(RtcwServe<kRelease>& serve, const std::string& password);
// Multiplayer, on a level started: the bots walk over `aas`, those already in come along.
template <RtcwRelease kRelease>
void rtcw_serve_bot_map(RtcwServe<kRelease>& serve, std::unique_ptr<ge::gen3::Aas> aas);
// A bot in the last free seat; its slot, or -1 when none is free or the rules refuse.
template <RtcwRelease kRelease>
int rtcw_serve_bot_joins(RtcwServe<kRelease>& serve, const server::RtcwBotJoin& how);
// The bot in `slot` lets its seat go; false when none sits there.
bool rtcw_serve_bot_leaves(RtcwMpServe& serve, int slot);

// The level saved in `save` (rtcw_save.hpp; `name` is what refusals call it) started and the save
// read over it: `config.rules` holds the files of the save's map, `rtcw_save_head` says which. It
// stands still until its player is in. False with `serve.fault`.
bool rtcw_serve_saved(RtcwSpServe& serve, std::span<const uint8_t> save, std::string_view name,
                      std::string_view entities, const server::RtcwCollide& collide,
                      const ge::bsp::Map* map);

// Where a single player level leads, asked after each `serve_frame`.
struct RtcwServePassage {
  // `kNextMap`: the host reads the files of `map` into `rules.set` and calls `rtcw_serve_level`;
  // what the player carries is in `rules.set` already. `kCredits`: the game is over.
  server::RtcwLeaveNow how = server::RtcwLeaveNow::kNothing;
  std::string map;
};
// A failure or a death is answered here: the level goes back to its last save by itself, or, when
// it has none, starts again. `serve.fault` says why when it could not.
RtcwServePassage rtcw_serve_passage(RtcwSpServe& serve);

}  // namespace shooters_edge::net
