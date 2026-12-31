// games/shooters_edge/games/q2/net/q2_net*.hpp, q2_client.hpp, q2_net_server.hpp: Quake II's
// live protocol, joining and refusing. A move and its checksum come back as written; the scripted
// client joins Quake II's net server on the simulated network through the whole signon, its frames
// are deltas; each later protocol joins; a map with no sky gets the default one and a download is
// refused; refusals read as a player's words; full, locked, password and competition servers turn
// newcomers away; renames past the limit are refused.
//
// ge:summary Test: Quake II's live protocol: the signon, deltas, downloads offered, refusals
// ge:keywords test q2 protocol-34 live client server signon move checksum delta refusal redirect
// ge:keywords vip idle-kick
// ge:skill net shooter testing

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/cvar.hpp"
#include "hops/forward/forward.hpp"
#include "net/conditions.hpp"
#include "net/rendezvous.hpp"
#include "net/sim_network.hpp"
#include "net/tunnel.hpp"
#include "shooters_edge/classic/content/downloads.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/q1/net/qw_wire.hpp"
#include "shooters_edge/games/q2/client/q2_record.hpp"
#include "shooters_edge/games/q2/net/q2_admin.hpp"
#include "shooters_edge/games/q2/net/q2_browse.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge_q2_rig.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/partial.hpp"
#include "vfs/search.hpp"
#include "vfs/unpack.hpp"

namespace {
namespace sh = ge::shooter;
namespace gn = ge::net;
namespace sv = shooters_edge::server;
namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
using q2_rig::box;
using q2_rig::entity;
using q2_rig::hall;
using q2_rig::join;
using q2_rig::Rig;
using q2_rig::rig;
using q2_rig::run;

sh::MoveCmd forward(int /*tick*/) {
  sh::MoveCmd m;
  m.forward = 300;
  return m;
}
}  // namespace

TEST(a_move_and_its_checksum_come_back_as_written) {
  cn::Q2Cmd cmds[3];
  cmds[1].forward = 400;
  cmds[1].angles[1] = 8192;
  cmds[2] = cmds[1];
  cmds[2].buttons = 1;
  cmds[2].msec = 16;
  uint8_t buf[64];
  gn::Writer w = gn::make_writer(buf, sizeof buf);
  cn::write_q2_move(w, 42, cmds, 1234);
  CHECK(!w.overflow);
  CHECK(buf[0] == cn::kClcMove);
  gn::Reader r = gn::make_reader(buf + 1, w.size - 1);
  cn::Q2Move m;
  CHECK(cn::read_q2_move(r, 1234, m));
  CHECK(m.checksum_ok);
  CHECK(m.frame == 42);
  for (int k = 0; k < 3; k++) CHECK(m.cmds[k] == cmds[k]);
  gn::Reader again = gn::make_reader(buf + 1, w.size - 1);
  CHECK(cn::read_q2_move(again, 1235, m));
  CHECK(!m.checksum_ok);  // another packet's number: another byte
}

TEST(the_checksum_is_the_byte_a_live_server_expected) {
  // Moves a live server of Quake II refused, with the byte it said it expected (the body after
  // the checksum byte, the packet's sequence): what the measured key table must reproduce.
  struct Vector {
    const char* body;
    uint32_t sequence;
    int expected;
  };
  const Vector vectors[] = {
      {"ab020000082c010d00000d00000d00", 37, 58},
      {"b80200000a00802c010d00000d00000d00", 612, 19},
      {"c10200000a00402c010d00000d00000d00", 959, 7},
      {"cc0200000a00c02c010d00000d00000d00", 1500, 96},
  };
  for (const Vector& v : vectors) {
    std::string body;
    CHECK(cn::from_hex(v.body, body));
    const uint8_t got = cn::q2_move_checksum(reinterpret_cast<const uint8_t*>(body.data()),
                                             body.size(), v.sequence);
    CHECK_MSG(got == v.expected, "sequence " + std::to_string(v.sequence) + ": " +
                                     std::to_string(got) + ", the server expected " +
                                     std::to_string(v.expected));
  }
  uint64_t sum = 0, weighted = 0;
  for (int i = 0; i < cn::kQ2ChecksumTableSize; i++) {
    sum += cn::kQ2ChecksumTable[i];
    weighted += uint64_t(i + 1) * cn::kQ2ChecksumTable[i];
  }
  CHECK(sum == 124780);
  CHECK(weighted == 59989697);
  for (int i = 960; i < cn::kQ2ChecksumTableSize; i++) CHECK(cn::kQ2ChecksumTable[i] == 0);
}

