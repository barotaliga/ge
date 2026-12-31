// Tests: the classic server endpoint in play: a move with a wrong checksum dropped and counted;
// lag compensation; the safe strafe; a server that stops answering; a bot's seat; files missing,
// downloaded out of a pack, from a web address; chunks out of band; stuffed lines; the items stat;
// a native ask of another version.
//
// ge:summary Tests: classic server in play: checksums, lag compensation, downloads, items stat
// ge:keywords test qw server checksum lag-compensation download web-download chunk items2
// ge:skill net shooter testing

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
#include "check.hpp"
#include "golden.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "net/tcp_socket.hpp"
#include "net/tls_stream.hpp"
#include "quakec/file.hpp"
#include "server/web_files.hpp"
#include "shooters_edge/classic/protocol/info.hpp"
#include "shooters_edge/games/q1/net/qw_admin.hpp"
#include "shooters_edge/games/q1/net/qw_trial.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge/server/lag_trace.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/partial.hpp"
#include "vfs/search.hpp"

namespace {

namespace cn = shooters_edge::net;

namespace gn = ge::net;

namespace sv = shooters_edge::server;

namespace sh = ge::shooter;

// A served arena on a clean simulated network, and a raw socket beside it.
struct Rig {
  ge::quakec::Progs progs;
  std::unique_ptr<sv::QcServer> qc;
  sv::RulesRunner rules;  // over `qc`
  gn::SimNetwork net;
  gn::Transport st, raw[2];
  cn::QwServer server;
  int64_t now = 0;
  uint32_t second_node = 10;  // raw[1]'s node (9: raw[0]'s host, another port)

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
    gn::open_sim_transport(raw[0], net, gn::sim_address(9, cn::kPortClient));
    gn::open_sim_transport(raw[1], net,
                           gn::sim_address(second_node, cn::kPortClient + (second_node == 9)));
    rules = sv::qc_runner_over(*qc);
    return cn::qw_start(server, rules, st, cfg, error);
  }
  void frame() {
    now += 13000;
    gn::sim_advance(net, now);
    cn::qw_frame(server, now);
  }
  void oob(const std::string& text, int from = 0) {
    std::string d = "\xff\xff\xff\xff" + text;
    gn::transport_send(raw[from], gn::sim_address(0, cn::kPortServer),
                       reinterpret_cast<const uint8_t*>(d.data()), d.size(), now);
  }
  // Every answer a raw socket got, the out-of-band marker stripped (the ping's has none).
  std::vector<std::string> answers(int at = 0) {
    std::vector<std::string> out;
    for (int f = 0; f < 20; f++) frame();
    uint8_t buf[2048];
    gn::Address from;
    int n;
    while ((n = gn::transport_receive(raw[at], buf, sizeof buf, from, now)) >= 0) {
      const auto size = static_cast<size_t>(n);
      const size_t skip = cn::is_out_of_band(buf, size) ? 4 : 0;
      out.emplace_back(reinterpret_cast<const char*>(buf) + skip, size - skip);
    }
    return out;
  }
};

bool any_has(const std::vector<std::string>& v, const std::string& what) {
  for (const std::string& s : v)
    if (s.find(what) != std::string::npos) return true;
  return false;
}

// Brings `n` scripted clients into play on the rig (false when one does not get there).
bool play(Rig& rig, gn::Transport* ct, cn::QwClientEnd* c, int n) {
  for (int i = 0; i < n; i++) {
    gn::open_sim_transport(ct[i], rig.net,
                           gn::sim_address(static_cast<uint32_t>(i + 1), cn::kPortClient));
    cn::ClientConfig cc;
    cc.name = "p" + std::to_string(i);
    cc.qport = static_cast<uint16_t>(100 + i);
    cc.seed = i + 1;
    cn::client_start(c[i], ct[i], gn::sim_address(0, cn::kPortServer), cc, 0);
  }
  for (int f = 0; f < 600; f++) {
    rig.frame();
    for (int i = 0; i < n; i++) cn::client_tick(c[i], rig.now);
  }
  for (int i = 0; i < n; i++)
    if (c[i].stage != cn::ClientStage::active) return false;
  return true;
}

}  // namespace

