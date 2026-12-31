// Tests: the administrator's words on the classic endpoint (games/shooters_edge/net/
// qw_admin.hpp) over engine/net's simulated network: `users` and `status` list every seat by
// user id; `speedjump <id> on|off|<share>` grants one player the easy jump as the server-only
// `*speedjump` key every client sees, tells everyone and takes it back; a client cannot give it to
// itself in its connect; `aimhelp <name> on` grants the aim help, `users` shows it and a player
// who joins is told; a client asks `users` itself; and the remote console refuses without a
// password, refuses a wrong one, runs a right one's line (the words above, then the rules'
// console) and answers the scripted client's `client_rcon`.
//
// ge:summary Tests: users, status, the easy jump granted per player, rcon on the classic endpoint
// ge:keywords test users status speedjump grant rcon rcon_password qw_admin easy-jump
// ge:keywords aimhelp aim-help player-aids join-line
// ge:skill net shooter testing
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

#include "check.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "quakec/file.hpp"
#include "shooters_edge/games/q1/net/qw_admin.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_trial.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace cn = shooters_edge::net;
namespace gn = ge::net;
namespace sv = shooters_edge::server;

namespace {

// A served arena on a clean simulated network, a raw socket beside it and two scripted clients.
struct Rig {
  ge::quakec::Progs progs;
  std::unique_ptr<sv::QcServer> qc;
  sv::RulesRunner rules;  // over `qc`
  gn::SimNetwork net;
  gn::Transport st, raw, ct[2];
  cn::QwServer server;
  cn::QwClientEnd c[2];
  std::vector<uint8_t> maps[2];  // client i's maps/arena.bsp, none when empty
  int64_t now = 0;
  bool old_coords = false;  // bert's client cannot read float coordinates

  bool start(const cn::ServerConfig& cfg) {
    std::string error;
    if (!sv::build_test_mod(progs, error)) return false;
    sv::QcServerOptions so;
    so.loop.max_edicts = 1024;
    qc = sv::make_qc_server(progs, so, error);
    if (!qc) return false;
    sv::MapSpec map;
    map.name = "arena";
    map.models = sv::arena_models();
    map.entities = sv::kArenaEntities;
    if (!sv::load_map(*qc, map, error)) return false;
    gn::LinkConditions lan;
    gn::conditions_preset("lan", lan);
    net = gn::make_sim_network(1, lan);
    gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortServer));
    gn::open_sim_transport(raw, net, gn::sim_address(9, cn::kPortClient));
    rules = sv::qc_runner_over(*qc);
    return cn::qw_start(server, rules, st, cfg, error);
  }
  void frame() {
    now += 13000;
    gn::sim_advance(net, now);
    cn::qw_frame(server, now);
    for (cn::QwClientEnd& e : c)
      if (e.transport != nullptr) cn::client_tick(e, now);
  }
  void frames(int n) {
    for (int i = 0; i < n; i++) frame();
  }
  // Scripted client `i` started: anna (0), or bert (1) asking for the easy jump (cl_speedjump 1).
  void begin(int i) {
    gn::open_sim_transport(ct[i], net,
                           gn::sim_address(static_cast<uint32_t>(i + 1), cn::kPortClient));
    cn::ClientConfig cc;
    cc.name = i == 0 ? "anna" : "bert";
    cc.qport = static_cast<uint16_t>(100 + i);
    cc.seed = i + 1;
    cc.speedjump = i == 1;
    if (i == 1 && old_coords) cc.ask[cn::ExtFamily::x] &= ~cn::kXFloatCoords;
    if (!maps[i].empty())
      cc.read_file = [bsp = maps[i]](const std::string&, const std::string& path) {
        return path == "maps/arena.bsp" ? bsp : std::vector<uint8_t>{};
      };
    cn::client_start(c[i], ct[i], gn::sim_address(0, cn::kPortServer), cc,
                     static_cast<double>(now) / 1e6);
  }
  // Both scripted clients in play.
  bool play() {
    for (int i = 0; i < 2; i++) begin(i);
    frames(600);
    return c[0].stage == cn::ClientStage::active && c[1].stage == cn::ClientStage::active;
  }
  void oob(const std::string& text) {
    std::string d = "\xff\xff\xff\xff" + text;
    gn::transport_send(raw, gn::sim_address(0, cn::kPortServer),
                       reinterpret_cast<const uint8_t*>(d.data()), d.size(), now);
  }
  // Every out-of-band answer the raw socket got, the marker and the print's `n` stripped.
  std::vector<std::string> answers() {
    std::vector<std::string> out;
    frames(20);
    uint8_t buf[2048];
    gn::Address from;
    int n;
    while ((n = gn::transport_receive(raw, buf, sizeof buf, from, now)) >= 0) {
      const auto size = static_cast<size_t>(n);
      if (size > 5 && cn::is_out_of_band(buf, size))
        out.emplace_back(reinterpret_cast<const char*>(buf) + 5);
    }
    return out;
  }
  int id_of(int slot) const { return server.clients[slot].userid; }
  std::string admin(const std::string& line) {
    std::string out;
    CHECK(cn::qw_admin(server, line, out));
    return out;
  }
};

