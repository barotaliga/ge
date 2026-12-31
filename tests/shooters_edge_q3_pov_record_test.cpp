// games/shooters_edge/games/q3/net/q3_pov_record.hpp: every player's own Quake III Arena recording
// written by the server (sv_demo_pov). Two players join a dedicated server, each recording from
// his join: with nothing lost the server's file of each is his own, byte for byte, from his game
// state to the end mark; the
// files land in the demo folder's pov folder and are packed for the demo master.
//
// ge:summary Test: every player's own Quake III Arena recording from the server, against his own
// ge:keywords test sv_demo_pov pov dm_68 q3 byte-identical client-recording demo-master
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

#include "bsp/write.hpp"
#include "check.hpp"
#include "hub/upload.hpp"
#include "net/sim_network.hpp"
#include "server/pov_record.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"

using namespace shooters_edge::net;

namespace {
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;
namespace br = ge::bsp;

fs::path install(const char* name) {
  const fs::path base = fs::temp_directory_path() / name;
  fs::remove_all(base);
  br::Fixture halls = br::sample_fixture();
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 64"}};
  halls.entities.push_back(spot);
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(br::write_bsp(halls, br::Family::v46, &map, &error), error);
  fs::create_directories(base / "baseq3" / "maps");
  std::ofstream(base / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(map.data()), std::streamsize(map.size()));
  return base;
}

struct Block {
  int32_t sequence = 0;
  std::vector<uint8_t> bytes;
  bool operator==(const Block&) const = default;
};

// A .dm_68's blocks up to its end mark.
std::vector<Block> blocks(const std::vector<uint8_t>& f) {
  std::vector<Block> out;
  size_t at = 0;
  while (at + 8 <= f.size()) {
    int32_t seq = 0, n = 0;
    std::memcpy(&seq, f.data() + at, 4);
    std::memcpy(&n, f.data() + at + 4, 4);
    at += 8;
    if (seq == -1 || n < 0 || at + size_t(n) > f.size()) break;
    out.push_back({seq, {f.begin() + std::ptrdiff_t(at), f.begin() + std::ptrdiff_t(at) + n}});
    at += size_t(n);
  }
  return out;
}

std::vector<uint8_t> read_file(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

}  // namespace

TEST(each_player_s_file_from_the_server_is_his_own_whole_and_reaches_the_demo_master) {
  const fs::path base = install("ge_q3_pov_test");
  gn::SimNetwork net = gn::make_sim_network(4, {});
  gn::Transport port, ports[2];
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  gs::Server server;
  gs::ServerConfig c;
  c.root = base.string();
  c.map = "hall";
  c.maxclients = 4;
  std::string error;
  CHECK_MSG(gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error), error);
  // sv_demo_pov 1: the server core turns the game's writer on, into baseq3/demos/pov
  const std::string said = gs::pov_sync(server, 1, base / "baseq3");
  CHECK_MSG(said.find("every player's own recording goes to") != std::string::npos, said);
  std::unique_ptr<Q3Join> joins[2];
  for (int i = 0; i < 2; i++) {
    gn::open_sim_transport(ports[i], net, gn::sim_address(uint32_t(i + 1), kPortQ3));
    joins[i] = std::make_unique<Q3Join>();
    Q3ClientConfig cc;
    cc.info = std::string("\\name\\Player") + char('A' + i) + "\\rate\\25000\\snaps\\20";
    cc.packs = q3_dedicated_serve(server.state).host.end.packs;
    q3_join_start(*joins[i], ports[i], cc, gn::sim_address(0, kPortQ3), true,
                  uint64_t{7} + uint64_t(i), server.now_us);
    q3_client_record(joins[i]->end);  // his own recording, from the join
  }
  const auto run = [&](double seconds, bool playing) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      gn::sim_advance(net, server.now_us);
      const int32_t now = int32_t(server.now_us / 1000);
      for (int i = 0; i < 2 && playing; i++) {
        Q3Join& j = *joins[i];
        q3_join_frame(j, server.now_us);
        j.end.events.clear();
        if (j.end.stage >= Q3ClientStage::primed)
          q3_client_move(j.end, q3_scripted_move(j.end, i, now, now, true), now);
        q3_join_flush(j, server.now_us);
      }
      gs::server_frame(server);
    }
  };
  run(6, true);
  std::vector<uint8_t> own[2];
  for (int i = 0; i < 2; i++) {
    q3_client_record_stop(joins[i]->end);
    own[i] = joins[i]->end.recording.bytes;
    q3_client_disconnect(joins[i]->end, int32_t(server.now_us / 1000));
    q3_join_flush(*joins[i], server.now_us);
  }
  run(1, false);  // the goodbyes in
  const fs::path dir = base / "baseq3" / "demos" / "pov";
  std::vector<std::string> paths;
  for (std::string p; q3_dedicated_game().recording_done(server.state, p);) paths.push_back(p);
  CHECK_MSG(paths.size() == 2, std::to_string(paths.size()));
  for (int i = 0; i < 2; i++) {
    const std::string name = std::string("Player") + char('A' + i);
    fs::path file;
    for (const auto& e : fs::directory_iterator(dir))
      if (e.path().filename().string().ends_with("_pov-" + name + ".dm_68"))
        file = e.path();  // both names are in each file's versus part: match the pov one
    CHECK_MSG(!file.empty(), name);
    if (file.empty()) continue;
    // The one who went last is named with the other too, not as if he had played alone.
    CHECK_MSG(file.filename().string().find("1on1") != std::string::npos, file.filename().string());
    // The server's says when it began; his own is given the same date to be held against it.
    const std::vector<uint8_t> its = read_file(file);
    const std::string_view text(reinterpret_cast<const char*>(its.data()), its.size());
    const size_t dated = ge::classic::find_recorded_start(text);
    CHECK_MSG(dated < text.size(), name + ": no date");
    if (dated >= text.size()) continue;
    const std::string date(text.substr(dated, ge::classic::kRecordedDate));
    ge::classic::mark_game_state_start(own[i], 0, "//start " + date + "\n");
    const auto mine = blocks(own[i]), theirs = blocks(read_file(file));
    CHECK_MSG(mine.size() > 50, std::to_string(mine.size()));
    size_t same = 0;
    while (same < mine.size() && same < theirs.size() && mine[same] == theirs[same]) same++;
    CHECK_MSG(same == mine.size(), name + ": " + std::to_string(same) + " of " +
                                       std::to_string(mine.size()) + " alike (server " +
                                       std::to_string(theirs.size()) + ")");
    CHECK_MSG(read_file(file) == own[i], name + ": the whole file is his own");  // end mark too
    fs::path ged = file;
    const std::vector<uint8_t> packed = read_file(ged.replace_extension(".ged"));
    CHECK_MSG(ge::hub::upload_whole(packed, error), error);
  }
  gs::server_close(server);
  fs::remove_all(base);
}