TEST(cl_nodelta_has_every_frame_sent_whole) {
  // A client that acknowledges no frame (`nodelta`, the window's cl_nodelta) is sent each one
  // whole, and still plays.
  auto r = rig({});
  cn::Q2ClientConfig cfg;
  cfg.name = "eve";
  cfg.nodelta = true;
  // cl_shownet 1: each message the server sent printed as its size.
  cfg.shownet = 1;
  ge::classic::protocol::ChannelTrace trace;
  int sizes = 0;
  bool numbers = true;
  trace.print = [&](const std::string& line) {
    sizes++;
    numbers = numbers && !line.empty() && line.find_first_not_of("0123456789") == std::string::npos;
  };
  cfg.trace = &trace;
  cn::Q2ClientEnd& c = join(*r, cfg);
  run(*r, 200);
  CHECK_MSG(sizes >= c.frames && numbers, std::to_string(sizes) + " sizes printed");
  CHECK_MSG(c.stage == cn::ClientStage::active, c.refused);
  CHECK(c.frames >= 10);
  const cn::Q2NetClient& sc = r->server.clients[0];
  CHECK_MSG(sc.full_frames >= c.frames - 1,
            std::to_string(sc.full_frames) + " whole of " + std::to_string(c.frames));
  // scr_showturtle's NODELTA: the frame read came whole.
  CHECK(c.demo.state.q2_trouble == shooters_edge::client::kQ2FrameNoDelta);
}

TEST(out_of_band_words_keep_a_quoted_word_whole) {
  const auto w = cn::q2_words("connect 34 7 99 \"\\name\\a b\\skin\\male/grunt\"\n");
  CHECK(w.size() == 5);
  CHECK(w[4] == "\\name\\a b\\skin\\male/grunt");
}

TEST(a_client_joins_through_the_signon_and_plays_on_deltas) {
  auto r = rig({});
  cn::Q2ClientConfig cfg;
  cfg.name = "eve";
  cfg.brain = forward;
  cn::Q2ClientEnd& c = join(*r, cfg);
  run(*r, 120);
  CHECK_MSG(c.stage == cn::ClientStage::active, c.refused);
  CHECK(c.signon_steps >= 3);  // configstrings, baselines, begin at least
  CHECK(c.levels == 1);
  CHECK(c.demo.state.map == "hall");
  CHECK_MSG(std::ranges::any_of(
                r->server.log,
                [](const std::string& l) { return l.starts_with("eve entered the game"); }),
            "the server's console is not told who entered");
  const float x0 = c.demo.state.eye.x, y0 = c.demo.state.eye.y;
  run(*r, 200);
  CHECK(c.frames >= 20);
  const cn::Q2NetClient& sc = r->server.clients[0];
  CHECK(sc.moves > 100);
  CHECK(sc.bad_checksums == 0);
  CHECK_MSG(sc.full_frames <= 2, std::to_string(sc.full_frames) + " whole frames");
  const float dx = c.demo.state.eye.x - x0, dy = c.demo.state.eye.y - y0;
  CHECK_MSG(dx * dx + dy * dy > 100.0f * 100.0f,
            "the player walked " + std::to_string(dx) + "," + std::to_string(dy));
  cn::q2_client_stop(c);
  run(*r, 10);
  CHECK(cn::q2_net_clients(r->server) == 0);
  // The recording it kept walks whole.
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(c.demo.bytes, d, error), error);
  int frames = 0;
  cl::DemoRead got;
  while ((got = cl::next_frame(d, error)) == cl::DemoRead::frame) frames++;
  CHECK_MSG(got == cl::DemoRead::end, error);
  CHECK(frames == c.frames);
}

// The server info Quake II's protocol has no place for (classic remix's cr_ keys) is stuffed at
// the signon as comment lines: our client takes it as the server's, so it wears the remix the
// server plays, and so does the recording it keeps.
TEST(a_client_is_told_the_server_info_its_protocol_lacks) {
  auto r = rig({});
  CHECK(r->rules.console("serverinfo cr_enabled 1"));
  CHECK(r->rules.console("serverinfo cr_items q1"));
  cn::Q2ClientConfig cfg;
  cfg.name = "eve";
  cn::Q2ClientEnd& c = join(*r, cfg);
  run(*r, 120);
  CHECK_MSG(c.stage == cn::ClientStage::active, c.refused);
  const cl::RemixSettings told = cl::remix_told(c.demo.state.serverinfo);
  CHECK(told.enabled);
  CHECK_MSG(told.items == "q1", told.items);
  for (const std::string& line : c.stuffed)  // read, never run as a command
    CHECK_MSG(line.rfind("//info ", 0) != 0, line);
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(c.demo.bytes, d, error), error);
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
  }
  CHECK(cl::remix_told(d.state.serverinfo).items == "q1");
}