// A BSP of 15 lumps, lump i holding 10 + 7 i bytes of (i * 31 + k + salt) & 255.
std::vector<uint8_t> built_bsp(int salt) {
  std::vector<uint8_t> v(4 + 15 * 8, 0);
  const auto put32 = [&v](size_t at, uint32_t x) {
    for (size_t i = 0; i < 4; i++) v[at + i] = static_cast<uint8_t>(x >> (8 * i));
  };
  put32(0, 29);
  for (uint32_t i = 0; i < 15; i++) {
    const auto ofs = static_cast<uint32_t>(v.size());
    const uint32_t len = 10 + 7 * i;
    for (uint32_t k = 0; k < len; k++)
      v.push_back(static_cast<uint8_t>((i * 31 + k + static_cast<uint32_t>(salt)) & 255));
    put32(4 + 8 * i, ofs);
    put32(8 + 8 * i, len);
  }
  return v;
}

bool has(const std::string& text, const std::string& what) {
  return text.find(what) != std::string::npos;
}

bool any_has(const std::vector<std::string>& v, const std::string& what) {
  for (const std::string& s : v)
    if (has(s, what)) return true;
  return false;
}

}  // namespace

TEST(rules_that_keep_no_entities_of_this_wire_are_refused_not_served) {
  // Another game's rules keep their entities in their own state: the shared part holds none.
  sv::RulesCommon common;
  common.models = {"", "maps/other.bsp"};
  sv::RunnerCalls calls = {};
  calls.form = "other";
  const sv::RulesRunner rules(&calls, &common, &common);
  gn::LinkConditions lan;
  gn::conditions_preset("lan", lan);
  auto net = gn::make_sim_network(1, lan);
  gn::Transport st;
  gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortServer));
  cn::QwServer server;
  std::string error;
  CHECK(!cn::qw_start(server, rules, st, {}, error));
  CHECK_MSG(error.find("another game's") != std::string::npos, error);
}

TEST(users_and_status_list_every_seat_by_user_id) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  CHECK(rig.play());
  const std::string users = rig.admin("users");
  CHECK(has(users, std::to_string(rig.id_of(0)) + "     0 anna"));
  CHECK(has(users, "bert"));
  CHECK(has(users, "2 total users"));
  const std::string status = rig.admin("status");
  CHECK(has(status, "2 players, pm_speedjump 0"));
  CHECK(has(status, "anna"));
  // bert asked for the easy jump and the server allows nobody: used, not allowed; anna did not:
  // `-`. `users` shows the same column.
  for (const std::string& table : {status, users})
    for (size_t at = 0; at < table.size();) {
      const size_t end = table.find('\n', at);
      const std::string row = table.substr(at, end - at);
      if (has(row, "bert")) CHECK(has(row, "easy jump (not allowed, cl_speedjump 1)"));
      if (has(row, "anna")) CHECK(row.back() == '-');
      at = end + 1;
    }
  std::string out;
  CHECK(!cn::qw_admin(rig.server, "fraglimit 10", out));  // not an administrator's word
}

TEST(kick_removes_a_player_who_may_come_back) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  CHECK(rig.play());
  CHECK(has(rig.admin("kick"), "kick <id|name>"));
  CHECK(has(rig.admin("kick nobody"), "No player is called nobody."));
  CHECK(has(rig.admin("kick " + std::to_string(rig.id_of(1))), "bert was kicked"));
  rig.frames(20);
  CHECK(rig.c[1].stage != cn::ClientStage::active);
  CHECK(rig.c[0].stage == cn::ClientStage::active);
  bool told = false;
  for (const std::string& p : rig.c[0].prints)
    told = told || has(p, "bert was kicked from the game");
  CHECK(told);
  CHECK(!has(rig.admin("users"), "bert"));
}

TEST(snap_asks_a_player_for_a_screenshot_kept_in_blocks_or_refused) {
  namespace fs = std::filesystem;
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  const fs::path dir = fs::temp_directory_path() / "se_admin_snap";
  std::error_code ec;
  fs::remove_all(dir, ec);
  cn::ServerConfig cfg;
  cfg.snap_dir = dir.string();
  CHECK(rig.start(cfg));
  CHECK(rig.play());
  rig.c[1].cfg.allow_snap = false;  // bert: scr_allowsnap 0
  CHECK(has(rig.admin("snap"), "snap <id|name>"));
  CHECK(has(rig.admin("snap " + std::to_string(rig.id_of(0))), "Asked anna for a screenshot"));
  rig.frames(20);
  CHECK(rig.c[0].up.asked);
  CHECK(has(rig.admin("snap anna"), "anna is already sending one."));
  // The window's picture: 3000 bytes of a JPEG, sent in three blocks.
  std::vector<uint8_t> picture(3000, 7);
  picture[0] = 0xff;
  picture[1] = 0xd8;
  cn::client_upload_start(rig.c[0], picture);
  rig.frames(200);
  const fs::path kept = dir / (std::to_string(rig.id_of(0)) + "-00.jpg");
  CHECK_MSG(fs::exists(kept) && fs::file_size(kept) == 3000, kept.string());
  CHECK(any_has(rig.c[0].up.said, "Upload starting of 3000..."));
  CHECK(any_has(rig.c[0].up.said, "Upload completed"));
  CHECK(!rig.c[0].up.sending && !rig.server.clients[0].up.wanted);
  // The next one takes the next number.
  rig.admin("snap anna");
  rig.frames(20);
  cn::client_upload_start(rig.c[0], picture);
  rig.frames(200);
  CHECK(fs::exists(dir / (std::to_string(rig.id_of(0)) + "-01.jpg")));
  // bert says no, and everyone hears it.
  rig.admin("snap bert");
  rig.frames(40);
  CHECK(!rig.c[1].up.asked && any_has(rig.c[0].prints, "bert refused remote screenshot"));
  // snapall asks both again.
  CHECK(has(rig.admin("snapall"), "Asked 2 players for a screenshot"));
  fs::remove_all(dir, ec);
}

