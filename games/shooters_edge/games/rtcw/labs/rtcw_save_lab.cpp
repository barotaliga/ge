// LAB `rtcw-save`: does a campaign level saved, loaded and played on stay the level that never
// stopped? Each map (`--maps`) is played twice from the same start by the same player, who stands
// before one character after another and fires; one of the two is saved and loaded into a level
// started anew at every leg's end. The two are held to the same digest (rtcw_save_digest) every
// fifth of a second. The table says, a map, the characters in and dead, the saves made, their size,
// and for how much of the run the two were one.
//
// `--content` is the folder that holds the game's main/; with none there is nothing to play, and
// the small level of tests/rtcw_save_test.cpp stands for it.
//
// ge:summary Lab: Return to Castle Wolfenstein's campaign maps saved, loaded and played on alike
// ge:keywords lab rtcw save load digest campaign-map never-stopped
// ge:skill save labs shooter
// ge:test tests/rtcw_save_test.cpp
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_opening.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_save.hpp"

namespace {

namespace br = ge::bsp;
namespace content = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sv = shooters_edge::server;

constexpr int32_t kStep = 50, kStart = 1000, kLookEvery = 200;
constexpr int32_t kLongestStart = 10'000;  // how long a level may take to get under way
constexpr float kBefore = 96;              // units in front of a character

struct Played {
  std::unique_ptr<sv::RtcwGameRules> r = std::make_unique<sv::RtcwGameRules>();
  int32_t now = kStart;
};

struct Result {
  std::string fault;
  int saves = 0, casts = 0, dead = 0;
  size_t bytes = 0;
  int32_t apart_at = -1;  // ms of play when the two first differed
};

bool start(sv::RtcwGameRules& r, const sv::RtcwRulesSettings& set, const br::Map& map,
           br::BrushTracer& tracer) {
  r.set = set;
  return sv::rtcw_rules_start(r, map.entity_text, sv::rtcw_brush_collide(tracer), kStart, 1);
}

// The player set before the character in the `turn`th seat taken, facing it.
void stand_before(sv::RtcwGameRules& r, int turn) {
  std::vector<size_t> seated;
  for (size_t slot = 1; slot < r.campaign.cast_in.size(); ++slot)
    if (r.campaign.cast_in[slot] >= 0) seated.push_back(slot);
  if (seated.empty()) return;
  const gc::RtcwPlayerState& cast = r.game.clients[seated[size_t(turn) % seated.size()]];
  gc::RtcwPlayerState& ps = r.game.clients[0];
  ps.origin[0] = cast.origin[0] + kBefore;
  ps.origin[1] = cast.origin[1];
  ps.origin[2] = cast.origin[2];
  ps.stats[gc::kRtcwStatHealth] = 9999;
}

void step(Played& p) {
  sv::rtcw_rules_frame(*p.r, p.now += kStep);
  gc::RtcwCommand cmd;
  cmd.server_time = p.now;
  cmd.buttons = p.now / 1000 % 2 == 0 ? gc::kRtcwButtonAttack : 0;
  cmd.angles[1] = (gc::rtcw_angle_to_short(180) - p.r->game.clients[0].delta_angles[1]) & 65535;
  sv::rtcw_rules_move(*p.r, 0, cmd);
  // The server reads and empties these each frame.
  p.r->out.clear();
  p.r->texts_changed.clear();
  p.r->doors.clear();
}

// `p` saved and read over the level started anew; its player was never away and no load counted.
bool stop_and_go_on(Played& p, const br::Map& map, br::BrushTracer& tracer, Result& out) {
  std::vector<uint8_t> bytes;
  if (!sv::rtcw_save(*p.r, 1, bytes, out.fault)) return false;
  auto again = std::make_unique<sv::RtcwGameRules>();
  if (!start(*again, p.r->set, map, tracer)) {
    out.fault = again->fault;
    return false;
  }
  if (!sv::rtcw_load(*again, bytes, "the save", out.fault)) return false;
  again->held = false;
  --again->campaign.mission.attempts;
  p.r = std::move(again);
  ++out.saves;
  out.bytes = bytes.size();
  return true;
}

Result play(const sv::RtcwRulesSettings& set, const br::Map& map, int legs, int32_t leg_ms) {
  Result out;
  br::BrushTracer tracer(map);
  Played stayed, stopped;
  for (Played* p : {&stayed, &stopped}) {
    if (!start(*p->r, set, map, tracer)) {
      out.fault = p->r->fault;
      return out;
    }
    sv::rtcw_rules_connect(*p->r, 0, "\\name\\BJ", true);
    sv::rtcw_rules_begin(*p->r, 0);
  }
  // A level can be saved once it is under way.
  for (int32_t ms = 0; ms < kLongestStart && sv::rtcw_out_of_play(*stayed.r); ms += kStep) {
    step(stayed);
    step(stopped);
  }
  for (int leg = 0; leg < legs; ++leg) {
    for (int32_t ms = 0; ms < leg_ms; ms += kStep) {
      step(stayed);
      step(stopped);
      if (stayed.now % kLookEvery == 0 && out.apart_at < 0 &&
          sv::rtcw_save_digest(*stayed.r) != sv::rtcw_save_digest(*stopped.r))
        out.apart_at = stayed.now - kStart;
    }
    stand_before(*stayed.r, leg);
    stand_before(*stopped.r, leg);
    // Stood anywhere, the player may die or fail the mission: the level is over then.
    if (stayed.r->campaign.mission.leaving != sv::RtcwLeaving::kNone) break;
    if (!stop_and_go_on(stopped, map, tracer, out)) return out;
  }
  const sv::RtcwGameRules& r = *stayed.r;
  for (size_t slot = 1; slot < r.campaign.cast_in.size(); ++slot) {
    if (r.campaign.cast_in[slot] < 0) continue;
    ++out.casts;
    out.dead += r.game.clients[slot].stats[gc::kRtcwStatHealth] <= 0 ? 1 : 0;
  }
  return out;
}

void run(gl::Lab& lab) {
  const std::string root = lab.arg("content");
  if (root.empty()) {
    lab.note("rtcw-save: no --content, so there is no map to save");
    return;
  }
  content::SearchPath files;
  std::string error;
  if (!shooters_edge::labs::rtcw_lab_files(root, false, files, error)) {
    lab.fail("rtcw-save: " + error, "next: point --content at the folder that holds main/");
    return;
  }
  const int legs = std::max(1, std::atoi(lab.arg("legs").c_str()));
  const int32_t leg_ms = std::max(1, std::atoi(lab.arg("seconds").c_str())) * 1000;
  gl::LabTable table{"Levels saved and loaded every " + std::to_string(leg_ms / 1000) +
                         " s beside the same level never stopped",
                     {"map", "characters", "dead", "saves", "a save (KB)", "alike"},
                     {}};
  for (const std::string& name : shooters_edge::labs::rtcw_lab_names(lab.arg("maps"))) {
    std::vector<uint8_t> store;
    const auto bytes = content::find_file(files, "maps/" + name + ".bsp", store);
    br::Map map;
    if (bytes.empty() || !br::read_bsp(bytes, &map, &error)) {
      error.insert(0, "rtcw-save: " + name + " did not read: ");
      lab.fail(error, "next: name a map of the packs");
      continue;
    }
    sv::RtcwRulesSettings set;
    set.max_clients = 8;
    shooters_edge::labs::rtcw_lab_campaign(files, name, set);
    const Result r = play(set, map, legs, leg_ms);
    if (!r.fault.empty())
      lab.fail("rtcw-save: " + name + ": " + r.fault, "next: ge test rtcw_save_test");
    if (r.apart_at >= 0)
      lab.fail("rtcw-save: " + name + " played on differently after a load, from " +
                   std::to_string(r.apart_at) + " ms",
               "next: find the state no describe in rtcw_save_*.hpp holds");
    const std::string alike =
        r.apart_at < 0 ? std::string("throughout") : "until " + std::to_string(r.apart_at) + " ms";
    table.rows.push_back({name, std::to_string(r.casts), std::to_string(r.dead),
                          std::to_string(r.saves), std::to_string(r.bytes / 1024), alike});
    lab.metric(name + ".saves", r.saves, "count");
    lab.metric(name + ".alike", r.apart_at < 0 ? 1 : 0, "bool");
  }
  lab.table(table);
}

const gl::LabSpec kSpec{
    "rtcw-save",
    gl::LabKind::sim,
    "plugin:classic",
    "games/shooters_edge/games/rtcw/server/rtcw_save.hpp (Return to Castle Wolfenstein's saves)",
    "save",
    "Does a campaign level of Return to Castle Wolfenstein that is saved, loaded and played on "
    "stay "
    "the level that never stopped?",
    {
        {"content", "", "the folder that holds the game's main/ (the maps)"},
        {"maps", "escape1,village1,dam", "a comma list of the campaign's maps"},
        {"legs", "4", "how many times each is saved and loaded"},
        {"seconds", "3", "how long each plays between two saves"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
