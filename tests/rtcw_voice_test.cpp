// Voice chat in a Wolfenstein match of ours: who hears whom by side, by distance and as a watcher,
// a client that reads no voice sent none, and the talk kept in a player's own recording.
//
// ge:summary Tests of voice chat in a Wolfenstein match: sides, near, watchers, recordings, off
// ge:keywords rtcw voice-chat sv_voip sides near watchers recording stock-client test
// ge:skill net shooter
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/talk.hpp"
#include "net/sim_network.hpp"
#include "net/voice_codec.hpp"
#include "net/voice_trial.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_remote.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "temp_dir.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace fs = std::filesystem;
namespace gc = ge::classic;
namespace gn = ge::net;
namespace gs = ge::server;

constexpr uint16_t kPort = 27960;

// One of ours at a window of his own.
struct Soldier {
  gn::Transport port;
  cn::Remote end;
  ge::console::Button to_all, to_side, to_near;
  ge::console::Talk keys{
      .spec = {}, .voice_all = &to_all, .voice_team = &to_side, .voice_near = &to_near};
  std::map<int, int> frames;  // of voice, by who spoke them
  std::vector<uint8_t> recording;

  int slot() const {
    return cn::rtcw_joined(cn::rtcw_remote(end),
                           [](const auto& q) { return int(q.join->end.stream.game.client); });
  }
  bool talks() const { return cn::joined_end(end)->voice_on; }
  void types(const char* line) { cn::remote_command(end, line); }
};

// A hall with the two sides 400 units apart.
struct Hall {
  br::Map map;
  gn::SimNetwork net = gn::make_sim_network(3, {});
  gn::Transport port;
  gs::Server server;
  std::vector<std::unique_ptr<Soldier>> all;
  const std::vector<float> speech = gn::voice_trial_speech(7, 3.0, 140.0);
  size_t spoken = 0;
  bool open = false;

  explicit Hall(const char* voice) {
    const fs::path root = fs::temp_directory_path() / "ge_rtcw_voice";
    ge::test::clear_dir(root);
    br::BrushWorld world;
    world.models.resize(1);
    const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
    world.models[0].push_back(br::box_brush(lo, hi));
    const auto stand = [&world](const char* name, const char* at) {
      world.entities.push_back({{{"classname", name}, {"origin", at}}});
    };
    for (const char* at : {"-200 -80 24", "-200 80 24"}) stand("team_CTF_redspawn", at);
    for (const char* at : {"200 -80 24", "200 80 24"}) stand("team_CTF_bluespawn", at);
    stand("team_CTF_redplayer", "-200 0 24");
    stand("team_CTF_blueplayer", "200 0 24");
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    fs::create_directories(root / "main" / "maps");
    std::ofstream(root / "main" / "maps" / "mp_hall.bsp", std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    gn::open_sim_transport(port, net, gn::sim_address(0, kPort));
    gs::ServerConfig c;
    c.root = root.string();
    c.map = "mp_hall";
    c.maxclients = 8;
    for (const auto& [name, value] :
         std::map<std::string, std::string>{{"sv_voip", voice},
                                            {"g_warmup", "0"},
                                            {"g_redlimbotime", "1000"},
                                            {"g_bluelimbotime", "1000"}})
      c.rules[name] = value;
    open = gs::server_open(server, cn::rtcw_match_game(), c, &port, nullptr, why);
    CHECK_MSG(open, why);
  }
  Soldier& joins(const char* name, bool voice) {
    Soldier& s = *all.emplace_back(std::make_unique<Soldier>());
    gn::open_sim_transport(s.port, net, gn::sim_address(uint32_t(all.size()), kPort));
    s.end.game = [] { return cn::net_module("rtcw"); };
    s.end.talk = &s.keys;
    cn::JoinConfig cfg;
    cfg.name = name;
    cfg.voice = voice;
    cfg.live_mic = true;
    cn::remote_start(s.end, s.port, gn::sim_address(0, kPort), cfg);
    cn::joined_end(s.end)->level_record = &s.recording;
    return s;
  }
  void run(double seconds) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    std::vector<std::string> said;
    while (server.now_us < until) {
      const int64_t was = server.now_us;
      gs::server_frame(server);
      gn::sim_advance(net, server.now_us);
      const double step = double(server.now_us - was) * 1e-6;
      std::vector<float> mic(size_t(step * 48000));
      for (float& x : mic) x = speech[spoken++ % speech.size()];
      for (const auto& s : all) {
        cn::remote_mic(s->end, mic);
        if (!s->end.active) continue;
        if (cn::remote_step(s->end, step, said) == cn::RemoteStep::new_level)
          cn::net_module("rtcw")->remote_world(s->end, &map);
        for (const cl::DemoVoice& v : s->end.demo.state.voice) ++s->frames[v.sender];
      }
    }
  }
  // How much of `who`, speaking a second with `key` held, each of the others heard.
  void says(ge::console::Button& key) {
    for (const auto& s : all) s->frames.clear();
    key.held = 1;
    run(1);
    key.held = 0;
    run(0.5);
  }
  cn::RtcwMpServe& serve() { return cn::rtcw_match_serve(server.state); }
};