// A screenshot past `sv_snap_maxsize` bytes is stopped and nothing is kept.
TEST(a_screenshot_past_its_cap_is_stopped) {
  namespace fs = std::filesystem;
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  const fs::path dir = fs::temp_directory_path() / "se_admin_snap_cap";
  std::error_code ec;
  fs::remove_all(dir, ec);
  cn::ServerConfig cfg;
  cfg.snap_dir = dir.string();
  cfg.snap_max_bytes = 2000;
  CHECK(rig.start(cfg));
  CHECK(rig.play());
  CHECK(has(rig.admin("snap anna"), "Asked anna for a screenshot"));
  rig.frames(20);
  std::vector<uint8_t> picture(3000, 7);
  picture[0] = 0xff;
  picture[1] = 0xd8;
  cn::client_upload_start(rig.c[0], picture);
  rig.frames(200);
  CHECK(!fs::exists(dir / (std::to_string(rig.id_of(0)) + "-00.jpg")));
  CHECK(!rig.server.clients[0].up.wanted);
  CHECK(any_has(rig.server.log, "past 2000 bytes (sv_snap_maxsize)"));
  fs::remove_all(dir, ec);
}

// `sv_sound_reliable 1`: every sound goes on the reliable channel to a client that has not said
// rsnd 0; off (the default), a sound the game does not mark goes unreliable.
TEST(sv_sound_reliable_sends_every_sound_on_the_reliable_channel) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  CHECK(rig.play());
  sv::NetEvent ev;
  ev.kind = sv::EventKind::sound;
  ev.to = 1u;  // the first slot
  ev.ent = 1;
  ev.values[0] = 1;
  ev.values[1] = 1;
  ev.text = "misc/null.wav";
  cn::QwClient& anna = rig.server.clients[0];
  auto queued = [&](bool on) {
    rig.server.cfg.reliable_sound = on;
    const size_t before = cn::channel_reliable_backlog(anna.ch);
    rig.server.game->out.events = {ev};
    cn::route_events(rig.server);
    rig.server.game->out.events.clear();
    return cn::channel_reliable_backlog(anna.ch) > before;
  };
  CHECK(!queued(false));
  CHECK(queued(true));
  CHECK(cn::info_set(anna.userinfo, "rsnd", "0"));
  CHECK(!queued(true));
}

// `sv_coords_float 1`: every position goes as a float; our client reads them and plays, and a
// client that cannot is refused with what to do.
TEST(sv_coords_float_refuses_a_client_that_cannot_read_floats) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.float_coords = true;
  rig.old_coords = true;
  CHECK(rig.start(cfg));
  CHECK(!rig.play());
  CHECK(rig.c[0].stage == cn::ClientStage::active);
  CHECK(rig.server.clients[0].coords == cn::Coords::all);
  CHECK(rig.c[1].stage != cn::ClientStage::active);
  CHECK_MSG(rig.c[1].refused.find("float coordinates") != std::string::npos, rig.c[1].refused);
}

TEST(a_server_with_no_folder_for_them_asks_for_no_screenshots) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  CHECK(rig.play());
  CHECK(has(rig.admin("snap anna"), "This server keeps no screenshots."));
}

