// games/shooters_edge/net/serverstatus.hpp: an answer of either game read into the block
// serverstatus prints (info keys padded, players by score), and the command's refusals.
//
// ge:summary Test: serverstatus's block for both games' answers and refusals; download's checks
// ge:keywords test serverstatus status-response players score ping
// ge:skill net testing
#include "shooters_edge/games/q1/net/q1_join.hpp"
#include "shooters_edge/net/serverstatus.hpp"

#include <chrono>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "net/transport.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_downloads.hpp"
#include "shooters_edge/net/remote.hpp"

namespace cn = shooters_edge::net;

TEST(quake2_answer_prints_info_then_players_by_score) {
  std::vector<std::string> out;
  CHECK(cn::format_status("10.0.0.2:27910",
                          "\\hostname\\Base\\mapname\\q2dm1\n3 50 \"low\"\n12 40 \"high\"\n", out));
  CHECK(out.size() == 8);
  CHECK(out[0] == "Status response from 10.0.0.2:27910");
  CHECK(out[1].empty());
  CHECK(out[2] == "hostname             Base");
  CHECK(out[3] == "mapname              q2dm1");
  CHECK(out[4].empty());
  CHECK(out[5] == "Num Score Ping Name");
  CHECK(out[6] == "  1    12   40 high");
  CHECK(out[7] == "  2     3   50 low");
}

TEST(quakeworld_answer_reads_frags_and_ping) {
  std::vector<std::string> out;
  CHECK(cn::format_status("h:27500", "\\hostname\\qw\n5 21 10 33 \"bob\" \"base\" 4 4 \"red\"\n",
                          out));
  CHECK(out.back() == "  1    21   33 bob");
}

TEST(quake3_is_asked_with_getstatus_and_its_answer_read) {
  CHECK(cn::status_ask_packet("q3") == std::string("\xff\xff\xff\xffgetstatus\n"));
  CHECK(cn::status_ask_packet("q2") == std::string("\xff\xff\xff\xffstatus\n"));
  std::string text;
  const std::string answer =
      "\xff\xff\xff\xffstatusResponse\n\\sv_hostname\\noname\\mapname\\q3dm17\n"
      "7 33 \"Ann\"\n2 50 \"Bob\"\n";
  CHECK(cn::status_answer_text(answer, text));
  std::vector<std::string> out;
  CHECK(cn::format_status("127.0.0.1:27960", text, out));
  CHECK(out.size() == 8 && out[2] == "sv_hostname          noname");
  CHECK(out[6] == "  1     7   33 Ann" && out[7] == "  2     2   50 Bob");
  // Each older game's header too, and anything else refused.
  CHECK(cn::status_answer_text(std::string("\xff\xff\xff\xffprint\n\\a\\b\n"), text) &&
        text == "\\a\\b\n");
  CHECK(cn::status_answer_text(std::string("\xff\xff\xff\xffn\\a\\b\n"), text));
  CHECK(!cn::status_answer_text(std::string("\xff\xff\xff\xffinfoResponse\n\\a\\b"), text));
  CHECK(!cn::status_answer_text("statusResponse\n", text));
}

TEST(not_an_answer_and_bad_info) {
  std::vector<std::string> out;
  CHECK(!cn::format_status("h", "hello\n", out));
  CHECK(out.empty());
  CHECK(cn::format_status("h", "\\odd\n", out));  // a key with no value: not valid
  CHECK(out[2] == "hostname             badinfo");
}

TEST(command_needs_an_address_and_reads_it) {
  ge::console::Console con{false};
  cn::Remote r;
  cn::add_remote_commands(con, r);
  con.execute("serverstatus");
  CHECK(con.output().back() == "Usage: serverstatus [address]");
  con.execute("serverstatus not..an..address..");
  CHECK(con.output().back() == "Bad address: not..an..address..");
}

TEST(an_unanswered_ask_is_sent_again_at_the_games_resend_time) {
  namespace gn = ge::net;
  gn::Transport quiet;  // a server that hears and never answers
  std::string why;
  if (!gn::open_udp_transport(quiet, gn::ipv4(127, 0, 0, 1, 0), &why)) return;  // no sockets here
  ge::console::Console con{false};
  cn::Remote r;
  cn::add_remote_commands(con, r);
  r.setting = [](const std::string& name) {  // in place of the console's
    return name == "cl_serverstatusresendtime" ? std::string("20") : std::string();
  };
  con.execute("serverstatus " + gn::to_string(quiet.local));
  CHECK(r.status_ask != nullptr && r.status_ask->resend_s == 0.02);
  // The first, then again every 20 ms. A busy machine may hold this process still for longer than
  // that, and what is owed meanwhile is one ask and never several, so the third is waited for as
  // long as the game waits for an answer, and none may come sooner than its time.
  int heard = 0;
  std::vector<std::string> said;
  const auto start = std::chrono::steady_clock::now();
  std::chrono::duration<double> took{0};
  while (heard < 3 && took.count() < cn::kStatusWaitS) {
    cn::serverstatus_step(r, 0, said);
    uint8_t buf[256];
    gn::Address from;
    while (gn::transport_receive(quiet, buf, sizeof buf, from, 0) >= 0) heard++;
    took = std::chrono::steady_clock::now() - start;
  }
  CHECK_MSG(heard >= 3, std::to_string(heard));
  CHECK_MSG(took.count() > 0.035, std::to_string(took.count()));  // two waits of 20 ms, less a hair
  CHECK(said.empty());
  gn::close_transport(quiet);
}

TEST(download_checks_the_path_and_queues_it) {
  ge::console::Console con{false};
  cn::Remote r;
  cn::add_remote_commands(con, r);
  con.execute("download maps/q2dm1.bsp");
  CHECK(con.output().back() == "Must be connected to a server.");
  con.execute("skins");
  CHECK(con.output().back() == "Must be in a level to load skins.");
  r.active = true;  // a QuakeWorld game joined (no Quake II client): its skins read again too
  r.joined = &shooters_edge::net::q1_net_module;  // a QuakeWorld server joined
  r.demo.state.map = "maps/dm2.bsp";
  r.demo.state.names[1] = "bob";
  r.demo.state.skins[1] = "red";
  con.execute("skins");
  CHECK(r.kept && con.output().back() == "client 1: bob\\red --> red");
  r.active = false;
  cn::Q2ClientEnd c;
  c.fetching = "maps/q2dm8.bsp";  // a fetch under way: the next waits behind it
  CHECK(cn::q2_download(c, "pics/colormap.pcx") == "");
  CHECK(c.fetch_queue.size() == 1 && c.fetch_queue[0] == "pics/colormap.pcx");
  CHECK(cn::q2_download(c, "PICS/ColorMap.PCX") == "File exists");  // lowered, already queued
  CHECK(cn::q2_download(c, "maps/q2dm8.bsp") == "File exists");     // the one coming
  CHECK(cn::q2_download(c, "config.cfg") == "Invalid quake path");
  CHECK(cn::q2_download(c, "maps/q2dm1.exe") == "Invalid quake path");
  CHECK(cn::q2_download(c, "maps/../q2dm1.bsp") == "Invalid quake path");
  CHECK(cn::q2_download(c, "save/game.txt") == "Operation not permitted");
  CHECK(cn::q2_download(c, "maps/" + std::string(60, 'a') + ".bsp") == "File name too long");
}
