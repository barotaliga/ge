// games/shooters_edge/games/q2/net/q2_pov_record.hpp: every player's own Quake II recording written
// by the server (sv_demo_pov). Two players on a small hall: with nothing lost each block the server
// wrote is the block in the player's own recording, byte for byte; over a lossy link the
// player's blocks are the server's with the lost ones left out; the files go into the demo
// folder's pov folder and are packed for the demo master.
//
// ge:summary Test: every player's own Quake II recording from the server, against the client's own
// ge:keywords test sv_demo_pov pov dm2 q2 byte-identical client-recording demo-master
// ge:skill net shooter replay
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "hub/upload.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/client/demos/pov_files.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge/games/q2/net/q2_pov_record.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace {

namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace gn = ge::net;
namespace sv = shooters_edge::server;
namespace cn = shooters_edge::net;

constexpr int kPlayers = 2;

std::shared_ptr<const br::Map> hall() {
  br::BrushWorld w;
  w.models.resize(1);
  auto box = [](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    return br::box_brush(lo, hi, sh::kSqSolid, "world/wall");
  };
  auto& m = w.models[0];
  m.push_back(box(-1024, -1024, -16, 1024, 1024, 0));
  m.push_back(box(-1040, -1024, -16, -1024, 1024, 256));
  m.push_back(box(1024, -1024, -16, 1040, 1024, 256));
  m.push_back(box(-1040, 1024, -16, 1040, 1040, 256));
  m.push_back(box(-1040, -1040, -16, 1040, -1024, 256));
  for (const char* at : {"-400 -400 24", "400 400 24"}) {
    br::Entity spot;
    spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}, {"angle", "0"}};
    w.entities.push_back(spot);
  }
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  return map;
}

// A .dm2's blocks, the end mark and the line that says when it began left out.
std::vector<std::vector<uint8_t>> blocks(const std::vector<uint8_t>& f) {
  std::vector<std::vector<uint8_t>> out;
  size_t at = 0;
  while (at + 4 <= f.size()) {
    uint32_t n = 0;
    std::memcpy(&n, f.data() + at, 4);
    at += 4;
    if (n == 0xFFFFFFFFu || at + n > f.size()) break;
    const std::string_view text(reinterpret_cast<const char*>(f.data()) + at, n);
    if (text.starts_with("\x0b//start ")) {
      at += n;
      continue;
    }
    out.emplace_back(f.begin() + static_cast<std::ptrdiff_t>(at),
                     f.begin() + static_cast<std::ptrdiff_t>(at + n));
    at += n;
  }
  return out;
}

struct Session {
  sv::RulesRunner rules;
  gn::SimNetwork net;
  gn::Transport st, ct[kPlayers];
  cn::Q2NetServer server;
  cn::Q2ClientEnd c[kPlayers];
  std::vector<uint8_t> own[kPlayers];
  int64_t now = 0;

  bool run(const gn::LinkConditions& link, const std::string& demos = "") {
    rules = sv::q2_runner(sv::make_q2_server({}));
    rules.console("deathmatch 1");
    sv::MapSpec map;
    map.name = "hall";
    map.brushes = hall();
    std::string error;
    if (!rules.start(map, error)) return false;
    net = gn::make_sim_network(7, link);
    gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortQ2));
    cn::Q2NetConfig cfg;
    cfg.mvd.demos = demos;
    cfg.unix_time = [] { return int64_t{902491200}; };
    if (!cn::q2_net_start(server, rules, st, cfg, error)) return false;
    // sv_demo_pov 1, as the server core turns it on (ServerGame::demo_pov)
    cn::q2_pov_set(server, true,
                   demos.empty() ? "" : (std::filesystem::path(demos) / "pov").string());
    for (int i = 0; i < kPlayers; i++) {
      gn::open_sim_transport(ct[i], net, gn::sim_address(uint32_t(i + 1), 27901));
      cn::Q2ClientConfig cc;
      cc.qport = uint16_t(101 + i);
      cc.name = "p" + std::to_string(i);
      cn::q2_client_start(c[i], ct[i], gn::sim_address(0, cn::kPortQ2), cc, 0);
      c[i].level_record = &own[i];  // as his `record` keeps the level
    }
    for (int f = 0; f < 700; f++) {  // about 9 s
      now += 13000;
      gn::sim_advance(net, now);
      for (cn::Q2ClientEnd& k : c) cn::q2_client_tick(k, now);
      cn::q2_net_frame(server, now);
    }
    for (cn::Q2ClientEnd& k : c) cn::q2_client_stop(k);
    for (int f = 0; f < 40; f++) {  // their goodbyes in
      now += 13000;
      gn::sim_advance(net, now);
      cn::q2_net_frame(server, now);
    }
    return server.pov != nullptr && server.pov->files.files == kPlayers;
  }

  // The server's file of the player whose own recording is `own[i]`.
  const shooters_edge::client::PovFinished* file_of(int i) const {
    for (const auto& f : server.pov->files.finished)
      if (f.name.find("pov-p" + std::to_string(i) + ".dm2") != std::string::npos) return &f;
    return nullptr;
  }
};

}  // namespace