TEST(speedjump_grants_one_player_disclosed_and_takes_it_back) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  CHECK(rig.play());
  const int bert = rig.c[1].playernum;
  CHECK(bert >= 0);
  CHECK(has(rig.admin("speedjump"), "granted to nobody"));
  // Granted by user id: the server-only key, every client told, the table shows it.
  const std::string answer = rig.admin("speedjump " + std::to_string(rig.id_of(bert)) + " on");
  CHECK(has(answer, "bert"));
  CHECK(has(answer, "granted at 0.8"));
  CHECK(cn::info_get(rig.server.clients[bert].userinfo, "*speedjump") == "0.8");
  CHECK(cn::qw_speedjump_granted(rig.server, bert) == 0.8f);
  rig.frames(40);
  for (const cn::QwClientEnd& e : rig.c) {  // anna sees it on bert, bert on himself
    CHECK(cn::info_get(e.userinfos[bert], "*speedjump") == "0.8");
    bool told = false;
    for (const std::string& p : e.prints) told = told || has(p, "bert is granted the easy jump");
    CHECK(told);
  }
  CHECK(has(rig.admin("status"), "easy jump (granted 0.8, cl_speedjump 1)"));
  CHECK(has(rig.admin("users"), "easy jump (granted 0.8, cl_speedjump 1)"));
  CHECK(has(rig.admin("speedjump"), "granted to 1:"));
  // By name, at a share of its own; then taken back.
  CHECK(has(rig.admin("speedjump bert 0.6"), "granted at 0.6"));
  CHECK(cn::info_get(rig.server.clients[bert].userinfo, "*speedjump") == "0.6");
  CHECK(has(rig.admin("speedjump bert off"), "not granted"));
  CHECK(cn::info_get(rig.server.clients[bert].userinfo, "*speedjump").empty());
  rig.frames(40);
  CHECK(cn::info_get(rig.c[0].userinfos[bert], "*speedjump").empty());
  // Mistakes say what to do next.
  CHECK(has(rig.admin("speedjump 77 on"), "Type \"users\""));
  CHECK(has(rig.admin("speedjump bert 2"), "\"on\" or \"off\" or given a share"));
  std::string error;
  CHECK(!cn::qw_speedjump(rig.server, 77, 0.5f, error));
  CHECK(has(error, "user id 77"));
}

TEST(aimhelp_is_granted_by_name_shown_in_users_and_told_to_who_joins) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  rig.begin(1);  // bert first, alone
  rig.frames(600);
  CHECK(rig.c[1].stage == cn::ClientStage::active);
  const int bert = rig.c[1].playernum;
  CHECK(bert >= 0);
  CHECK(has(rig.admin("aimhelp"), "granted to nobody"));
  CHECK(cn::qw_aids_join_line(rig.server).empty());
  const std::string answer = rig.admin("aimhelp bert on");
  CHECK(has(answer, "aim help granted (24 across, 48 up and down)"));
  CHECK(cn::info_get(rig.server.clients[bert].userinfo, "*aimhelp") == "1");
  CHECK(rig.server.game->sv.clients[bert].aimhelp);  // the rules read the grant
  CHECK(has(rig.admin("users"), "aim help (granted, 24 across, 48 up and down, not used)"));
  CHECK(has(rig.admin("aimhelp"), "granted to 1:"));
  CHECK(has(rig.admin("aimhelp bert 0.5"), "\"on\" or \"off\", not \"0.5\""));
  // anna joins and is told, in a game's words.
  rig.begin(0);
  rig.frames(600);
  CHECK(rig.c[0].stage == cn::ClientStage::active);
  bool told = false;
  for (const std::string& p : rig.c[0].prints)
    told = told || has(p,
                       "Player aids on this server: bert has aim help (24 across, 48 up and "
                       "down) and easy jump");
  CHECK(!told);  // bert's easy jump is asked for, not granted: only the aim help is told
  for (const std::string& p : rig.c[0].prints)
    told = told || has(p,
                       "Player aids on this server: bert has aim help (24 across, 48 up and "
                       "down).");
  CHECK(told);
  CHECK(has(rig.admin("aimhelp bert off"), "aim help not granted"));
  CHECK(!rig.server.game->sv.clients[bert].aimhelp);
}

TEST(a_client_cannot_grant_itself_the_easy_jump) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  rig.oob("getchallenge\n");
  const std::vector<std::string> a = rig.answers();  // `c<challenge>`, its type stripped
  CHECK(a.size() == 1);
  const std::string challenge = a.empty() ? std::string() : a[0];
  CHECK(!challenge.empty());
  rig.oob("connect 28 1 " + challenge + " \"\\name\\x\\*speedjump\\1\\*aimhelp\\1\"\n");
  rig.frames(20);
  int slot = -1;
  for (int i = 0; i < 32; i++)
    if (rig.server.clients[i].state != cn::ConnState::free) slot = i;
  CHECK(slot >= 0);
  CHECK(cn::info_get(rig.server.clients[slot].userinfo, "*speedjump").empty());
  CHECK(cn::qw_speedjump_granted(rig.server, slot) < 0);
  CHECK(cn::info_get(rig.server.clients[slot].userinfo, "*aimhelp").empty());
}

TEST(a_client_asks_users_itself) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  CHECK(rig.play());
  cn::client_command(rig.c[0], "users");
  rig.frames(40);
  bool listed = false;
  for (const std::string& p : rig.c[0].prints) listed = listed || has(p, "2 total users");
  CHECK(listed);
}