// Protocols 35 and 36 (games/q2/net/q2_proto_in.hpp): each joins, walks on deltas and keeps a
// recording of protocol 34 that reads whole; 36 on either channel, its moves batched or one a
// packet.
TEST(a_client_of_each_later_protocol_joins_and_plays) {
  struct Case {
    int protocol, chantype;
    bool batch;
  };
  for (const Case k : {Case{35, 0, false}, Case{36, 1, true}, Case{36, 0, false},
                       Case{36, 1, false}, Case{0, 1, true}}) {
    const std::string name =
        std::to_string(k.protocol) + "/" + std::to_string(k.chantype) + (k.batch ? " batched" : "");
    auto r = rig({});
    cn::Q2ClientConfig cfg;
    cfg.name = "eve";
    cfg.brain = forward;
    cfg.protocol = k.protocol;
    cfg.chantype = k.chantype;
    cfg.batch = k.batch;
    cn::Q2ClientEnd& c = join(*r, cfg);
    run(*r, 120);
    CHECK_MSG(c.stage == cn::ClientStage::active, name + ": " + c.refused);
    CHECK_MSG(c.protocol == (k.protocol == 0 ? 36 : k.protocol), name);
    CHECK(c.demo.state.map == "hall");
    const float x0 = c.demo.state.eye.x, y0 = c.demo.state.eye.y;
    run(*r, 200);
    CHECK_MSG(c.frames >= 20, name);
    const cn::Q2NetClient& sc = r->server.clients[0];
    CHECK_MSG(sc.moves > 30, name + ": " + std::to_string(sc.moves) + " moves");
    CHECK_MSG(sc.full_frames <= 3, name + ": " + std::to_string(sc.full_frames) + " whole frames");
    const float dx = c.demo.state.eye.x - x0, dy = c.demo.state.eye.y - y0;
    CHECK_MSG(dx * dx + dy * dy > 100.0f * 100.0f, name + ": walked " + std::to_string(dx));
    cn::q2_client_stop(c);
    run(*r, 10);
    cl::Demo d;
    std::string error;
    CHECK_MSG(cl::open_demo(c.demo.bytes, d, error), name + ": " += error);
    CHECK(d.state.protocol == 34 || d.state.protocol == 0);
    int frames = 0;
    cl::DemoRead got;
    while ((got = cl::next_frame(d, error)) == cl::DemoRead::frame) frames++;
    CHECK_MSG(got == cl::DemoRead::end, name + ": " += error);
    CHECK_MSG(frames == c.frames, name);
  }
}

TEST(a_map_with_no_sky_gets_the_default_and_a_download_is_refused) {
  // A client that finds no sky asks for one to download; it is refused and plays on.
  cn::Q2NetConfig cfg;
  sv::q2_sky(*hall(), cfg.wire);
  CHECK(cfg.wire.sky == "unit1_");
  CHECK(cfg.wire.sky_rotate == "0.000000");
  auto r = rig(cfg);
  cn::Q2ClientConfig cc;
  cc.brain = forward;
  cn::Q2ClientEnd& c = join(*r, cc);
  run(*r, 120);
  CHECK_MSG(c.stage == cn::ClientStage::active, c.refused);
  cn::q2_client_command(c, "download env/rt.tga");
  const auto frames = c.frames;
  run(*r, 120);
  CHECK_MSG(c.error.empty(), c.error);
  CHECK(c.stage == cn::ClientStage::active);
  CHECK(c.frames > frames + 5);
  bool noted = false;
  for (const std::string& line : r->server.log)
    noted = noted || line.find("asked for env/rt.tga") != std::string::npos;
  CHECK(noted);
}