bool no_codec() {
  if (gn::voice_codec_available()) return false;
  ge::test::skip("this build has no voice codec");
  return true;
}

}  // namespace

TEST(voices_go_to_everyone_to_ones_side_and_to_those_near) {
  if (no_codec()) return;
  Hall m("1");
  if (!m.open) return;
  Soldier& axis = m.joins("Hans", true);
  Soldier& mate = m.joins("Karl", true);
  Soldier& ally = m.joins("Joe", true);
  Soldier& deaf = m.joins("Stock", false);
  m.run(3);
  axis.types("team r 0 3 0 0 1");
  mate.types("team r 0 3 0 0 1");
  ally.types("team b 0 4 0 0 1");
  deaf.types("team r 0 3 0 0 1");
  m.run(3);
  CHECK(axis.talks() && mate.talks() && ally.talks() && !deaf.talks());
  const int speaker = axis.slot();

  m.says(axis.to_all);
  CHECK(mate.frames[speaker] > 10 && ally.frames[speaker] > 10);
  CHECK(axis.frames.empty() && deaf.frames.empty());
  m.says(axis.to_side);
  CHECK(mate.frames[speaker] > 10 && ally.frames.empty());
  m.serve().voice.set.earshot = 250;  // the other side stands 400 away
  m.says(axis.to_near);
  CHECK(mate.frames[speaker] > 10 && ally.frames.empty());

  // One who mutes him hears nothing; one who watches hears what is said to everyone, no side's.
  mate.types(("vignore " + std::to_string(speaker)).c_str());
  ally.types("team s");
  m.run(1);
  m.says(axis.to_all);
  CHECK(mate.frames.empty());
  CHECK_MSG(ally.frames[speaker] > 10, std::to_string(ally.frames[speaker]));
  m.says(axis.to_side);
  CHECK(ally.frames.empty());

  // His recording keeps his own words and plays to its end.
  cl::Demo d;
  cl::rtcw_play_begin(d, gc::RtcwRelease::kMulti);
  d.bytes = axis.recording;
  d.bytes.insert(d.bytes.end(), 8, 0xff);
  int own = 0;
  std::string why;
  cl::DemoRead read = cl::DemoRead::frame;
  while ((read = cl::rtcw_play_next(d, why)) == cl::DemoRead::frame) {
    for (const cl::DemoVoice& v : d.state.voice) own += v.own ? 1 : 0;
    d.state.voice.clear();
  }
  CHECK_MSG(read == cl::DemoRead::end, why);
  CHECK_MSG(own > 40, std::to_string(own));
}

TEST(a_match_without_voice_offers_none_until_its_owner_switches_it_on) {
  if (no_codec()) return;
  Hall m("0");
  if (!m.open) return;
  Soldier& one = m.joins("Hans", true);
  Soldier& two = m.joins("Karl", true);
  m.run(3);
  m.says(one.to_all);
  CHECK(!one.talks() && two.frames.empty() && m.serve().voice.heard == 0);
  CHECK(cn::rtcw_match_game().console(m.server.state, "sv_voip 1"));
  m.run(1);
  m.says(one.to_all);
  CHECK(one.talks() && two.frames[one.slot()] > 10);
  CHECK(cn::rtcw_match_game().console(m.server.state, "sv_voip 0"));
  m.run(1);
  m.says(one.to_all);
  CHECK(!one.talks() && two.frames.empty());
}