TEST(rcon_needs_its_password_and_runs_a_line) {
  {  // No password set: not offered.
    auto owned = std::make_unique<Rig>();
    Rig& rig = *owned;
    CHECK(rig.start(cn::ServerConfig{}));
    rig.oob("rcon x users\n");
    CHECK(any_has(rig.answers(), "Remote console is not offered"));
  }
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.rcon_password = "secret";
  CHECK(rig.start(cfg));
  CHECK(rig.play());
  rig.oob("rcon wrong users\n");
  CHECK(any_has(rig.answers(), "Bad rcon_password."));
  CHECK(rig.server.counts.rcon_refused == 1);
  rig.oob("rcon secret users\n");
  CHECK(any_has(rig.answers(), "2 total users"));
  rig.oob("rcon \"secret\" speedjump bert on\n");
  CHECK(any_has(rig.answers(), "granted at 0.8"));
  const int bert = rig.c[1].playernum;
  CHECK(cn::info_get(rig.server.clients[bert].userinfo, "*speedjump") == "0.8");
  // A line none of the administrator's words take goes to the rules' console.
  rig.oob("rcon secret fraglimit\n");
  CHECK(any_has(rig.answers(), "fraglimit is"));
  rig.oob("rcon secret nosuchword\n");
  CHECK(any_has(rig.answers(), "Unknown command"));
  CHECK(rig.server.counts.rcon_run == 4);
  // The scripted client's own remote console: the answer comes back out of band.
  cn::client_rcon(rig.c[0], "secret", "speedjump bert off");
  rig.frames(20);
  bool answered = false;
  for (const std::string& p : rig.c[0].oob_prints) answered = answered || has(p, "not granted");
  CHECK(answered);
  CHECK(cn::info_get(rig.server.clients[bert].userinfo, "*speedjump").empty());
}

// sv_status 1 and sv_uptime 2: the server's info and how long it has run in words, no players.
TEST(a_status_query_shows_what_sv_status_allows_and_the_uptime) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.status.show = 1;
  cfg.status.uptime = 2;
  CHECK(rig.start(cfg));
  rig.oob("status\n");
  const std::vector<std::string> a = rig.answers();
  CHECK(any_has(a, "\\uptime\\0 secs"));
  rig.server.cfg.status.show = 0;
  rig.oob("status\n");
  CHECK(rig.answers().empty());
}

// lrcon_password: a helper runs the lines the administrator allowed, and nothing else.
TEST(a_helper_runs_only_the_allowed_lines) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.rcon_password = "boss";
  cfg.lrcon.password = "helper";
  CHECK(rig.start(cfg));
  rig.oob("rcon helper users\n");
  CHECK(any_has(rig.answers(), "This command is not permitted."));
  rig.oob("rcon boss lrcon_add sv_locked\n");
  CHECK(any_has(rig.answers(), "Helpers may now run"));
  rig.oob("rcon helper sv_locked 1\n");
  CHECK(any_has(rig.answers(), "Server locked") && rig.server.cfg.locked);
  rig.oob("rcon wrong sv_locked 0\n");
  CHECK(any_has(rig.answers(), "Bad rcon_password.") && rig.server.cfg.locked);
}

TEST(rcon_answers_at_most_its_tries_a_second) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.rcon_password = "secret";
  CHECK(rig.start(cfg));
  const int burst = static_cast<int>(cfg.rcon_rate.burst);  // ten at once, ten a second
  for (int i = 0; i < burst + 5; i++) rig.oob("rcon wrong users\n");
  const std::vector<std::string> a = rig.answers();
  int bad = 0;
  for (const std::string& s : a) bad += has(s, "Bad rcon_password.") ? 1 : 0;
  CHECK(bad == burst);
  CHECK(rig.server.counts.rcon_refused == burst + 5);
}

// sv_rconcrypt: a hashed password field (the SHA-1 of the password, the time and the line's words,
// then the time) runs the line without the password travelling; a stale time, a line other than
// the one hashed, or with sv_rconcrypt 1 the plain password, are refused.
namespace {
int64_t fixed_clock() { return 1800000000; }
}  // namespace

TEST(rcon_takes_a_hashed_password_and_sv_rconcrypt_requires_it) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.rcon_password = "secret";
  cfg.rcon_crypt = true;
  cfg.unix_time = &fixed_clock;
  CHECK(rig.start(cfg));
  CHECK(rig.play());
  rig.oob("rcon secret users\n");  // the plain password: refused
  CHECK(any_has(rig.answers(), "Bad rcon_password."));
  const std::string ok = cn::rcon_digest_field("secret", "users", fixed_clock() + 30);
  CHECK(ok.size() == 56);
  rig.oob("rcon " + ok + " users\n");
  CHECK(any_has(rig.answers(), "2 total users"));
  const std::string stale = cn::rcon_digest_field("secret", "users", fixed_clock() - 61);
  rig.oob("rcon " + stale + " users\n");
  CHECK(any_has(rig.answers(), "Bad rcon_password."));
  rig.oob("rcon " + ok + " status\n");  // a line other than the one hashed
  CHECK(any_has(rig.answers(), "Bad rcon_password."));
  CHECK(rig.server.counts.rcon_run == 1);
  CHECK(rig.server.counts.rcon_refused == 3);
}