// A classic client reads a frame by its number: which of its packets it answers, so what it asked
// for in it. Two packets in one frame get one reply, under the newer one's number, the older one
// told as held back; a packet that asks for no changes gets every entity whole.
TEST(a_reply_carries_the_number_of_the_packet_it_answers_and_only_changes_asked_for) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  gn::Transport ct[1];
  cn::QwClientEnd c[1];
  CHECK(play(rig, ct, c, 1));
  const cn::QwClient& sc = rig.server.clients[c[0].playernum];
  const uint64_t lost = c[0].ch.dropped;
  for (int f = 0; f < 60; f++) {
    cn::client_tick(c[0], rig.now);
    if (f % 5 == 0) cn::client_tick(c[0], rig.now + 100);
    rig.frame();
    CHECK_MSG(sc.ch.outgoing_sequence == sc.ch.incoming_sequence + 1,
              std::to_string(sc.ch.outgoing_sequence) + " after a reply to " +
                  std::to_string(sc.ch.incoming_sequence));
  }
  CHECK(c[0].delta_misses == 0);
  CHECK_MSG(c[0].ch.dropped == lost, std::to_string(c[0].ch.dropped - lost) + " told as lost");
  rig.frame();
  rig.frame();
  cn::client_tick(c[0], rig.now);  // the replies still on their way are read first
  const int64_t whole = c[0].full_frames;
  c[0].valid_frame = -1;  // the frame before could not be read: the next one is asked whole
  cn::client_tick(c[0], rig.now + 100);
  rig.frame();
  rig.frame();
  cn::client_tick(c[0], rig.now);
  CHECK_MSG(c[0].full_frames == whole + 1, std::to_string(c[0].full_frames - whole) + " whole");
}

TEST(a_move_with_a_wrong_checksum_is_dropped_and_counted) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  gn::Transport ct[1];
  cn::QwClientEnd c[1];
  CHECK(play(rig, ct, c, 1));
  const cn::QwClient& sc = rig.server.clients[c[0].playernum];
  CHECK(sc.moves_bad_checksum == 0 && sc.moves > 0 && sc.moves_unchecked == 0);
  // A move whose checksum byte is off by one.
  uint8_t body[64];
  gn::Writer w = gn::make_writer(body, sizeof body);
  cn::write_move(w, c[0].cmds, 0, c[0].ch.outgoing_sequence);
  body[1] = static_cast<uint8_t>(body[1] + 1);
  uint8_t pkt[cn::kMaxPacket];
  const size_t n =
      cn::channel_transmit(c[0].ch, body, w.size, static_cast<double>(rig.now) / 1e6, pkt);
  gn::transport_send(ct[0], gn::sim_address(0, cn::kPortServer), pkt, n, rig.now);
  rig.frame();
  rig.frame();
  CHECK(sc.moves_bad_checksum == 1);
}

TEST(lag_compensation_moves_the_others_back_for_a_shot_and_restores_them) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.antilag = true;
  CHECK(rig.start(cfg));
  gn::Transport ct[2];
  cn::QwClientEnd c[2];
  CHECK(play(rig, ct, c, 2));
  CHECK(rig.qc->lag_rewind != nullptr);
  const int shooter = c[0].playernum + 1, other = c[1].playernum + 1;
  const sh::Vec3f now = rig.qc->sv.edicts[static_cast<size_t>(other)].origin;
  rig.qc->lag_rewind(rig.qc->lag_ctx, shooter, true);
  const sh::Vec3f then = rig.qc->sv.edicts[static_cast<size_t>(other)].origin;
  rig.qc->lag_rewind(rig.qc->lag_ctx, shooter, false);
  const sh::Vec3f back = rig.qc->sv.edicts[static_cast<size_t>(other)].origin;
  CHECK(rig.server.lag_rewinds == 1);
  CHECK_MSG(then.x != now.x || then.y != now.y, "the other player was not moved back");
  CHECK(back.x == now.x && back.y == now.y && back.z == now.z);
  // Without antilag the hook is not set.
  auto owned_plain = std::make_unique<Rig>();
  Rig& plain = *owned_plain;
  CHECK(plain.start(cn::ServerConfig{}));
  CHECK(plain.qc->lag_rewind == nullptr);
}