TEST(with_nothing_lost_each_block_is_the_player_s_own) {
  Session s;
  gn::LinkConditions lan;
  CHECK(gn::conditions_preset("lan", lan));
  CHECK(s.run(lan));
  for (int i = 0; i < kPlayers; i++) {
    const auto* f = s.file_of(i);
    CHECK_MSG(f != nullptr, "p" + std::to_string(i));
    if (f == nullptr) continue;
    const auto mine = blocks(s.own[i]), theirs = blocks(f->bytes);
    CHECK_MSG(mine.size() > 80, std::to_string(mine.size()));
    // The server's file goes on past his last packet (the goodbye he never read): his is its start.
    CHECK_MSG(theirs.size() >= mine.size(),
              std::to_string(theirs.size()) + " < " + std::to_string(mine.size()));
    size_t same = 0;
    while (same < mine.size() && same < theirs.size() && mine[same] == theirs[same]) same++;
    CHECK_MSG(same == mine.size(), std::to_string(same) + " of " + std::to_string(mine.size()));
    CHECK(f->bytes.size() >= 4 && std::memcmp(f->bytes.data() + f->bytes.size() - 4,
                                              "\xff\xff\xff\xff", 4) == 0);  // the end mark
    const std::string_view text(reinterpret_cast<const char*>(f->bytes.data()), f->bytes.size());
    const size_t at = ge::classic::find_recorded_start(text);
    CHECK_MSG(
        at < text.size() && text.substr(at, ge::classic::kRecordedDate) == "1998-08-07T12:00:00Z",
        "the date it began");
  }
}

TEST(over_a_lossy_link_the_player_s_blocks_are_the_server_s_less_the_lost) {
  Session s;
  gn::LinkConditions link;
  link.loss = 0.05;
  CHECK(s.run(link));
  for (int i = 0; i < kPlayers; i++) {
    const auto* f = s.file_of(i);
    CHECK(f != nullptr);
    if (f == nullptr) continue;
    const auto mine = blocks(s.own[i]), theirs = blocks(f->bytes);
    size_t at = 0, found = 0;
    for (const auto& b : mine) {
      while (at < theirs.size() && theirs[at] != b) at++;
      if (at < theirs.size()) found++, at++;
    }
    CHECK_MSG(found == mine.size(), std::to_string(found) + " of " + std::to_string(mine.size()));
    CHECK_MSG(theirs.size() > mine.size(), "some were lost");
  }
}

TEST(the_files_go_into_the_pov_folder_and_reach_the_demo_master) {
  CHECK(cn::q2_game().demo_pov != nullptr);  // the server core's sv_demo_pov drives it
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "ge_q2_pov_test";
  std::filesystem::remove_all(dir);
  Session s;
  gn::LinkConditions lan;
  CHECK(gn::conditions_preset("lan", lan));
  CHECK(s.run(lan, dir.string()));
  CHECK(s.server.pov->files.errors.empty());
  std::vector<std::string> paths;
  for (std::string p; cn::q2_pov_take(s.server, p);) paths.push_back(p);
  CHECK_MSG(paths.size() == kPlayers, std::to_string(paths.size()));
  for (const std::string& p : paths) {
    std::filesystem::path dm2 = p;
    CHECK_MSG(std::filesystem::exists(dm2.replace_extension(".dm2")), dm2.string());
    CHECK(dm2.parent_path() == dir / "pov");
    std::ifstream f(p, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), {});
    std::string error;
    CHECK_MSG(ge::hub::upload_whole(bytes, error), error);
  }
  std::filesystem::remove_all(dir);
}

TEST(a_file_s_name_is_demo_name_pov_filled_as_quakeworld_s_are) {
  Session s;
  gn::LinkConditions lan;
  CHECK(gn::conditions_preset("lan", lan));
  CHECK(s.run(lan));
  // The default template: the date, the two players, the map, the mode, whose view.
  for (int i = 0; i < kPlayers; i++) {
    const auto* f = s.file_of(i);
    CHECK(f != nullptr);
    if (f == nullptr) continue;
    const std::string other = "p" + std::to_string(1 - i);
    CHECK_MSG(f->name.find("_p" + std::to_string(i) + "_vs_" + other + "_hall_1on1_pov-p" +
                           std::to_string(i) + ".dm2") != std::string::npos,
              f->name);
  }
  // The server's own template.
  shooters_edge::client::PovFiles files;
  files.name_template = "{game}_{map}_{player}";
  ge::replay::DemoNameFacts facts;
  facts.game = "q2";
  facts.map = "q2dm1";
  facts.pov = shooters_edge::client::pov_plain("Mr. Fixit");
  CHECK_MSG(shooters_edge::client::pov_stem(files, facts) == "q2_q2dm1_Mr._Fixit",
            shooters_edge::client::pov_stem(files, facts));
}