// The ban list over the remote console: `addip` bans bert's address (a simulated node counts as
// 198.18.0.<node>), so he is refused at connect and anna plays; `writeip` saves the list as
// `addip` lines; an address the list bans gets no rcon answer; sv_banmode 0 turns the list round.
TEST(the_ban_list_refuses_its_addresses_and_saves_itself) {
  const std::string file =
      (std::filesystem::temp_directory_path() / "se_admin_listip.cfg").string();
  std::error_code stale;
  std::filesystem::remove(file, stale);  // a run before this one's file, if any
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.rcon_password = "secret";
  cfg.ban_file = file;
  CHECK(rig.start(cfg));
  rig.oob("rcon secret addip 198.18.0.2\n");
  CHECK(any_has(rig.answers(), "added 198.18.0.2"));
  rig.oob("rcon secret listip\n");
  CHECK(any_has(rig.answers(), "1 addresses listed"));
  for (int i = 0; i < 2; i++) rig.begin(i);
  rig.frames(600);
  CHECK(rig.c[0].stage == cn::ClientStage::active);
  CHECK(rig.c[1].stage != cn::ClientStage::active);
  CHECK_MSG(rig.c[1].refused.find("banned") != std::string::npos, rig.c[1].refused);
  rig.oob("rcon secret writeip\n");
  CHECK(any_has(rig.answers(), "Saved 1 addresses"));
  {
    // Closed before the file is removed: Windows refuses to delete a file that is open.
    std::ifstream f(file);
    std::string line;
    CHECK(std::getline(f, line) && line == "addip 198.18.0.2");
  }
  rig.oob("rcon secret addip 198.18.0.9\n");  // the console's own address
  CHECK(any_has(rig.answers(), "added"));
  rig.oob("rcon secret listip\n");
  CHECK(rig.answers().empty());  // banned: no answer
  rig.server.cfg.ban_mode = 0;   // only the list joins: the console's address again
  rig.oob("rcon secret listip\n");
  CHECK(any_has(rig.answers(), "2 addresses listed"));
  std::error_code gone;
  std::filesystem::remove(file, gone);
  CHECK_MSG(!gone, "the ban file was not removed: " + gone.message());
}

// VIPs: a client whose password is a word of sv_vippassword skips the server's password and
// carries `*VIP <level>` (sv_vipvalues' number); one on the VIP address list gets its level too.
TEST(a_vip_skips_the_password_and_carries_its_level) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.password = "door";
  cfg.vip_passwords = {"silver", "gold"};
  cfg.vip_values = {2, 7};
  cfg.rcon_password = "secret";
  CHECK(rig.start(cfg));
  rig.oob("rcon secret vip_addip 198.18.0.2 3\n");  // bert's address
  CHECK(any_has(rig.answers(), "added 198.18.0.2 3"));
  for (int i = 0; i < 2; i++) rig.begin(i);
  rig.c[0].cfg.password = "gold";  // anna: a VIP word; bert: no password, but a VIP address
  rig.frames(600);
  CHECK(rig.c[0].stage == cn::ClientStage::active);
  CHECK(rig.c[1].stage == cn::ClientStage::active);
  const int anna = rig.c[0].playernum, bert = rig.c[1].playernum;
  CHECK(cn::info_get(rig.server.clients[anna].userinfo, "*VIP") == "7");
  CHECK(cn::info_get(rig.server.clients[bert].userinfo, "*VIP") == "3");
  CHECK(cn::info_get(rig.server.clients[anna].userinfo, "password").empty());
}

// sv_redirect: with the one seat taken, the second newcomer is told the server is full and sent on
// to the address it names (his client connects there next).
TEST(a_full_server_sends_a_newcomer_on_to_its_redirect) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  const gn::Address elsewhere = gn::sim_address(0, uint16_t(cn::kPortServer + 1));
  cfg.redirect = gn::to_string(elsewhere);
  CHECK(rig.start(cfg));
  rig.qc->sv.set.maxclients = 1;
  rig.begin(0);
  rig.frames(300);
  CHECK(rig.c[0].stage == cn::ClientStage::active);
  rig.begin(1);
  rig.frames(300);
  CHECK(rig.server.counts.redirects == 1);
  CHECK(rig.c[1].server == elsewhere && rig.c[1].redirects == 1);
  CHECK(rig.c[0].server == gn::sim_address(0, cn::kPortServer));
}

TEST(a_filtered_command_never_reaches_the_rules_and_a_blackholed_address_is_never_heard) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  CHECK(has(rig.admin("filtercmd_add users print \"Not on this server.\""), "added"));
  CHECK(has(rig.admin("filtercmd_add god kick"), "added"));
  CHECK(has(rig.admin("blackhole_addip 198.18.0.2"), "added"));  // bert's address
  for (int i = 0; i < 2; i++) rig.begin(i);
  rig.frames(600);
  CHECK(rig.c[0].stage == cn::ClientStage::active);
  CHECK(rig.c[1].stage != cn::ClientStage::active && rig.c[1].refused.empty());
  CHECK(rig.server.counts.blackholed > 0);
  cn::client_command(rig.c[0], "users");
  rig.frames(40);
  CHECK(any_has(rig.c[0].prints, "Not on this server.") &&
        !any_has(rig.c[0].prints, "total users"));
  cn::client_command(rig.c[0], "GOD");
  rig.frames(40);
  CHECK(rig.c[0].stage != cn::ClientStage::active);
  CHECK(rig.server.counts.filtered == 2);
  CHECK(any_has(rig.server.log, "anna[") && any_has(rig.server.log, "issued banned command: GOD"));
}