// sv_antilag's levels and switches: 1 is told to the rules (they rewind only marked traces), a
// player with `cl_antilag 0` is not rewound, and a missile's flight is rewound when it carries the
// lag flag or, with 2 and sv_antilag_projectiles, always.
TEST(lag_compensation_follows_its_level_the_player_s_choice_and_missiles) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  cn::ServerConfig cfg;
  cfg.antilag = 1;
  CHECK(rig.start(cfg));
  gn::Transport ct[2];
  cn::QwClientEnd c[2];
  CHECK(play(rig, ct, c, 2));
  CHECK(rig.qc->lag_level == 1);
  CHECK(cn::info_get(rig.server.serverinfo, "sv_antilag") == "1");
  CHECK(rig.qc->sv.lag_push != nullptr);
  const int shooter = c[0].playernum + 1, other = c[1].playernum + 1;
  sh::Server& w = rig.qc->sv;
  const sh::Vec3f now = w.edicts[static_cast<size_t>(other)].origin;
  const auto moved = [&] {
    const sh::Vec3f o = w.edicts[static_cast<size_t>(other)].origin;
    return o.x != now.x || o.y != now.y;
  };
  // A missile of the shooter's: not rewound at level 1 unless it carries the flag.
  const int m = sh::spawn_edict(w);
  CHECK(m > 0);
  w.edicts[static_cast<size_t>(m)].movetype = sh::kMovetypeFlyMissile;
  w.edicts[static_cast<size_t>(m)].owner = shooter;
  CHECK(!w.lag_push(w.lag_push_ctx, w, m, true));
  CHECK(!moved());
  w.edicts[static_cast<size_t>(m)].flags |= sh::kAntilagFlag;
  CHECK(w.lag_push(w.lag_push_ctx, w, m, true));
  CHECK_MSG(moved(), "the flagged missile's flight did not see the other where its owner did");
  w.lag_push(w.lag_push_ctx, w, m, false);
  CHECK(!moved());
  // The shooter turns it off for his own shots.
  cn::QwClient& sc = rig.server.clients[c[0].playernum];
  sc.userinfo += "\\cl_antilag\\0";
  const int64_t rewinds = rig.server.lag_rewinds;
  rig.qc->lag_rewind(rig.qc->lag_ctx, shooter, true);
  CHECK(!moved());
  rig.qc->lag_rewind(rig.qc->lag_ctx, shooter, false);
  CHECK(rig.server.lag_rewinds == rewinds);
  // Level 2 with projectiles: an unflagged missile is rewound, and the server says so.
  auto owned2 = std::make_unique<Rig>();
  Rig& r2 = *owned2;
  cn::ServerConfig cfg2;
  cfg2.antilag = 2;
  cfg2.antilag_projectiles = true;
  CHECK(r2.start(cfg2));
  gn::Transport ct2[2];
  cn::QwClientEnd c2[2];
  CHECK(play(r2, ct2, c2, 2));
  CHECK(r2.qc->lag_level == 2);
  CHECK(cn::info_get(r2.server.serverinfo, "sv_antilag_projectiles") == "1");
  sh::Server& w2 = r2.qc->sv;
  const int m2 = sh::spawn_edict(w2);
  w2.edicts[static_cast<size_t>(m2)].movetype = sh::kMovetypeToss;
  w2.edicts[static_cast<size_t>(m2)].owner = c2[0].playernum + 1;
  CHECK(w2.lag_push(w2.lag_push_ctx, w2, m2, true));
  w2.lag_push(w2.lag_push_ctx, w2, m2, false);
  w2.edicts[static_cast<size_t>(m2)].movetype = sh::kMovetypeStep;  // a walker: never
  CHECK(!w2.lag_push(w2.lag_push_ctx, w2, m2, true));
}

// sv_antilag_cover: the rewound line meets the other player where the shooter saw him; under the
// floor by now, he is hit only while the setting is off, and with it the line is traced again.
TEST(a_rewound_line_spares_whoever_has_reached_cover) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  gn::Transport ct[2];
  cn::QwClientEnd c[2];
  CHECK(play(rig, ct, c, 2));
  struct Lag {
    sh::Server* w;
    int other;
    sh::Vec3f then, now;
  } lag{&rig.qc->sv, c[1].playernum + 1, {}, {}};
  const int shooter = c[0].playernum + 1;
  const sh::Vec3f from = lag.w->edicts[static_cast<size_t>(shooter)].origin;
  lag.then = lag.w->edicts[static_cast<size_t>(lag.other)].origin;
  rig.qc->lag_ctx = &lag;
  rig.qc->lag_rewind = [](void* ctx, int, bool begin) {
    Lag& l = *static_cast<Lag*>(ctx);
    sh::set_origin(*l.w, l.other, begin ? l.then : l.now);
  };
  const auto met = [&](sh::Vec3f now, bool cover) {
    lag.now = now;
    sh::set_origin(*lag.w, lag.other, now);
    rig.qc->lag_cover = cover;
    int sweeps = 0;
    const sh::HullTrace hit = sv::lag_trace(*rig.qc, shooter, from, shooter, [&] {
      sweeps++;
      return sh::trace_move(*lag.w, from, {}, {}, lag.then, sh::kTraceNormal, shooter);
    });
    CHECK(lag.w->edicts[static_cast<size_t>(lag.other)].origin == now);
    return std::pair(hit.fraction < 1 && hit.ent == lag.other, sweeps);
  };
  const sh::Vec3f under = lag.then - sh::Vec3f{0, 0, 400};
  const sh::Vec3f aside = lag.then + sh::Vec3f{0, 0, 80};
  CHECK(met(under, false) == std::pair(true, 1));
  CHECK(met(under, true) == std::pair(false, 2));
  CHECK(met(aside, true) == std::pair(true, 1));
}

