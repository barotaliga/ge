// The lobby's console: the engine's lobby words and hosting settings (server/listen_console.hpp)
// run on the window's listen server, and the lobby's keys; and `sv_packrules`, which rules a
// mission pack plays on.
//
// ge:summary The lobby's console commands and settings: ready, break, team, start, addbot
// ge:keywords cl_bots lobby console add_lobby_commands lobby_keys sv_lobby sv_countdown
// ge:keywords sv_minplayers warmup sv_port sv_maxclients listen-server hosting sv_login
// ge:keywords sv_accountmaster sv_packrules mission-pack-rules
// ge:skill shooter console
// ge:test tests/shooters_edge_lobby_test.cpp
#include "shooters_edge/client/listen/lobby_console.hpp"

#include <string>

#include "server/listen_console.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::client {

void add_lobby_commands(ge::console::Console& con, Listen& l, const LobbyElsewhere& elsewhere) {
  ge::server::add_lobby_words(con, [&l, elsewhere](const std::string& line) {
    if (!elsewhere || !elsewhere(line)) listen_lobby(l, line);
  });
  ge::server::add_listen_cvars(con.cvars(), {.lobby = l.opt.lobby,
                                             .lobby_settings = l.opt.lobby_settings,
                                             .port = l.opt.port,
                                             .maxclients = l.opt.maxclients,
                                             .login = l.opt.login,
                                             .hostname = l.opt.hostname,
                                             .password = l.opt.password,
                                             .open_port = l.opt.open_port,
                                             .gateway = l.opt.gateway,
                                             .masters = l.opt.masters,
                                             .rendezvous = l.opt.rendezvous,
                                             .visibility = l.opt.visibility});
  // The window's own: the bots a match it hosts starts beside the player, each a `sebot` child
  // (client/listen/bot_children.hpp), whether the window hosts the match or starts a server for it.
  con.cvars().bind({.name = "cl_bots",
                    .fallback = "0",
                    .flags = ge::console::kArchive,
                    .help = "How many bots join a match you host when it opens, each one a sebot "
                            "beside the game; takes effect with the next map.",
                    .kind = ge::console::CvarKind::integer,
                    .min = 0,
                    .max = 31,
                    .values = "0: none (the default); 1..31: that many bots"},
                   &l.opt.bots);
  con.cvars().bind({.name = "sv_packrules",
                    .fallback = "0",
                    .help = shooters_edge::server::kPackRulesHelp,
                    .kind = ge::console::CvarKind::boolean,
                    .values = shooters_edge::server::kPackRulesValues,
                    .related = "fs_game"},
                   &l.opt.pack_rules);
}

std::vector<uint16_t> lobby_taken_keys(const Listen& l) {
  std::vector<uint16_t> out;
  const sv::Lobby* seats = listen_seats(l);
  if (seats == nullptr || seats->phase == sv::LobbyPhase::match) return out;
  // Their HID usages (platform/window.hpp's Key): F1, F2, F4; F5, F6, ENTER.
  for (const uint16_t k : {uint16_t{58}, uint16_t{59}, uint16_t{61}}) out.push_back(k);
  if (on_lobby_screen(l))
    for (const uint16_t k : {uint16_t{62}, uint16_t{63}, uint16_t{40}}) out.push_back(k);
  return out;
}

void lobby_keys(Listen& l, const LobbyKeys& k, const LobbyElsewhere& elsewhere) {
  const auto word = [&](const char* line) {
    if ((!elsewhere || !elsewhere(line)) && listen_seats(l) != nullptr) listen_lobby(l, line);
  };
  if (k.f1) word("toggleready");
  if (k.f2) word("team switch");
  if (k.f4) word("togglewarmup");
  if (!l.room || !on_lobby_screen(l))
    return;  // the rest are the lobby's screen's: on the map they are the game's keys
  if (k.f5) word("addbot");  // a sebot beside the game where it plays one; else a companion
  if (k.f6) word("removebot");
  if (k.enter) listen_lobby(l, "start");
}

}  // namespace shooters_edge::client