TEST(user_prints_one_players_info_and_msg_sets_the_print_level) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  CHECK(rig.play());
  // The operator's `user`: a key a line, padded to 20 columns.
  const std::string u = rig.admin("user " + std::to_string(rig.id_of(0)));
  CHECK_MSG(has(u, "name                anna\n"), u);
  CHECK_MSG(has(u, "msg                 1\n"), u);
  CHECK(has(rig.admin("user nobody"), "No player is called nobody"));
  CHECK(has(rig.admin("user"), "user <id|name>"));
  // The client saw every player's user id.
  bool seen = false;
  for (int i = 0; i < 32; i++)
    seen = seen || (rig.c[1].userids[i] == rig.id_of(0) &&
                    cn::info_get(rig.c[1].userinfos[i], "name") == "anna");
  CHECK(seen);
  // A player's `msg`: shown, then set (no range), each answer at the high level.
  rig.c[0].prints.clear();
  cn::client_command(rig.c[0], "msg");
  rig.frames(20);
  CHECK(any_has(rig.c[0].prints, "Current msg level is 1"));
  cn::client_command(rig.c[0], "msg 2");
  rig.frames(20);
  CHECK(any_has(rig.c[0].prints, "Msg level set to 2"));
  CHECK(rig.server.clients[0].msg_level == 2);
}

TEST(the_server_info_carries_cheats_and_sv_gamedir_changes_its_folder) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.cheats = true;
  CHECK(rig.start(cfg));
  const std::string& si = rig.server.serverinfo;
  CHECK_MSG(cn::info_get(si, "*cheats") == "ON", si);
  CHECK(cn::info_get(si, "*progs").empty());  // the built-in rules have no program file
  // sv_gamedir: shown, set, refused as a path, and its usage.
  CHECK(has(rig.admin("sv_gamedir"), "Current *gamedir: "));
  CHECK(rig.admin("sv_gamedir ktx").empty());
  CHECK(cn::info_get(rig.server.serverinfo, "*gamedir") == "ktx");
  CHECK(rig.server.cfg.gamedir == "ktx");
  CHECK(has(rig.admin("sv_gamedir"), "Current *gamedir: ktx"));
  CHECK(has(rig.admin("sv_gamedir ../x"), "*Gamedir should be a single filename, not a path"));
  CHECK(has(rig.admin("sv_gamedir a b"), "Usage: sv_gamedir <newgamedir>"));
  // Without cheats the key is never there.
  auto plain = std::make_unique<Rig>();
  CHECK(plain->start(cn::ServerConfig{}));
  CHECK(cn::info_get(plain->server.serverinfo, "*cheats").empty());
}

TEST(sv_highchars_0_keeps_a_players_info_to_plain_characters) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.high_chars = false;
  CHECK(rig.start(cfg));
  CHECK(rig.play());
  // A coloured name (high bit set) becomes its plain letters on setinfo.
  std::string coloured = "z";
  for (const char ch : std::string("oe")) coloured.push_back(static_cast<char>(ch | 0x80));
  cn::client_command(rig.c[0], "setinfo team " + coloured);
  rig.frames(40);
  CHECK_MSG(cn::info_get(rig.server.clients[0].userinfo, "team") == "zoe",
            rig.server.clients[0].userinfo);
}

TEST(sv_mapcheck_turns_away_a_player_whose_map_differs) {
  for (const bool check : {true, false}) {
    auto owned = std::make_unique<Rig>();
    Rig& rig = *owned;
    cn::ServerConfig cfg;
    cfg.map_check = check;
    const std::vector<uint8_t> server_map = built_bsp(0);
    cfg.read_file = [&server_map](const std::string& path, std::vector<uint8_t>* out) {
      if (path != "maps/arena.bsp") return false;
      *out = server_map;
      return true;
    };
    CHECK(rig.start(cfg));
    rig.maps[0] = server_map;    // anna has the server's map
    rig.maps[1] = built_bsp(1);  // bert has another
    for (int i = 0; i < 2; i++) rig.begin(i);
    rig.frames(600);
    CHECK(rig.c[0].stage == cn::ClientStage::active);
    bool told = false;
    for (const std::string& p : rig.c[1].prints)
      told = told || has(p, "Map model file does not match (maps/arena.bsp)");
    CHECK_MSG(told == check, check ? "on" : "off");
    CHECK((rig.c[1].stage == cn::ClientStage::active) == !check);
  }
}

