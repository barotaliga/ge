// Tests: Shooter's Edge's dedicated server recorded by the server core (engine/server/record.hpp)
// and played back (engine/server/playback.hpp) through Quake's broadcast and watch
// hooks (games/shooters_edge/games/q1/net/qw_game_tv.hpp). A match of sebot clients on the halls,
// served on the simulated network, is recorded with a keyframe every 2 s; played back, every slot's
// view equals the live server's at every frame, from the start and after a seek into the middle.
// Offline (no port, no endpoint) there is no broadcast, and a recording is refused.
//
// ge:summary Tests: the classic dedicated server's match recorded and played back from every view
// ge:keywords test classic-game record playback player-view seek keyframe multiview server-record
// ge:skill net replay testing
#include <string>
#include <vector>

#include "bot/q1/server_beside.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "server/playback.hpp"
#include "server/record.hpp"
#include "server/server.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_export.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"

namespace cl = shooters_edge::client;
namespace gn = ge::net;
namespace sv = ge::server;
namespace se = shooters_edge::net;

namespace {

constexpr int kSlots = 8;

sv::ServerConfig arena() {
  sv::ServerConfig c;
  c.hostname = "Arena Night";
  c.map = "arena";  // the halls when hosted with sebot clients
  c.maxclients = kSlots;
  c.seed = 5;
  return c;
}

}  // namespace

TEST(a_classic_match_plays_back_as_every_player_saw_it) {
  shooters_edge::net::ServerBeside r;
  sv::Server& s = r.s;
  std::string error;
  CHECK_MSG(shooters_edge::net::server_beside_open(r, arena(), "ge_se_qw_record_server",
                                                   {{"", 4, 4}}, error),
            error);
  CHECK_MSG(shooters_edge::net::server_beside_wait(r, error), error);
  const sv::ServerGame& g = se::qw_game();
  // A second of the match before the recording begins.
  for (int f = 0; f < 77; f++) shooters_edge::net::server_beside_frame(r);
  sv::Recording rec;
  rec.keyframe_seconds = 2;
  CHECK_MSG(sv::record_begin(rec, s, error), error);
  std::vector<std::vector<std::vector<uint8_t>>> live;
  int seen = 0;
  const auto views = [&] {
    std::vector<std::vector<uint8_t>> row(kSlots);
    for (int p = 0; p < kSlots; p++) {
      g.player_view(s.state, p, row[static_cast<size_t>(p)]);
      if (row[static_cast<size_t>(p)].size() > 1) seen++;
    }
    live.push_back(std::move(row));
  };
  views();
  const int frames = 77 * 7;
  for (int f = 0; f < frames; f++) {
    shooters_edge::net::server_beside_frame(r);
    sv::record_frame(rec, s);
    views();
  }
  sv::record_finish(rec, s);
  shooters_edge::net::server_beside_close(r);
  CHECK_MSG(seen > frames * 3, std::to_string(seen) + " views of a player in play");

  sv::Playback pb;
  CHECK_MSG(sv::playback_open(pb, g, rec.bytes, error), error);
  CHECK_MSG(static_cast<int>(pb.frames.size()) == frames,
            std::to_string(pb.frames.size()) + " frames");
  CHECK_MSG(pb.keys.size() >= 3, std::to_string(pb.keys.size()) + " keyframes");
  int wrong = 0, first = -1;
  const auto same = [&](int64_t frame) {
    for (int p = 0; p < kSlots; p++) {
      std::vector<uint8_t> v;
      sv::playback_view(pb, p, v);
      if (v != live[static_cast<size_t>(frame)][static_cast<size_t>(p)]) {
        if (first < 0) first = static_cast<int>(frame) * 100 + p;
        wrong++;
      }
    }
  };
  same(0);
  while (sv::playback_step(pb, error)) same(pb.at);
  CHECK_MSG(error.empty(), error);
  CHECK_MSG(wrong == 0, std::to_string(wrong) + " views differ, the first at frame*100+slot " +
                            std::to_string(first));
  for (const int64_t at : {1, 160, 300, 461, frames}) {
    CHECK_MSG(sv::playback_seek(pb, at, error), error);
    same(at);
  }
  CHECK_MSG(wrong == 0, std::to_string(wrong) + " views differ after a seek");

  // THE SAME FILE IN A PLAYER'S HANDS: the window opens it as the multiview demo it carries, every
  // frame reads to the end, and each player's own recording comes out of it.
  std::vector<uint8_t> mvd;
  CHECK_MSG(cl::unpack_demo(rec.bytes, mvd, error) && error.empty(), error);
  CHECK(cl::is_multiview(mvd));
  cl::Demo demo;
  CHECK_MSG(cl::open_demo(rec.bytes, demo, error), error);
  int read = 0;
  cl::DemoRead last = cl::DemoRead::frame;
  while ((last = cl::next_frame(demo, error)) == cl::DemoRead::frame) read++;
  CHECK_MSG(last == cl::DemoRead::end && read > frames / 2,
            std::to_string(read) + " read " + error);
  std::vector<cl::ExportedView> own;
  CHECK_MSG(cl::export_views(mvd, -1, cl::DemoFormat::client, own, error), error);
  CHECK_MSG(own.size() == 4, std::to_string(own.size()) + " players' recordings");
}

TEST(an_offline_classic_server_has_nothing_to_record) {
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, se::qw_game(), arena(), nullptr, nullptr, error), error);
  sv::Recording rec;
  CHECK(!sv::record_begin(rec, s, error));
  CHECK_MSG(error.find("has no broadcast for what it is playing now") != std::string::npos, error);
  sv::server_close(s);
}
