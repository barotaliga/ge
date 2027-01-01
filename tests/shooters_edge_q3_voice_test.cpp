// Voice chat on a Quake III Arena server of ours: windows that want it talk and hear, by the
// routes and mutes every game has; a client that never said it reads voice is sent no byte of it,
// and a server with voice off is told nothing. A recording keeps both sides of the talk.
//
// ge:summary Tests of voice chat between windows on a Quake III Arena server, and of stock clients
// ge:keywords test q3 voice-chat sv_voip ge_ext stock-client tail recording voicetarg mute
// ge:skill net shooter
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "console/talk.hpp"
#include "gen3/tail.hpp"
#include "gen3/text.hpp"
#include "net/sim_network.hpp"
#include "net/voice_codec.hpp"
#include "net/voice_trial.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/net/gen3_voice.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "temp_dir.hpp"

namespace {

using namespace shooters_edge::net;
namespace cl = shooters_edge::client;
namespace br = ge::bsp;
namespace gn = ge::net;
namespace gs = ge::server;
namespace con = ge::console;
namespace fs = std::filesystem;

// A floor with a place to start, as a loose file of an unchecked server's game folder.
fs::path game_folder() {
  const fs::path base = fs::temp_directory_path() / "ge_q3_voice";
  ge::test::clear_dir(base);
  br::BrushWorld world;
  const float lo[3] = {-1024, -1024, -64}, hi[3] = {1024, 1024, 0};
  world.models.push_back({br::box_brush(lo, hi)});
  for (const char* at : {"-200 0 32", "0 0 32", "200 0 32"}) {
    br::Entity spot;
    spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    world.entities.push_back(spot);
  }
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bytes, &error, br::Family::v46), error);
  fs::create_directories(base / "baseq3" / "maps");
  std::ofstream(base / "baseq3" / "maps" / "floor.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return base;
}

// One window on the server, its voice keys, and what it heard: frames by talker.
struct Seat {
  gn::Transport port;
  Remote remote;
  con::Button all, team, nearby;
  con::Talk talk{.spec = {}, .voice_all = &all, .voice_team = &team, .voice_near = &nearby};
  std::map<int, int> heard;
  std::vector<uint8_t> kept;  // the level for `record`
  int tails = 0;              // messages that came with anything behind their end
  size_t spoken = 0;
};

struct Match {
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port;
  gs::Server server;
  std::vector<std::unique_ptr<Seat>> seats;
  std::vector<float> speech = gn::voice_trial_speech(5, 4.0, 120.0);

  explicit Match(const char* voip) {
    gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
    gs::ServerConfig c;
    c.root = game_folder().string();
    c.map = "floor";
    c.maxclients = 4;
    c.created["sv_pure"] = "0";
    c.created["sv_voip"] = voip;
    std::string error;
    CHECK_MSG(gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error), error);
  }
  Seat& join(const char* name, bool voice) {
    seats.push_back(std::make_unique<Seat>());
    Seat& s = *seats.back();
    gn::open_sim_transport(s.port, net, gn::sim_address(uint32_t(seats.size()), kPortQ3));
    s.remote.game = [] { return net_module("q3"); };
    s.remote.talk = &s.talk;
    JoinConfig cfg;
    cfg.name = name;
    cfg.voice = voice;
    cfg.live_mic = true;
    remote_start(s.remote, s.port, gn::sim_address(0, kPortQ3), cfg);
    joined_end(s.remote)->level_record = &s.kept;
    // Every message as it came off the wire.
    auto& end = q3_remote(s.remote).join->end;
    end.on_message = [&s, stream = end.stream](int32_t n, std::span<const uint8_t> m) mutable {
      ge::gen3::MessageNews news;
      std::string why;
      CHECK_MSG(ge::gen3::read_server_message(stream, n, m, news, why), why);
      s.tails += news.tail.empty() ? 0 : 1;
    };
    return s;
  }
  // The match run on; whoever holds a voice key speaks into the microphone.
  void run(double seconds) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      const int64_t before = server.now_us;
      gn::sim_advance(net, server.now_us);
      gs::server_frame(server);
      const double step = double(server.now_us - before) * 1e-6;
      for (auto& s : seats) {
        std::vector<float> mic(size_t(step * 48000));
        for (float& x : mic) x = speech[s->spoken++ % speech.size()];
        remote_mic(s->remote, mic);
        std::vector<std::string> said;
        if (s->remote.active) remote_step(s->remote, step, said);
        for (const cl::DemoVoice& v : s->remote.demo.state.voice) s->heard[v.sender]++;
      }
    }
  }
  void type(const std::string& line) { CHECK(q3_dedicated_game().console(server.state, line)); }
  Q3Serve& serve() { return q3_dedicated_serve(server.state); }
};

