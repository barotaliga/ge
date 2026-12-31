// The campaign's levels one after another: each begins, saves itself with its start to come, and
// is left for the levels its scripts name, the player's things with him
// (games/rtcw/server/rtcw_opening.hpp, rtcw_passage.hpp). Nobody plays them: a way out is taken as
// its order stands in the script.
//
// ge:summary Lab: Return to Castle Wolfenstein's levels begun, saved by themselves, and left
// ge:keywords lab rtcw campaign playerstart autosave changelevel persistent next-level box-height
// ge:skill save labs
#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_body_joints.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_opening.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_save.hpp"

namespace {

namespace br = ge::bsp;
namespace content = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sv = shooters_edge::server;

constexpr int32_t kStep = 50, kStart = 1000, kLongest = 10'000;

// A level of the packs, started and played by nobody.
struct Level {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> r;
  std::string fault;
  int32_t began_ms = -1;
  std::vector<sv::RtcwOwnSave> saves;
};

bool open(const content::SearchPath& files, const std::string& name, br::Map& map) {
  std::vector<uint8_t> store;
  std::string error;
  const auto bytes = content::find_file(files, "maps/" + name + ".bsp", store);
  return !bytes.empty() && br::read_bsp(bytes, &map, &error);
}

// `name` started with what the player carries and run until it begins.
void begin(const content::SearchPath& files, const std::string& name,
           const sv::RtcwLuggage& carried, Level& out) {
  if (!open(files, name, out.map)) {
    out.fault = "the packs have no such map";
    return;
  }
  out.tracer = std::make_unique<br::BrushTracer>(out.map);
  out.r = std::make_unique<sv::RtcwGameRules>();
  sv::RtcwGameRules& r = *out.r;
  r.set.max_clients = 8;
  shooters_edge::labs::rtcw_lab_campaign(files, name, r.set);
  r.set.carried = carried;
  if (!sv::rtcw_rules_start(r, out.map.entity_text, sv::rtcw_brush_collide(*out.tracer), kStart,
                            1)) {
    out.fault = r.fault;
    return;
  }
  sv::rtcw_rules_connect(r, 0, "\\name\\BJ", true);
  sv::rtcw_rules_begin(r, 0);
  for (int32_t now = kStart; now < kStart + kLongest && r.campaign.gathering;) {
    sv::rtcw_rules_frame(r, now += kStep);
    out.began_ms = now - kStart;
  }
  if (r.campaign.gathering) out.fault = "it did not begin in ten seconds";
  out.saves = r.saves;
}

// The ways out the level's scripts name, each once.
std::vector<sv::RtcwChangeLevel> ways_out(const sv::RtcwCampaign& c) {
  std::vector<sv::RtcwChangeLevel> out;
  const int32_t at = c.script_of[0];
  if (at < 0) return out;
  const auto op = uint8_t(sv::RtcwCastAction::kChangeLevel);
  for (const sv::RtcwScriptEvent& e : c.scripts[size_t(at)].script.events)
    for (const sv::RtcwScriptAction& a : e.actions) {
      if (a.op != op) continue;
      const sv::RtcwChangeLevel way = sv::rtcw_change_level_read(a.text);
      if (std::none_of(out.begin(), out.end(), [&](const auto& w) { return w.map == way.map; }))
        out.push_back(way);
    }
  return out;
}

// Whether the level's own first save, loaded, runs the level's start as the level itself did.
bool starts_again(const Level& level, std::string& error) {
  if (level.saves.empty()) return false;
  auto again = std::make_unique<sv::RtcwGameRules>();
  again->set = level.r->set;
  if (!sv::rtcw_rules_start(*again, level.map.entity_text, sv::rtcw_brush_collide(*level.tracer),
                            kStart, 1) ||
      !sv::rtcw_load(*again, level.saves[0].bytes, level.saves[0].slot, error))
    return false;
  const int32_t at = again->campaign.script_of[0];
  if (at < 0) return true;
  const sv::RtcwScript& s = again->campaign.scripts[size_t(at)].script;
  const bool starts = sv::rtcw_script_answer(s, uint8_t(sv::RtcwCastEvent::kPlayerStart), "") >= 0;
  return !starts || (s.status.run.event >= 0 && s.status.run.action == 0);
}

// The level goes on for `seconds` with the player where he stands, its scenes watched: how high
// each character's box reaches while its head is known (rtcw_body_joints.hpp), least and most, and
// the head over its feet.
void watch_boxes(const content::SearchPath& files, Level& level, const std::string& name,
                 int32_t seconds, gl::LabTable& table) {
  sv::RtcwGameRules& r = *level.r;
  struct Seen {
    float least = 1e9f, most = -1e9f, head = 0;
    int32_t frames = 0;
  };
  std::array<Seen, sv::kRtcwJointBodies> seen{};
  gc::RtcwSceneWatch scene;
  int32_t now = r.game.level_time;
  for (const int32_t end = now + seconds * 1000; now < end;) {
    sv::rtcw_rules_frame(r, now += kStep);
    shooters_edge::labs::RtcwLabWatched told;
    shooters_edge::labs::rtcw_lab_watch(files, r, scene, told);
    for (int32_t s = 1; s < int32_t(seen.size()); ++s) {
      const gc::RtcwJointAt* head = sv::rtcw_joint(r.game, s, sv::RtcwJoint::kHead);
      if (head == nullptr || r.game.clients[size_t(s)].stats[gc::kRtcwStatHealth] <= 0) continue;
      const sv::RtcwEnt& e = r.game.ents[size_t(s)];
      Seen& one = seen[size_t(s)];
      if (one.frames++ == 0) continue;  // its box goes by the pose from the next frame on
      one.least = std::min(one.least, e.r.maxs.z), one.most = std::max(one.most, e.r.maxs.z);
      one.head = head->at[2] - e.r.origin.z;
    }
  }
  const auto tenths = [](float v) { return ge::core::num::to_fixed(v, 1); };
  for (const sv::RtcwCampaignCast& cast : r.campaign.casts) {
    if (cast.slot < 0 || cast.slot >= int32_t(seen.size())) continue;
    const Seen& one = seen[size_t(cast.slot)];
    if (one.frames < 2) continue;
    table.rows.push_back({name, cast.name, std::to_string(one.frames), tenths(one.least),
                          tenths(one.most), tenths(one.head)});
  }
}

void run(gl::Lab& lab) {
  const std::string root = lab.arg("content");
  if (root.empty()) {
    lab.note("rtcw-levels: no --content, so there is no level to begin");
    return;
  }
  content::SearchPath files;
  std::string error;
  if (!shooters_edge::labs::rtcw_lab_files(root, false, files, error)) {
    lab.fail("rtcw-levels: " + error, "next: point --content at the folder that holds main/");
    return;
  }
  gl::LabTable table{"Levels begun, and left with the player's things",
                     {"map", "began (ms)", "own saves", "start replays", "leads to", "carried"},
                     {}};
  gl::LabTable boxes{"How high a character's box reaches while its head is known",
                     {"map", "character", "frames", "least", "most", "head at the end"},
                     {}};
  const int32_t seconds = std::atoi(lab.arg("watch").c_str());
  for (const std::string& name : shooters_edge::labs::rtcw_lab_names(lab.arg("maps"))) {
    Level level;
    begin(files, name, {}, level);
    const bool again = level.fault.empty() && starts_again(level, error);
    if (!level.fault.empty()) {
      lab.fail("rtcw-levels: " + name + ": " + level.fault, "next: ge test rtcw_passage_test");
    } else if (!again) {
      error.insert(0, "rtcw-levels: " + name + "'s own save does not start it again: ");
      lab.fail(error, "next: read rtcw_level_opens in rtcw_opening.cpp");
    }
    std::string to, carried;
    for (const sv::RtcwChangeLevel& way :
         level.fault.empty() ? ways_out(level.r->campaign) : std::vector<sv::RtcwChangeLevel>{}) {
      to += (to.empty() ? "" : " ") + way.map;
      if (way.credits) continue;
      gc::RtcwPlayerState& ps = level.r->game.clients[0];
      ps.ammo[1] = 77;
      Level next;
      begin(files, way.map, way.persistent ? sv::rtcw_carry(ps, way.map) : sv::RtcwLuggage{}, next);
      if (!next.fault.empty())
        lab.fail("rtcw-levels: " + name + " leads to " + way.map + ": " + next.fault,
                 "next: check the pack holds the level its script names");
      else
        carried += next.r->game.clients[0].ammo[1] == 77 ? "yes " : "no ";
    }
    table.rows.push_back({name, std::to_string(level.began_ms), std::to_string(level.saves.size()),
                          again ? "yes" : "no", to, carried});
    lab.metric(name + ".began", level.began_ms, "ms");
    lab.metric(name + ".saves", double(level.saves.size()), "count");
    if (seconds > 0 && level.fault.empty()) watch_boxes(files, level, name, seconds, boxes);
  }
  lab.table(table);
  if (seconds > 0) lab.table(boxes);
}

const gl::LabSpec kSpec{
    "rtcw-levels",
    gl::LabKind::sim,
    "plugin:classic",
    "games/shooters_edge/games/rtcw/server/rtcw_opening.hpp (Return to Castle Wolfenstein's "
    "levels)",
    "save",
    "Does each campaign level of Return to Castle Wolfenstein begin, save itself, and lead to the "
    "next with the player's things?",
    {
        {"content", "", "the folder that holds the game's main/ (the maps)"},
        {"maps", "escape1,village1,dam", "a comma list of the campaign's maps"},
        {"watch", "0", "go on for this many seconds and list the characters' boxes"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