// sv_safestrafe 3: a reversal is zeroed until three commands of none lie between; the player's own
// zero commands count; the same direction again after a short stop passes; off, nothing changes.
TEST(the_safe_strafe_keeps_reversals_apart) {
  cn::StrafeGuard g;
  CHECK(cn::safe_strafe(g, 400, 3) == 400);  // right
  CHECK(cn::safe_strafe(g, -400, 3) == 0);   // left at once: zeroed
  CHECK(cn::safe_strafe(g, -400, 3) == 0);   // two more
  CHECK(cn::safe_strafe(g, -400, 3) == 0);
  CHECK(cn::safe_strafe(g, -400, 3) == -400);  // three between: left
  CHECK(cn::safe_strafe(g, 0, 3) == 0);        // one of his own
  CHECK(cn::safe_strafe(g, 400, 3) == 0);      // right: two more to go
  CHECK(cn::safe_strafe(g, 400, 3) == 0);
  CHECK(cn::safe_strafe(g, 400, 3) == 400);
  CHECK(cn::safe_strafe(g, 0, 3) == 0);
  CHECK(cn::safe_strafe(g, 400, 3) == 400);  // the same way after a short stop
  cn::StrafeGuard off;
  CHECK(cn::safe_strafe(off, 400, 0) == 400);
  CHECK(cn::safe_strafe(off, -400, 0) == -400);
}

TEST(a_client_gives_up_a_server_that_stops_answering) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  gn::Transport ct[1];
  cn::QwClientEnd c[1];
  CHECK(play(rig, ct, c, 1));
  c[0].cfg.timeout = 2;
  // The server quits: only the network and the client go on.
  for (int f = 0; f < 140; f++) {  // 1.82 s: still waiting
    rig.now += 13000;
    gn::sim_advance(rig.net, rig.now);
    cn::client_tick(c[0], rig.now);
  }
  CHECK(c[0].stage == cn::ClientStage::active);
  for (int f = 0; f < 20; f++) {
    rig.now += 13000;
    gn::sim_advance(rig.net, rig.now);
    cn::client_tick(c[0], rig.now);
  }
  CHECK(c[0].stage == cn::ClientStage::dropped);
  CHECK(c[0].refused == "the server stopped answering");
}

TEST(a_bots_seat_answers_the_status_with_no_lag) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  std::string error;
  CHECK_MSG(cn::qw_add_local(rig.server, 0, "bot1", error), error);
  for (int f = 0; f < 40; f++) rig.frame();
  rig.oob("status 23\n");
  const std::vector<std::string> a = rig.answers();
  CHECK(any_has(a, "\"bot1\""));
  CHECK(!any_has(a, "9999"));  // a ping of no samples was shown as 9999 ms in the browser
}

TEST(a_missing_optional_file_is_quiet_and_a_missing_map_is_told) {
  // A client tries the server for a skin or a map's place names it lacks: when the server has
  // none either, nothing is printed. A map the server lacks is worth a line.
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  gn::Transport ct[1];
  cn::QwClientEnd c[1];
  CHECK(play(rig, ct, c, 1));
  const auto told = [&c](const std::string& what) {
    for (const std::string& p : c[0].prints)
      if (p.find(what) != std::string::npos) return true;
    return false;
  };
  cn::client_command(c[0], "download skins/nobody.pcx");
  cn::client_command(c[0], "download locs/nowhere.loc");
  cn::client_command(c[0], "download maps/nowhere.bsp");
  for (int f = 0; f < 60; f++) {
    rig.frame();
    cn::client_tick(c[0], rig.now);
  }
  CHECK(!told("skins/nobody.pcx"));
  CHECK(!told("locs/nowhere.loc"));
  CHECK(told("Download of maps/nowhere.bsp refused: not found."));
}

// The 1997 client names the checksums of the player's and the eyes' models as it reads them, and it
// reads only what the map lists: on a map with no ring it names no eyes, and was announced to
// everyone as wearing a model of his own. A player's model that differs still is.
TEST(a_player_is_not_warned_of_for_a_model_the_map_does_not_list) {
  for (const bool other : {false, true}) {
    cn::ServerConfig cfg;
    cfg.read_file = [](const std::string& path, std::vector<uint8_t>* out) {
      if (path != "progs/player.mdl" && path != "progs/eyes.mdl") return false;
      out->assign(64, path == "progs/player.mdl" ? 1 : 2);
      return true;
    };
    auto rig = std::make_unique<Rig>();
    CHECK(rig->start(cfg));
    std::vector<std::string>& models = rig->server.game->models;
    if (std::ranges::find(models, "progs/player.mdl") == models.end())
      models.emplace_back("progs/player.mdl");
    std::erase(models, "progs/eyes.mdl");
    gn::Transport ct;
    gn::open_sim_transport(ct, rig->net, gn::sim_address(1, cn::kPortClient));
    auto c = std::make_unique<cn::QwClientEnd>();
    cn::ClientConfig cc;
    cc.name = "Orig";
    cc.qport = 300;
    cc.read_file = [other](const std::string&, const std::string& path) {
      return path == "progs/player.mdl" ? std::vector<uint8_t>(64, other ? 3 : 1)
                                        : std::vector<uint8_t>{};
    };
    cn::client_start(*c, ct, gn::sim_address(0, cn::kPortServer), cc, 0);
    for (int f = 0; f < 400; f++) {
      rig->frame();
      cn::client_tick(*c, rig->now);
    }
    CHECK(c->stage == cn::ClientStage::active);
    CHECK(any_has(c->prints, "non standard player") == other);
  }
}