// Which files are offered: each kind by its own setting (textures/ and env/, pics/, anything else
// off by default), none past sv_download_maxsize, a resume past the end told the size differs;
// the connect answer names the web address and the map.
TEST(downloads_are_offered_by_kind_and_size_and_a_bad_resume_is_told) {
  cn::Q2NetConfig cfg;
  cfg.allow_pics = false;
  cfg.max_download_size = 50;
  cfg.download_server = "http://files.example/q2/";
  cfg.read_file = [](const std::string& path, std::vector<uint8_t>* out) {
    out->assign(path.rfind("models/big", 0) == 0 ? 100 : 10, uint8_t{7});
    return true;
  };
  auto r = rig(cfg);
  cn::Q2ClientConfig cc;
  cn::Q2ClientEnd& c = join(*r, cc);
  run(*r, 120);
  CHECK_MSG(c.stage == cn::ClientStage::active, c.refused);
  const auto why = [&](const std::string& asked) -> std::string {
    const size_t before = r->server.log.size();
    cn::q2_client_command(c, "download " + asked);
    run(*r, 10);
    for (size_t i = before; i < r->server.log.size(); i++) {
      const std::string& l = r->server.log[i];
      if (const size_t at = l.find(": refused, "); at != std::string::npos)
        return l.substr(at + 11);
    }
    return "sent";
  };
  CHECK(why("env/unit1_up.tga") == "sent");
  CHECK(why("sprites/s_bfg1.sp2") == "sent");
  CHECK(why("pics/colormap.pcx") == "that kind of file is not offered");
  CHECK(why("docs/readme.txt") == "that kind of file is not offered");
  CHECK(why("models/big/tris.md2") == "larger than sv_download_maxsize");
  CHECK(why("/models/./a/../b/tris.md2") == "sent");  // made plain first
  CHECK(why("../models/x.md2") == "not a file the server offers");
  CHECK(why("models/x.md2.") == "not a file the server offers");
  CHECK(why("models/x.md2 20") == "a resume past its end");
  CHECK(std::find(c.prints.begin(), c.prints.end(),
                  "File size differs from server.\nPlease delete the corresponding .tmp file "
                  "from your system.\n") != c.prints.end());
}

TEST(a_level_change_keeps_every_connection_and_seats_each_client_again) {
  auto r = rig({});
  cn::Q2ClientConfig cfg;
  cfg.brain = forward;
  cfg.name = "eve";
  cn::Q2ClientEnd& a = join(*r, cfg);
  cfg.name = "bob";
  cn::Q2ClientEnd& b = join(*r, cfg);
  run(*r, 160);
  CHECK_MSG(a.stage == cn::ClientStage::active, a.refused);
  CHECK_MSG(b.stage == cn::ClientStage::active, b.refused);
  const int32_t count = r->server.count;
  // What the dedicated game does when the rules ask for a map: start them on it and tell the
  // clients (q2_game.cpp).
  sv::MapSpec next;
  next.name = "hall2";
  next.brushes = hall();
  std::string error;
  r->rules.carry();
  CHECK_MSG(r->rules.start(next, error), error);
  sv::Q2WireOptions wire = r->server.cfg.wire;
  wire.map_checksum = 1234;
  cn::q2_net_level(r->server, wire);
  CHECK(r->server.count == count + 1);
  // The server data carries the new count: a client keeps its loading picture up until it does.
  CHECK(r->server.cfg.wire.server_count == count + 1 - 0x10000);
  run(*r, 1);
  cn::q2_client_stop(b);  // gone while it signs on again: its slot in the rules is freed
  const auto frames = a.frames;
  run(*r, 200);
  CHECK_MSG(a.error.empty(), a.error);
  CHECK(a.stage == cn::ClientStage::active);
  CHECK(a.levels == 2);
  CHECK(a.demo.state.map == "hall2");
  CHECK(a.frames > frames + 10);
  CHECK(cn::q2_net_clients(r->server) == 1);
  CHECK(r->server.clients[0].stage == cn::Q2Slot::active);
  CHECK((*r->rules).clients[0].active);
  CHECK(!(*r->rules).clients[1].active);
  bool noted = false;
  for (const std::string& line : r->server.log)
    noted = noted || line.find("the level changed to hall2") != std::string::npos;
  CHECK(noted);
}

TEST(q2_server_game_names_itself_and_refuses_a_missing_folder) {
  const ge::server::ServerGame& g = cn::q2_game();
  CHECK(g.default_port == cn::kPortQ2);
  CHECK(g.binary == std::string("sesv"));
  ge::server::ServerConfig c;
  c.root = "no-such-folder-here";
  std::string error;
  CHECK(g.create(c, error) == nullptr);
  CHECK_MSG(!error.empty(), "a refusal says why");
}

TEST(sv_idlekick_is_the_idle_drop_not_the_lobbys_unready_kick) {
  ge::console::Cvars cvars;
  ge::server::ServerConfig c;
  ge::server::add_server_cvars(cvars, c, cn::q2_game());
  CHECK(cvars.set("sv_idlekick", "30", ge::console::Source::code) ==
        ge::console::SetResult::changed);
  CHECK(c.rules["sv_idlekick_time"] == "30");
  CHECK(c.idle_kick_s == 0);  // the core's setting of that name is set aside
  const ge::console::Cvar* v = cvars.find("sv_idlekick");
  CHECK(v != nullptr && v->name == "sv_idlekick_time");
}

