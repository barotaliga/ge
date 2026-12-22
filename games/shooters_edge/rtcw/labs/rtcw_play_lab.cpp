// A campaign level played through by the tester (rtcw/server/rtcw_tester.hpp): in the player's
// slot, by commands alone, from the level's start to the exit its script leads to, its scene cut
// short as a person would. The same level and skill play the same way every time, and `kGoldens`
// holds him to it.
//
// ge:summary Lab: a Return to Castle Wolfenstein campaign level played through by a bot
// ge:keywords lab rtcw campaign playthrough tester escape1 changelevel objectives golden
// ge:skill shooter labs bots
#include <array>
#include <bit>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "lab/lab.hpp"
#include "save/xxh64.hpp"
#include "shooters_edge/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

namespace {

namespace br = ge::brush;
namespace content = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sv = shooters_edge::server;

constexpr int32_t kStep = 50, kStart = 1000;

// The levels played through, each by the number its trail comes to: the packs are the player's own,
// so no committed digest can hold them.
struct Golden {
  std::string_view map;
  int32_t skill;
  uint64_t trail;
};
constexpr std::array<Golden, 1> kGoldens = {{{"escape1", 1, 0xbc005dd76ca681e0}}};

void run(gl::Lab& lab) {
  const std::string root = lab.arg("content");
  if (root.empty()) {
    lab.note("rtcw-play: no --content, so there is no level to play");
    return;
  }
  content::SearchPath files;
  std::string error;
  if (!shooters_edge::labs::rtcw_lab_files(root, false, files, error)) {
    lab.fail("rtcw-play: " + error, "next: point --content at the folder that holds main/");
    return;
  }
  const std::string name = lab.arg("map");
  std::vector<uint8_t> store;
  br::Map map;
  const auto bytes = content::find_file(files, "maps/" + name + ".bsp", store);
  if (bytes.empty() || !br::read_bsp(bytes, &map, &error)) {
    lab.fail("rtcw-play: no map " + name + " " + error, "next: name a map of the packs");
    return;
  }
  br::BrushTracer tracer(map);
  auto rules = std::make_unique<sv::RtcwGameRules>();
  sv::RtcwGameRules& r = *rules;
  r.set.max_clients = 8;
  r.set.skill = std::stoi(lab.arg("skill"));
  shooters_edge::labs::rtcw_lab_campaign(files, name, r.set);
  if (!sv::rtcw_rules_start(r, map.entity_text, sv::rtcw_brush_collide(tracer), kStart, 1)) {
    lab.fail("rtcw-play: " + r.fault, "next: ge test rtcw_serve_test");
    return;
  }
  sv::rtcw_rules_connect(r, 0, "\\name\\BJ\\cg_autoactivate\\1", true);
  sv::rtcw_rules_begin(r, 0);
  sv::RtcwTester t;
  t.plan = sv::rtcw_tester_plan(name);
  const bool talk = std::stoi(lab.arg("trace")) != 0;
  const int32_t end = kStart + std::stoi(lab.arg("seconds")) * 1000;
  int32_t now = kStart;
  size_t said = 0;
  uint64_t trail = 0;  // every place he was at, in one number
  while (now < end && r.campaign.leave == sv::RtcwLeaveNow::kNothing && t.fault.empty()) {
    sv::rtcw_rules_frame(r, now += kStep);
    sv::rtcw_tester_hears(r, t, 0);
    const gc::RtcwPlayerState& ps = r.game.clients[0];
    const gc::RtcwCommand cmd = sv::rtcw_tester_think(r, t, 0);
    if (talk && (now % 1000 == 0 || said != t.step)) {
      std::printf(
          "%6d step %zu %s at %.0f %.0f %.0f health %d gun %d enemy %d barred %d way %zu/%zu\n",
          now, t.step, t.step < t.plan.size() ? std::string(t.plan[t.step].name).c_str() : "-",
          double(ps.origin[0]), double(ps.origin[1]), double(ps.origin[2]),
          ps.stats[gc::kRtcwStatHealth], ps.weapon, t.enemy, t.barred, t.way_at, t.way.size());
      said = t.step;
    }
    sv::rtcw_rules_move(r, 0, cmd);
    trail = ge::save::xxh64(ps.origin, sizeof ps.origin, trail);
    if (ps.stats[gc::kRtcwStatHealth] <= 0) break;
  }
  lab.metric("steps", double(t.step), "count");
  lab.metric("time", now - kStart, "ms");
  lab.metric("health", r.game.clients[0].stats[gc::kRtcwStatHealth], "points");
  lab.metric("objectives", std::popcount(r.campaign.mission.met), "count");
  lab.metric("left", r.campaign.leave != sv::RtcwLeaveNow::kNothing ? 1 : 0, "count");
  std::array<char, 17> text{};
  std::snprintf(text.data(), text.size(), "%016llx", static_cast<unsigned long long>(trail));
  lab.note("trail " + std::string(text.data()));
  if (!t.fault.empty())
    lab.fail("rtcw-play: " + t.fault, "next: mend the level's plan in its rtcw_tester_plans_*.cpp");
  for (const Golden& g : kGoldens)
    if (g.map == name && g.skill == r.set.skill && now < end && g.trail != trail)
      lab.fail("rtcw-play: " + name + " was not played as it was recorded",
               "next: --trace=1 says where he went; a change meant to move him rewrites kGoldens");
}

const gl::LabSpec kSpec{
    "rtcw-play",
    gl::LabKind::sim,
    "plugin:classic",
    "games/shooters_edge/rtcw/server/rtcw_tester.hpp (a campaign level played through by a bot)",
    "shooter",
    "Can a campaign level of Return to Castle Wolfenstein be played from its start to its exit?",
    {
        {"content", "", "the folder that holds the game's main/ (the maps)"},
        {"map", "escape1", "the campaign's map"},
        {"skill", "1", "the skill, 0 to 3"},
        {"seconds", "900", "the longest it may take, in level time"},
        {"trace", "0", "1: a line a second of where he is"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