TEST(a_downloaded_file_is_told_the_archive_it_came_out_of) {
  // The server's pak1.pak holds two skins; a third skin is loose in its folder. Three clients wear
  // one each and fetch the others. A client that agreed the ge set's download origin is told each
  // packed file's archive before it comes and keeps it in pak1.partial.pak until both are held,
  // then has the server's pak1.pak byte for byte; the loose skin comes with no archive, and a
  // client that did not agree is told none.
  std::vector<uint8_t> pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak({{"skins/red.pcx", std::vector<uint8_t>(900, 1)},
                                {"skins/blue.pcx", std::vector<uint8_t>(1500, 2)}},
                               &pak, &error),
            error);
  ge::vfs::SearchPath files;
  CHECK_MSG(ge::vfs::add_archive(&files, "pak1.pak", pak, "id1", &error), error);
  cn::ServerConfig cfg;
  cfg.read_file = [&files](const std::string& path, std::vector<uint8_t>* out) {
    if (path == "skins/green.pcx") {
      out->assign(700, 3);
      return true;
    }
    const ge::vfs::FileRef* f = ge::vfs::find(files, path);
    std::string why;
    return f != nullptr && ge::vfs::read(files, *f, out, &why);
  };
  cfg.file_origin = [&files](const std::string& path, ge::vfs::ArchiveOrigin* out) {
    const ge::vfs::FileRef* f = ge::vfs::find(files, path);
    return f != nullptr && ge::vfs::archive_origin(files, *f, out);
  };
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cfg));
  const std::filesystem::path root =
      std::filesystem::temp_directory_path() / "ge_se_download_origin";
  ge::test::clear_dir(root);
  gn::Transport ct[3];
  auto c = std::make_unique<cn::QwClientEnd[]>(3);
  const char* skins[] = {"red", "blue", "green"};
  int told[3] = {}, untold[3] = {};
  for (int i = 0; i < 3; i++) {
    gn::open_sim_transport(ct[i], rig.net,
                           gn::sim_address(static_cast<uint32_t>(i + 1), cn::kPortClient));
    cn::ClientConfig cc;
    cc.name = "p" + std::to_string(i);
    cc.skin = skins[i];
    cc.qport = static_cast<uint16_t>(300 + i);
    cc.seed = i + 1;
    if (i == 2) cc.ask[cn::ExtFamily::ge] &= ~cn::kGeDownloadOrigin;
    const std::string dir = (root / std::to_string(i) / "id1").string();
    // NOLINTNEXTLINE(bugprone-exception-escape)
    cc.keep_file = [&, i, dir](const std::string&, const std::string& path,
                               const std::vector<uint8_t>& bytes,
                               const ge::vfs::ArchiveOrigin* origin) {
      if (origin == nullptr) {
        untold[i]++;
        return;
      }
      told[i]++;
      CHECK(origin->archive == "pak1.pak" && origin->folder == "id1" && origin->count == 2);
      ge::vfs::Kept kept;
      std::string why;
      CHECK_MSG(ge::vfs::keep_in_partial(dir, *origin, path, bytes, &kept, &why), why);
    };
    cn::client_start(c[i], ct[i], gn::sim_address(0, cn::kPortServer), cc, 0);
  }
  for (int f = 0; f < 900; f++) {
    rig.frame();
    for (int i = 0; i < 3; i++) cn::client_tick(c[i], rig.now);
  }
  // Every player's skin is fetched, the client's own too: both packed skins (told) and the loose
  // one (untold) by the first two, which then hold the server's pak1.pak byte for byte.
  for (int i = 0; i < 2; i++) {
    CHECK_MSG(told[i] == 2 && untold[i] == 1, "client " + std::to_string(i) + " told " +
                                                  std::to_string(told[i]) + ", untold " +
                                                  std::to_string(untold[i]));
    const std::filesystem::path dir = root / std::to_string(i) / "id1";
    CHECK(!std::filesystem::exists(dir / "pak1.partial.pak"));
    std::ifstream in(dir / "pak1.pak", std::ios::binary);
    CHECK(std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {}) == pak);
  }
  CHECK(told[2] == 0 && untold[2] == 3);
  ge::test::clear_dir(root);
}