TEST(god_and_give_by_id_need_cheats_and_reach_the_player) {
  auto plain = std::make_unique<Rig>();
  CHECK(plain->start(cn::ServerConfig{}));
  CHECK(plain->play());
  CHECK(has(plain->admin("god 1"), "You must run the server with -cheats to enable this command."));
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.cheats = true;
  CHECK(rig.start(cfg));
  CHECK(rig.play());
  CHECK(has(rig.admin("god nobody"), "No player is called nobody"));
  CHECK(rig.admin("god " + std::to_string(rig.id_of(0))).empty());
  rig.frames(20);
  bool told = false;
  for (const std::string& p : rig.c[0].prints) told = told || has(p, "godmode ON");
  CHECK(told);
  CHECK(rig.admin("give anna h 77").empty());
  rig.frames(20);
  const int slot = cn::qw_find_seat(rig.server, "anna");
  CHECK(slot >= 0);
  const float health = rig.qc->sv.edicts[static_cast<size_t>(slot) + 1].health;
  CHECK_MSG(health == 77, std::to_string(health));
}

TEST(fraglogfile_writes_the_frags_and_log_answers_with_the_last_buffer) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "se_qw_fraglog_test";
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  std::filesystem::create_directories(dir);
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.frag_dir = dir.string();
  CHECK(rig.start(cfg));
  // Raw answers: neither carries the out-of-band marker.
  const auto ask = [&rig](const std::string& line) {
    rig.oob(line);
    rig.frames(5);
    std::string got;
    uint8_t buf[2048];
    gn::Address from;
    for (int n; (n = gn::transport_receive(rig.raw, buf, sizeof buf, from, rig.now)) >= 0;)
      got.assign(reinterpret_cast<const char*>(buf), static_cast<size_t>(n));
    return got;
  };
  CHECK(ask("log") == "m");                           // no file open
  { std::ofstream(dir / "frag_0.log") << "kept\n"; }  // a name in use is passed over
  CHECK(rig.admin("fraglogfile") == "Logging frags to " + (dir / "frag_1.log").string() + ".\n");
  rig.qc->frag_log.push_back("\\anna\\bert\\\n");
  rig.frames(2);
  {
    std::ifstream in(dir / "frag_1.log");
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK_MSG(text == "\\anna\\bert\\\n", text);
  }
  CHECK(ask("log") == std::string("stdlog 0\n") + '\0');  // nothing turned over yet
  rig.server.frags.turned_at = rig.server.now - 601;      // ten minutes on
  rig.frames(1);
  CHECK(rig.server.frags.sequence == 2);
  CHECK(ask("log") == std::string("stdlog 1\n\\anna\\bert\\\n") + '\0');
  CHECK(ask("log 1") == "m");  // the asker has it
  CHECK(rig.admin("fraglogfile") == "Frag file logging off.\n");
  CHECK(ask("log") == "m");
  std::filesystem::remove_all(dir, ec);
}

TEST(a_kicked_player_is_a_zombie_for_zombietime_and_status_shows_it) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  CHECK(rig.play());
  CHECK(has(rig.admin("kick bert"), "bert was kicked"));
  CHECK(rig.server.zombies.size() == 1);
  CHECK(has(rig.admin("status"), "ZOMBIE"));
  rig.frames(100);  // 1.3 s: still answered
  CHECK(rig.server.zombies.size() == 1);
  rig.frames(80);  // past 2 s
  CHECK(rig.server.zombies.empty());
  CHECK(!has(rig.admin("status"), "ZOMBIE"));
}

// localid: a server browser on the client's own machine sends it commands ('B', then the command
// and an id); after the first accept they need the id `localid` holds, a wrong one clears it, and
// a packet from another machine is ignored.
TEST(a_command_packet_needs_localid_and_comes_only_from_this_machine) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  CHECK(rig.play());
  cn::QwClientEnd& c = rig.c[0];
  gn::Transport browser;  // on the client's machine (its node), another port
  gn::open_sim_transport(browser, rig.net, gn::sim_address(1, 27100));
  const auto send = [&](gn::Transport& from, const std::string& command, const std::string& id) {
    std::string d =
        "\xff\xff\xff\xff"
        "B" +
        command;
    d.push_back('\0');
    d += id;
    d.push_back('\0');
    gn::transport_send(from, gn::sim_address(1, cn::kPortClient),
                       reinterpret_cast<const uint8_t*>(d.data()), d.size(), rig.now);
    c.oob_prints.clear();
    c.local_commands.clear();
    rig.frames(10);
  };
  const auto said = [&] {
    std::string out;
    for (const std::string& p : c.oob_prints) out += p;
    return out;
  };
  send(rig.raw, "say hi", "");
  CHECK(has(said(), "Command packet from remote host.  Ignored.\n"));
  CHECK(c.local_commands.empty());
  send(browser, "say hi", "");
  CHECK_MSG(
      has(said(), "but no localid has been set.  You may need to upgrade your server browser."),
      said());
  CHECK(c.local_commands.empty());
  c.localid = "77";
  send(browser, "say hi", " 77 ");
  CHECK(c.local_commands.size() == 1 && c.local_commands[0] == "say hi");
  CHECK(has(said(), ": client command\n"));
  send(browser, "say hi", "78");
  CHECK_MSG(
      has(said(), "|78| != |77|\nYou may need to reload your server browser and QuakeWorld.\n"),
      said());
  CHECK(c.local_commands.empty());
  CHECK(c.localid.empty());
}