// A server that insists on anticheat (` ac=2` in its connect answer): this game has none, so the
// player is told so and the game is joined without it; ` ac=1` (wanted, not needed) says nothing.
TEST(a_server_insisting_on_anticheat_is_told_and_joined_without_it) {
  for (int ask : {1, 2}) {
    gn::SimNetwork net = gn::make_sim_network(3, {});
    gn::Transport server, client;
    gn::open_sim_transport(server, net, gn::sim_address(0, cn::kPortQ2));
    gn::open_sim_transport(client, net, gn::sim_address(1, 27901));
    cn::Q2ClientEnd c;
    cn::Q2ClientConfig cfg;
    cfg.qport = 7;
    cn::q2_client_start(c, client, gn::sim_address(0, cn::kPortQ2), cfg, 0);
    int64_t now = 0;
    bool answered = false;
    for (int i = 0; i < 40 && !answered; i++) {
      now += 13000;
      gn::sim_advance(net, now);
      cn::q2_client_tick(c, now);
      uint8_t buf[gn::kMaxDatagram];
      gn::Address from;
      for (int n; (n = gn::transport_receive(server, buf, sizeof buf, from, now)) > 0;) {
        const std::vector<std::string> w =
            cn::q2_words(cn::q2_oob_text(buf, static_cast<size_t>(n)));
        std::string reply;
        if (!w.empty() && w[0] == "getchallenge") reply = "challenge 4242 p=34";
        if (!w.empty() && w[0] == "connect") {
          reply = "client_connect ac=" + std::to_string(ask);
          answered = true;
        }
        if (reply.empty()) continue;
        const std::vector<uint8_t> b = cn::q2_oob(reply);
        gn::transport_send(server, from, b.data(), b.size(), now);
      }
    }
    for (int i = 0; i < 4; i++) {
      now += 13000;
      gn::sim_advance(net, now);
      cn::q2_client_tick(c, now);
    }
    CHECK(answered && c.refused.empty());
    bool told = false;
    for (const std::string& line : c.prints)
      told = told || line.find("asks for anticheat") != std::string::npos;
    CHECK_MSG(told == (ask == 2), "ac=" + std::to_string(ask));
  }
}

TEST(refusals_read_as_a_players_words) {
  cn::Q2NetConfig cfg;
  cfg.password = "secret";
  cfg.max_clients = 1;
  auto r = rig(cfg);
  cn::Q2ClientConfig wrong;
  wrong.name = "mallory";
  cn::Q2ClientEnd& a = join(*r, wrong);
  run(*r, 40);
  CHECK(a.stage == cn::ClientStage::dropped);
  CHECK(a.refused == "Password required or incorrect.\nConnection refused.\n");
  cn::Q2ClientConfig right;
  right.password = "secret";
  cn::Q2ClientEnd& b = join(*r, right);
  run(*r, 80);
  CHECK_MSG(b.stage == cn::ClientStage::active, b.refused);
  cn::Q2ClientEnd& full = join(*r, right);
  run(*r, 40);
  CHECK(full.stage == cn::ClientStage::dropped);
  CHECK(full.refused == "Server is full.\n");
}

TEST(a_fourth_client_from_one_address_is_refused) {
  cn::Q2NetConfig cfg;
  cfg.max_clients = 8;
  auto r = rig(cfg);
  for (int i = 0; i < 3; i++) join(*r, {}, 50);
  run(*r, 80);
  for (int i = 0; i < 3; i++)
    CHECK_MSG(r->clients[size_t(i)]->stage == cn::ClientStage::active,
              r->clients[size_t(i)]->refused);
  cn::Q2ClientEnd& fourth = join(*r, {}, 50);
  cn::Q2ClientEnd& other = join(*r, {});
  run(*r, 80);
  CHECK(fourth.stage == cn::ClientStage::dropped);
  CHECK(fourth.refused == "Too many connections from your IP address.\n");
  CHECK_MSG(other.stage == cn::ClientStage::active, other.refused);
}

// Two programs on one host that chose the same qport: each packet goes to the client at its very
// address, so both play on (the qport alone would hand the second's packets to the first).
TEST(two_clients_of_one_host_with_one_qport_keep_their_own_slots) {
  auto r = rig({});
  cn::Q2ClientConfig cfg;
  cfg.brain = forward;
  cn::Q2ClientEnd& a = join(*r, cfg, 50, 77);
  run(*r, 80);
  cn::Q2ClientEnd& b = join(*r, cfg, 50, 77);
  run(*r, 200);
  CHECK_MSG(a.stage == cn::ClientStage::active, a.refused);
  CHECK_MSG(b.stage == cn::ClientStage::active, b.refused);
  CHECK(cn::q2_net_clients(r->server) == 2);
  const int64_t a_frames = a.frames;
  run(*r, 100);
  CHECK(a.frames > a_frames + 5);
}