TEST(a_client_fetches_skins_from_the_server_web_address) {
  // sv_download_server: the server info says `*dlserver`; our client fetches a skin it lacks from
  // that web address (`<game folder>/skins/<skin>.pcx`) before it begins.
  gn::TcpListener web;
  std::string error;
  if (!gn::tcp_listen(web, gn::loopback_v4(0), &error)) {
    ge::test::skip("no loopback TCP socket here: " + error);
    return;
  }
  const std::string base = "http://127.0.0.1:" + std::to_string(web.local.port) + "/";
  cn::ServerConfig cfg;
  cfg.download_server = base;
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cfg));
  gn::Transport ct;
  gn::open_sim_transport(ct, rig.net, gn::sim_address(1, cn::kPortClient));
  cn::ClientConfig cc;
  cc.name = "web";
  cc.qport = 300;
  std::vector<std::string> kept;
  cc.keep_file = [&kept](const std::string&, const std::string& path,
                         const std::vector<uint8_t>& bytes, const ge::vfs::ArchiveOrigin*) {
    kept.push_back(path + ":" + std::to_string(bytes.size()));
  };
  cn::QwClientEnd c;
  cc.skin = "blue";
  cn::client_start(c, ct, gn::sim_address(0, cn::kPortServer), cc, 0);
  std::vector<gn::TcpStream> streams;
  std::vector<std::string> asked;
  for (int f = 0; f < 900; f++) {
    for (gn::TcpStream in; gn::tcp_accept(web, in); in = {}) streams.push_back(in);
    for (gn::TcpStream& t : streams) {
      if (t.handle == -1) continue;
      gn::tcp_pump(t);
      std::vector<uint8_t> got;
      gn::tcp_take_bytes(t, got);
      const std::string req(got.begin(), got.end());
      if (req.find("\r\n\r\n") == std::string::npos) continue;
      const std::string path = req.substr(4, req.find(' ', 4) - 4);
      asked.push_back(path);
      const bool has = path.ends_with("/skins/blue.pcx");
      std::string reply = has ? "HTTP/1.1 200 OK\r\nContent-Length: 300\r\n\r\n"
                              : "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
      if (has) reply.append(300, 'b');
      gn::tcp_send_bytes(t, reinterpret_cast<const uint8_t*>(reply.data()), reply.size());
      for (int k = 0; k < 100000 && !t.out.empty(); ++k) gn::tcp_pump(t);
      gn::tcp_close(t);
    }
    rig.frame();
    cn::client_tick(c, rig.now);
  }
  CHECK_MSG(c.stage == cn::ClientStage::active, c.refused);
  CHECK(std::find(kept.begin(), kept.end(), "skins/blue.pcx:300") != kept.end());
  CHECK(std::find(asked.begin(), asked.end(), "/" + c.gamedir + ".filelist") != asked.end());
  CHECK(c.downloaded.count("skins/blue.pcx") == 1);
  CHECK(std::find(c.web.said.begin(), c.web.said.end(), "[HTTP] Download server at " + base) !=
        c.web.said.end());
  for (gn::TcpStream& t : streams) gn::tcp_close(t);
  gn::tcp_close_listener(web);
}