int slot_of(const Seat& s) { return q3_remote(s.remote).join->end.stream.game.client; }

std::string info_sent(const Seat& s) { return q3_remote(s.remote).join->end.config.info; }

}  // namespace

TEST(windows_talk_and_a_client_that_reads_no_voice_is_sent_none) {
  if (!gn::voice_codec_available()) {
    ge::test::skip("this build has no voice codec");
    return;
  }
  Match m("1");
  Seat& ann = m.join("ann", true);
  Seat& bob = m.join("bob", true);
  Seat& stock = m.join("stock", false);
  m.run(3);
  CHECK(joined_end(ann.remote)->voice_on && joined_end(bob.remote)->voice_on);
  CHECK(!joined_end(stock.remote)->voice_on);
  CHECK(!gen3_says_voice(info_sent(stock)));
  const int a = slot_of(ann), b = slot_of(bob);

  // To everyone: the other window hears him, he himself and the stock client do not.
  ann.all.held = 1;
  m.run(2);
  ann.all.held = 0;
  m.run(0.5);
  CHECK_MSG(bob.heard[a] > 20, std::to_string(bob.heard[a]));
  CHECK(ann.heard.empty());
  CHECK(bob.tails > 20 && stock.tails == 0 && stock.heard.empty());

  // To his team, which is everyone in a match with no sides, and never one who watches. Near:
  // whoever stands near.
  const auto team_heard = [&] {
    bob.heard.clear();
    ann.team.held = 1;
    m.run(1);
    ann.team.held = 0;
    m.run(0.5);
    return bob.heard[a];
  };
  CHECK(team_heard() > 10);
  remote_command(bob.remote, "team spectator");
  m.run(0.5);
  CHECK(team_heard() == 0);
  remote_command(bob.remote, "team free");
  m.run(6);  // the game makes him wait between two changes
  bob.nearby.held = 1;
  m.run(1);
  bob.nearby.held = 0;
  m.run(0.5);
  CHECK(ann.heard[b] > 10);
  m.serve().voice.set.earshot = 1;
  ann.heard.clear();
  bob.nearby.held = 1;
  m.run(1);
  bob.nearby.held = 0;
  CHECK(ann.heard.empty());

  // One who mutes everybody hears nobody.
  remote_command(bob.remote, "muteall");
  m.run(0.3);
  bob.heard.clear();
  ann.all.held = 1;
  m.run(1);
  ann.all.held = 0;
  m.run(0.5);
  CHECK(bob.heard.empty());

  // What he recorded holds what he said and what he heard, and reads to its end.
  cl::Demo d;
  cl::q3_play_begin(d);
  d.bytes = ann.kept;
  d.bytes.insert(d.bytes.end(), 8, 0xff);
  int own = 0, others = 0, frames = 0;
  std::string error;
  cl::DemoRead read;
  while ((read = cl::next_q3(d, error)) == cl::DemoRead::frame) {
    frames++;
    for (const cl::DemoVoice& v : d.state.voice) (v.own ? own : others)++;
    d.state.voice.clear();
  }
  CHECK_MSG(read == cl::DemoRead::end && frames > 100, error);
  CHECK_MSG(own > 20 && others > 10, std::to_string(own) + " " + std::to_string(others));
}

TEST(a_server_without_voice_is_told_nothing_until_it_is_switched_on) {
  if (!gn::voice_codec_available()) {
    ge::test::skip("this build has no voice codec");
    return;
  }
  Match m("0");
  Seat& ann = m.join("ann", true);
  Seat& bob = m.join("bob", true);
  m.run(3);
  ann.all.held = 1;
  m.run(1);
  const auto& strings = q3_remote(ann.remote).join->end.stream.game.strings;
  const std::string& info = strings[size_t(ge::gen3::kCsServerInfo)];
  CHECK_MSG(!info.empty() && info.find("ge_ext") == std::string::npos, info);
  CHECK(info_sent(ann).find("ge_ext") == std::string::npos);
  CHECK(bob.tails == 0 && bob.heard.empty() && m.serve().voice.heard == 0);

  // Switched on while they play: the talk starts; off again: it ends.
  m.type("sv_voip 1");
  m.run(2);
  CHECK(bob.heard[slot_of(ann)] > 10);
  m.type("sv_voip 0");
  m.run(1);
  bob.heard.clear();
  m.run(1);
  CHECK(bob.heard.empty() && !joined_end(ann.remote)->voice_on);
  CHECK(!gen3_says_voice(info_sent(ann)));
}