// sv_redirect: a newcomer to a full server is told so and sent on to another, where he plays; with
// a leading "!" every newcomer is sent on, full or not.
TEST(a_full_server_sends_a_newcomer_on_to_its_redirect) {
  for (const bool everyone : {false, true}) {
    cn::Q2NetConfig cfg;
    cfg.max_clients = 1;
    auto r = rig(cfg);
    // The second server, on the same network.
    sv::RulesRunner rules = sv::q2_runner(sv::make_q2_server({}));
    rules.console("deathmatch 1");
    sv::MapSpec map;
    map.name = "hall";
    map.brushes = r->map;
    std::string error;
    CHECK_MSG(rules.start(map, error), error);
    gn::Transport bt;
    const gn::Address b_at = gn::sim_address(0, uint16_t(cn::kPortQ2 + 1));
    gn::open_sim_transport(bt, r->net, b_at);
    cn::Q2NetServer b;
    CHECK_MSG(cn::q2_net_start(b, rules, bt, {}, error), error);
    r->server.cfg.redirect = (everyone ? "!" : "") + gn::to_string(b_at);
    cn::Q2ClientEnd& first = join(*r, {});
    for (int i = 0; i < 80; i++) {
      run(*r, 1);
      cn::q2_net_frame(b, r->now);
    }
    cn::Q2ClientEnd& second = join(*r, {});
    for (int i = 0; i < 160; i++) {
      run(*r, 1);
      cn::q2_net_frame(b, r->now);
    }
    CHECK_MSG(second.stage == cn::ClientStage::active, second.refused);
    CHECK(second.server == b_at && second.redirects == 1);
    CHECK(r->server.redirected == (everyone ? 2 : 1));
    CHECK(q2_net_clients(b) == (everyone ? 2 : 1));
    CHECK(first.stage == cn::ClientStage::active);
    CHECK((first.server == b_at) == everyone);
  }
}

// sv_vipslots 1 of two: the second player needs the VIP password (asked no other) or the server's.
TEST(the_last_slot_is_kept_for_a_vip_or_the_servers_password) {
  for (const char* given : {"door", "gold", "wrong"}) {
    cn::Q2NetConfig cfg;
    cfg.max_clients = 2;
    cfg.vip_slots = 1;
    cfg.vip_passwords = {"gold"};
    cfg.password = "door";
    auto r = rig(cfg);
    cn::Q2ClientConfig first;
    first.password = "door";
    first.name = "first";
    cn::Q2ClientEnd& a = join(*r, first);
    run(*r, 80);
    CHECK_MSG(a.stage == cn::ClientStage::active, a.refused);
    cn::Q2ClientConfig second;
    second.password = given;
    second.name = "second";
    cn::Q2ClientEnd& b = join(*r, second);
    run(*r, 80);
    if (std::string(given) == "wrong") {
      CHECK(b.refused == "Password required or incorrect.\nConnection refused.\n");
    } else {
      CHECK_MSG(b.stage == cn::ClientStage::active, b.refused);
    }
  }
  cn::Q2NetConfig cfg;  // without the server's password, only the VIP password passes
  cfg.max_clients = 2;
  cfg.vip_slots = 1;
  cfg.vip_passwords = {"gold"};
  auto r = rig(cfg);
  join(*r, {});
  run(*r, 80);
  cn::Q2ClientEnd& b = join(*r, {});
  run(*r, 80);
  CHECK(b.stage == cn::ClientStage::dropped);
  CHECK(b.refused == "Server and reserved slots are full.\n");
}

// sv_idlekick_time 2: a player who presses nothing is dropped and told so; one who keeps moving
// stays.
TEST(an_idle_player_is_dropped) {
  cn::Q2NetConfig cfg;
  cfg.idle.limit_s = 2;
  auto r = rig(cfg);
  cn::Q2ClientConfig idle;
  idle.name = "idler";
  cn::Q2ClientEnd& a = join(*r, idle);
  cn::Q2ClientConfig busy;
  busy.name = "busy";
  busy.brain = [](int tick) {  // a step one way, then the other, every half second
    sh::MoveCmd m = forward(tick);
    if ((tick / 40) % 2 == 1) m.forward = static_cast<int16_t>(-m.forward);
    return m;
  };
  cn::Q2ClientEnd& b = join(*r, busy);
  run(*r, 400);  // 5.2 s
  CHECK(a.stage == cn::ClientStage::dropped);
  CHECK_MSG(b.stage == cn::ClientStage::active, b.refused);
  bool told = false;
  for (const std::string& l : r->server.log) told = told || l == "idler dropped: idling";
  CHECK(told);
}