TEST(a_client_fetches_the_map_from_the_servers_own_web_files) {
  // sv_http_port: the server's own web files over HTTPS, under a certificate it made itself; the
  // server info says the address (`{server}` for the host joined) and the certificate's digest
  // (`*dlpin`); our client takes the map it lacks from there before `prespawn`, the channel idle.
  const std::vector<uint8_t> map(200000, 0x5a);
  std::vector<std::string> served;
  ge::server::WebFiles wf;
  ge::server::WebFilesConfig wc;
  wc.port = 47614;
  std::string error;
  if (!ge::server::web_files_open(
          wf, wc, gn::loopback_v4(0),
          [&](const std::string& path, std::vector<uint8_t>& out) {
            served.push_back(path);
            if (!path.starts_with("qw/maps/") || !path.ends_with(".bsp")) return false;
            out = map;
            return true;
          },
          error)) {
    ge::test::skip("no loopback TCP port 47614 here: " + error);
    return;
  }
  cn::ServerConfig cfg;
  cfg.gamedir = "qw";
  cfg.web_url = wf.url;
  cfg.web_pin = wf.pin;
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cfg));
  CHECK(cn::info_get(rig.server.serverinfo, "*dlserver") == "https://{server}:47614/");
  CHECK(cn::info_get(rig.server.serverinfo, "*dlpin") == wf.pin);
  CHECK(cn::info_get(rig.server.serverinfo, "sv_dlURL").empty());  // no real host to tell others
  gn::Transport ct;
  gn::open_sim_transport(ct, rig.net, gn::sim_address(1, cn::kPortClient));
  cn::ClientConfig cc;
  cc.name = "fast";
  cc.qport = 301;
  cc.fetch_content = true;
  cc.read_file = [](const std::string&, const std::string& path) {
    return path.starts_with("maps/") ? std::vector<uint8_t>() : std::vector<uint8_t>(10, 1);
  };
  std::vector<std::string> kept;
  cc.keep_file = [&kept](const std::string&, const std::string& path,
                         const std::vector<uint8_t>& bytes, const ge::vfs::ArchiveOrigin*) {
    kept.push_back(path + ":" + std::to_string(bytes.size()));
  };
  cn::QwClientEnd c;
  // The simulated server's address read as loopback's host: `{server}` is the host joined.
  cn::client_start(c, ct, gn::sim_address(0, cn::kPortServer), cc, 0);
  for (int f = 0; f < 1500 && c.stage != cn::ClientStage::active; f++) {
    if (c.web.on && c.web.base.find("{server}") == std::string::npos &&
        c.web.base.find("127.0.0.1") == std::string::npos)
      c.web.base = "https://127.0.0.1:47614/";
    ge::server::web_files_frame(wf, static_cast<double>(rig.now) / 1e6);
    rig.frame();
    cn::client_tick(c, rig.now);
  }
  CHECK_MSG(c.stage == cn::ClientStage::active, c.refused);
  std::string said;
  for (const std::string& l : c.web.said) said += l + "\n";
  for (const std::string& l : kept) said += "kept " + l + "\n";
  for (const std::string& l : served) said += "served " + l + "\n";
  CHECK_MSG(kept.size() == 1 && kept[0].ends_with(".bsp:200000"), said);
  // The map alone and the two lists (none here), asked for two at a time and so served in either
  // order; no packed form asked of the server's own files.
  std::sort(served.begin(), served.end());
  CHECK_MSG(served == (std::vector<std::string>{"qw.filelist", "qw/maps/arena.bsp",
                                                "qw/maps/arena.filelist"}),
            said);
  CHECK(c.dl.name.empty() && c.web.pin.size() == 32);
  ge::server::web_files_close(wf);
}

TEST(a_chunk_out_of_band_is_taken_in_the_stock_layout_and_never_printed) {
  // A stock server sends a download's chunks beyond the first out of band: 0xffffffff, a print
  // ('n') whose text starts `\chunk`, the download's number, the download message's id (41), the
  // chunk's number and its 1024 bytes. The client keeps the chunk of the download it is on, drops
  // one of an earlier download (late, it would land in this file's bytes), and prints neither.
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  gn::Transport ct[1];
  cn::QwClientEnd c[1];
  CHECK(play(rig, ct, c, 1));
  c[0].dl = cn::ClientDownload{};
  c[0].dl.name = "maps/far.bsp";
  c[0].dl.active = c[0].dl.chunked = true;
  c[0].dl.number = 5;
  c[0].dl.size = 3 * 1024;
  c[0].dl.bytes.assign(size_t{3} * 1024, 0);
  c[0].dl.have.assign(3, false);
  c[0].dl.asked.assign(3, c[0].now + 100);  // asked for already: the tick asks for nothing more
  const auto send_chunk = [&](int32_t number, int32_t chunk, uint8_t fill) {
    std::vector<uint8_t> b = {0xff, 0xff, 0xff, 0xff, 'n', '\\', 'c', 'h', 'u', 'n', 'k'};
    for (int i = 0; i < 4; i++) b.push_back(static_cast<uint8_t>(number >> (8 * i)));
    b.push_back(41);
    for (int i = 0; i < 4; i++) b.push_back(static_cast<uint8_t>(chunk >> (8 * i)));
    b.insert(b.end(), 1024, fill);
    CHECK(b.size() == 1044);
    gn::transport_send(rig.st, ct[0].local, b.data(), b.size(), rig.now);
  };
  send_chunk(4, 0, 0xee);  // an earlier download's
  send_chunk(5, 1, 0x11);
  for (int f = 0; f < 10; f++) {
    rig.frame();
    cn::client_tick(c[0], rig.now);
  }
  CHECK(!c[0].dl.have[0] && c[0].dl.have[1] && !c[0].dl.have[2]);
  CHECK(c[0].dl.bytes[0] == 0 && c[0].dl.bytes[1024] == 0x11);
  CHECK(c[0].chunks_oob == 1);
  CHECK(c[0].oob_prints.empty());
  for (const std::string& p : c[0].prints) CHECK_MSG(p.find("chunk") == std::string::npos, p);
}