// sv_idlekick_time "3 2 watch" and sv_talkdebt 2: the idle is warned, then made a watcher and left
// alone; a third line at once is refused to its sender alone.
TEST(an_idle_player_is_warned_then_watches_and_a_talker_waits) {
  cn::Q2NetConfig cfg;
  cfg.idle = {3, 2, true};
  cfg.talk_debt.limit_s = 2;
  auto r = rig(cfg);
  cn::Q2ClientConfig idle;
  idle.name = "idler";
  cn::Q2ClientEnd& a = join(*r, idle);
  cn::Q2ClientConfig busy;
  busy.name = "busy";
  busy.brain = [](int tick) {
    sh::MoveCmd m = forward(tick);
    if ((tick / 40) % 2 == 1) m.forward = static_cast<int16_t>(-m.forward);
    return m;
  };
  cn::Q2ClientEnd& b = join(*r, busy);
  run(*r, 100);
  for (const char* line : {"say one", "say two", "say three"}) cn::q2_client_command(b, line);
  run(*r, 700);  // over 9 s: long past a second limit
  auto heard = [](const cn::Q2ClientEnd& c, const std::string& part) {
    int n = 0;
    for (const std::string& l : c.prints) n += l.find(part) != std::string::npos;
    return n;
  };
  CHECK(heard(b, "busy: one") == 1 && heard(b, "busy: three") == 0);
  CHECK(heard(b, "You are talking too much. Wait ") == 1);
  CHECK(heard(a, "You are talking too much.") == 0);
  std::string told;
  for (const std::string& l : a.prints) told += l;
  CHECK_MSG(told.find("You will be moved to the spectators for idling in 2 seconds.") !=
                std::string::npos,
            told);
  CHECK_MSG(heard(a, "You will be moved") == 1, told);
  CHECK(heard(b, "idler was moved to the spectators for idling.") == 1);
  CHECK(a.stage == cn::ClientStage::active && b.stage == cn::ClientStage::active);
  int watching = 0;
  for (const cn::Q2NetClient& c : r->server.clients) watching += c.spectator;
  CHECK(watching == 1);
}

// sv_locked, set by the admin while the server runs: a newcomer is refused until it is unlocked.
TEST(a_locked_server_refuses_newcomers) {
  auto r = rig({});
  cn::Q2ClientEnd& a = join(*r, {});
  run(*r, 80);
  CHECK_MSG(a.stage == cn::ClientStage::active, a.refused);
  std::string out;
  CHECK(cn::q2_admin(r->server, "sv_locked 1", out) && r->server.cfg.locked);
  cn::Q2ClientEnd& b = join(*r, {});
  run(*r, 80);
  CHECK(b.refused == "Server is locked.\n");
  CHECK(cn::q2_admin(r->server, "sv_locked 0", out) && out == "Server unlocked.\n");
  cn::Q2ClientEnd& c = join(*r, {});
  run(*r, 80);
  CHECK_MSG(c.stage == cn::ClientStage::active, c.refused);
}

// sv_ruleset: a player on another ruleset is refused, one on it and a spectator come in, and the
// status record names it.
TEST(a_competition_server_refuses_a_player_on_another_ruleset) {
  cn::Q2NetConfig cfg;
  cfg.ruleset = "duel";
  auto r = rig(cfg);
  cn::Q2ClientConfig plain;
  cn::Q2ClientEnd& a = join(*r, plain);
  cn::Q2ClientConfig dueller;
  dueller.ruleset = "duel";
  cn::Q2ClientEnd& b = join(*r, dueller);
  cn::Q2ClientConfig watcher;
  watcher.spectator = true;
  cn::Q2ClientEnd& c = join(*r, watcher);
  run(*r, 80);
  CHECK(a.refused ==
        "This server requires the duel ruleset. Pick it in OPTIONS or type ruleset duel, then "
        "join again.\n");
  CHECK_MSG(b.stage == cn::ClientStage::active, b.refused);
  CHECK_MSG(c.refused.empty(), c.refused);
  CHECK(cn::q2_status_text(r->server).find("\\ruleset\\duel") != std::string::npos);
}

// A listed match behind a router is joined through the rendezvous by its session; one whose
// match has ended (the rendezvous knows no such session) is given up with that said, never asked
// forever at an address that answers nobody.
TEST(a_q2_reach_to_a_match_no_longer_listed_says_so) {
  gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
  const gn::Address rv_at = gn::sim_address(9, gn::kRendezvousPort);
  gn::Transport rv_port, client_port;
  gn::open_sim_transport(rv_port, net, rv_at);
  gn::Rendezvous rv;
  gn::rendezvous_init(rv, {}, rv_port);
  gn::open_sim_transport(client_port, net, gn::sim_address(1, 27901));
  cn::Q2ClientConfig cc;
  cc.native = true;
  cc.reach_session = 0x5eed;  // a session the rendezvous never had
  cc.rendezvous = rv_at;
  cn::Q2ClientEnd client;
  cn::q2_client_start(client, client_port, gn::sim_address(0, cn::kPortQ2), cc, 0);
  CHECK(client.tunnel && client.tunnel->reach);  // the reach begins at once
  for (int64_t now = 0; now < 15000000 && client.stage != cn::ClientStage::dropped; now += 13000) {
    gn::sim_advance(net, now);
    gn::rendezvous_update(rv, now);
    cn::q2_client_tick(client, now);
  }
  CHECK_MSG(client.stage == cn::ClientStage::dropped, "the client still waits for the match");
  CHECK_MSG(client.refused == "the match is no longer listed, it may have ended", client.refused);
}