// What a server stuffs that the client does not answer itself waits in `to_run` for the window's
// console (as the server's); `bf` and the `//` lines, which the picture reads from the stream, and
// the client's own answers (skins) do not.
TEST(stuffed_lines_the_client_does_not_answer_wait_for_the_console) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  gn::Transport ct[1];
  auto c = std::make_unique<cn::QwClientEnd[]>(1);
  CHECK(play(rig, ct, c.get(), 1));
  c[0].to_run.clear();  // what the signon stuffed
  cn::stuff(rig.server, 0, "alias hi \"say hi\"\nbf\n//loc 1 2 3 door\nskins\necho hello\n");
  for (int f = 0; f < 30; f++) {
    rig.frame();
    cn::client_tick(c[0], rig.now);
  }
  CHECK_MSG(c[0].to_run.size() == 2, std::to_string(c[0].to_run.size()));
  CHECK(c[0].to_run.size() == 2 && c[0].to_run[0] == "alias hi \"say hi\"" &&
        c[0].to_run[1] == "echo hello");
}

// A line a program writes a piece at a time (a map's fog changing as the player walks) is one line
// for the console, not a word of it a line; one with no break at all still runs.
TEST(a_line_stuffed_in_pieces_is_one_line) {
  auto owned = std::make_unique<Rig>();
  Rig& rig = *owned;
  CHECK(rig.start(cn::ServerConfig{}));
  gn::Transport ct[1];
  auto c = std::make_unique<cn::QwClientEnd[]>(1);
  CHECK(play(rig, ct, c.get(), 1));
  c[0].to_run.clear();
  for (const char* piece : {"\nfog ", "0", ".", "03", " 0.8 0.46 ", "0.24\n", "echo end"})
    cn::stuff(rig.server, 0, piece);
  for (int f = 0; f < 30; f++) {
    rig.frame();
    cn::client_tick(c[0], rig.now);
  }
  CHECK_MSG(c[0].to_run.size() == 2, std::to_string(c[0].to_run.size()));
  CHECK(c[0].to_run.size() == 2 && c[0].to_run[0] == "fog 0.03 0.8 0.46 0.24" &&
        c[0].to_run[1] == "echo end");
}

// A program with `items2` (Dissolution of Eternity's) sends its second word above bit 23 of the
// items stat, where its HUD reads the pack's guns and powers; without it the top four bits carry
// the runes (`serverflags`), as the base game's status bar reads them.
TEST(the_items_stat_carries_items2_for_a_program_with_it_else_the_runes) {
  sv::RulesWorld w;
  sh::PlayerNumbers n;
  n.items = 4096 + 1;  // the rocket launcher and the shotgun
  n.items2 = 1 + 4;    // the pack's first and third bits
  w.serverflags = 15;  // all four runes
  w.items2 = true;
  CHECK(cn::items_word(w, n) == int32_t(4097 | (1u << 23) | (4u << 23)));
  w.items2 = false;
  CHECK(cn::items_word(w, n) == static_cast<int32_t>(4097u | (15u << 28)));
}

// Our client of another native version asks with its number: a hybrid server offers it no node
// and says it joins the classic way, a native-only one refuses its connect with which side is
// behind; the server's own version is still offered the node.
TEST(a_native_ask_of_another_version_is_told_which_side_is_behind) {
  const std::string magic("\x4e\x54\x56\x45", 4);  // kMagicNative, little-endian
  for (const bool only : {false, true}) {
    auto owned = std::make_unique<Rig>();
    Rig& rig = *owned;
    cn::ServerConfig cfg;
    cfg.native = true;
    cfg.native_only = only;
    CHECK(rig.start(cfg));
    rig.oob("getchallenge native " + std::to_string(cn::kNativeVersion) + "\n");
    std::vector<std::string> a = rig.answers();
    CHECK_MSG(any_has(a, magic), "the server's own version is offered the node");
    rig.oob("getchallenge native " + std::to_string(cn::kNativeVersion - 1) + "\n");
    a = rig.answers();
    std::string challenge;
    for (const std::string& s : a)
      if (!s.empty() && s[0] == 'c') challenge = std::string(s.c_str() + 1);
    CHECK(!challenge.empty());
    CHECK_MSG(!any_has(a, magic), "another version is offered no node");
    CHECK(any_has(a, "newer Shooter's Edge than yours, so you join it the classic way") != only);
    rig.oob("connect 28 1 " + challenge + " \"\\name\\x\"\n");
    a = rig.answers();
    if (only) {
      CHECK(any_has(a,
                    "This server runs a newer Shooter's Edge than yours and takes only its "
                    "own protocol. Update Shooter's Edge to join it."));
      CHECK(cn::qw_count(rig.server, cn::ConnState::connected) == 0);
    } else {
      CHECK(cn::qw_count(rig.server, cn::ConnState::connected) == 1);  // joined the classic way
    }
  }
}