// JOIN A GAME reads our own Quake II server's status reply as it reads any other's.
TEST(the_browser_reads_our_servers_status_reply) {
  cn::Q2NetConfig cfg;
  auto r = rig(cfg);
  cn::Q2ClientConfig plain;
  cn::Q2ClientEnd& a = join(*r, plain);
  run(*r, 80);
  CHECK_MSG(a.stage == cn::ClientStage::active, a.refused);
  const std::string reply = std::string("\xff\xff\xff\xffprint\n") + cn::q2_status_text(r->server);
  gn::ServerInfo info;
  CHECK_MSG(cn::q2_read_status(reinterpret_cast<const uint8_t*>(reply.data()), reply.size(), info),
            reply);
  CHECK_MSG(info.players == 1 && info.roster.size() == 1, reply);
  CHECK_MSG(!info.map.empty() && info.max_players > 0, reply);
}

TEST(renames_past_the_limit_are_refused_and_the_rest_told) {
  cn::Q2NetConfig cfg;
  cfg.names = {2, 60, 1};  // two renames a minute, everyone told
  auto r = rig(cfg);
  cn::Q2ClientConfig a_cfg, b_cfg;
  a_cfg.name = "renamer";
  b_cfg.name = "watcher";
  cn::Q2ClientEnd& a = join(*r, a_cfg);
  cn::Q2ClientEnd& b = join(*r, b_cfg);
  run(*r, 120);
  CHECK_MSG(a.stage == cn::ClientStage::active, a.refused);
  for (const char* name : {"one", "two", "three"}) {  // the user info as the client sends it
    std::string info;
    cn::info_set(info, "name", name);
    std::vector<uint8_t> m = {cn::kClcUserInfo};
    m.insert(m.end(), info.begin(), info.end());
    m.push_back(0);
    cn::channel_reliable(a.ch, m.data(), m.size());
    run(*r, 20);
  }
  auto heard = [](const cn::Q2ClientEnd& c, const std::string& line) {
    for (const std::string& l : c.prints)
      if (l == line) return true;
    return false;
  };
  CHECK(heard(b, "renamer changed name to one.\n"));
  CHECK(heard(b, "one changed name to two.\n"));
  CHECK(!heard(b, "two changed name to three.\n"));
  CHECK(heard(a, "You can't change your name too often.\n"));
  CHECK(r->server.clients[0].name == "two");
}

// sv_join_minping, sv_join_maxping: a newcomer's ping is the time from the challenge sent to the
// connect that brings it back. One out of the limits is told so; a spectator is let in; with none
// set anyone is.
TEST(a_newcomer_whose_ping_is_out_of_the_limits_is_refused) {
  struct Case {
    double latency_ms;
    int min, max;
    bool watches;
    const char* refused;  // "": let in
  };
  const Case cases[] = {
      {100, 0, 0, false, ""},
      {100, 0, 150, false, "takes players with a ping of 150 ms or less."},
      {100, 0, 280, false, ""},
      {100, 0, 150, true, ""},
      {5, 60, 0, false, "takes players with a ping of 60 ms or more."},
      {5, 0, 150, false, ""},
  };
  for (const Case& k : cases) {
    cn::Q2NetConfig cfg;
    cfg.join_ping = {k.min, k.max};
    auto r = rig(cfg);
    gn::LinkConditions link;
    link.latency_ms = k.latency_ms;
    r->net = gn::make_sim_network(7, link);
    gn::open_sim_transport(r->st, r->net, gn::sim_address(0, cn::kPortQ2));
    cn::Q2ClientConfig cc;
    cc.spectator = k.watches;
    cn::Q2ClientEnd& c = join(*r, cc);
    run(*r, 300);
    const std::string at = std::to_string(k.latency_ms) + " ms one way, " + std::to_string(k.min) +
                           ".." + std::to_string(k.max) + ": " + c.refused;
    CHECK_MSG((c.stage == cn::ClientStage::active) == (k.refused[0] == '\0'), at);
    CHECK_MSG(c.refused.find(k.refused) != std::string::npos, at);
  }
}
