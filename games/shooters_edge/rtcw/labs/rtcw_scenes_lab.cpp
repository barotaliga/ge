// The scenes of the campaign's levels: every camera a level's scripts name read from the packs and
// run to its end (rtcw/defs/rtcw_camera_path.hpp), then the level begun and its first minute
// watched by a client that types what it must (rtcw_scene_watch.hpp, rtcw_game_camera.hpp).
// Nobody plays: only the scenes that come by themselves are watched.
//
// ge:summary Lab: Return to Castle Wolfenstein's scene cameras read, run, and watched as a level
// ge:summary opens
// ge:keywords lab rtcw campaign cutscene camera startcam scene opening letterbox
// ge:skill camera labs
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/rtcw/defs/rtcw_scene_watch.hpp"
#include "shooters_edge/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_camera.hpp"

namespace {

// A line of the report on `map`.
std::string about(std::string_view map, std::string_view what, std::string_view more) {
  std::string line(map);
  return line.append(": ").append(what).append(more);
}

namespace br = ge::brush;
namespace content = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sv = shooters_edge::server;

constexpr int32_t kStep = 50, kStart = 1000;

std::string camera_text(const content::SearchPath& files, std::string_view name) {
  std::vector<uint8_t> store;
  const auto bytes = content::find_file(files, gc::rtcw_camera_file(name), store);
  return {bytes.begin(), bytes.end()};
}

// The cameras the player's script names, each once.
std::vector<std::string> cameras(const sv::RtcwCampaign& c) {
  std::vector<std::string> out;
  const int32_t at = c.script_of[0];
  if (at < 0) return out;
  for (const sv::RtcwScriptEvent& e : c.scripts[size_t(at)].script.events)
    for (const sv::RtcwScriptAction& a : e.actions) {
      const auto act = sv::RtcwCastAction(a.op);
      if (act != sv::RtcwCastAction::kStartCam && act != sv::RtcwCastAction::kStartCamBlack)
        continue;
      if (!a.words.empty() && std::find(out.begin(), out.end(), a.words[0]) == out.end())
        out.push_back(a.words[0]);
    }
  return out;
}

struct Tally {
  int32_t named = 0, missing = 0, damaged = 0, astray = 0;
  int32_t watched = 0, watched_ms = 0, called_back = 0;
  bool saved = false;
};

// Each camera run to its end: every view of it is a place and a direction.
void run_cameras(gl::Lab& lab, const content::SearchPath& files, const std::string& map,
                 const sv::RtcwCampaign& c, Tally& t) {
  for (const std::string& name : cameras(c)) {
    ++t.named;
    const std::string text = camera_text(files, name);
    if (text.empty()) {
      ++t.missing;
      lab.note(about(map, "the packs have no camera ", name));
      continue;
    }
    gc::RtcwCameraPath path;
    std::string error;
    if (!gc::rtcw_camera_read(text, path, error)) {
      ++t.damaged;
      lab.fail("rtcw-scenes: " + about(map, name, ": ").append(error),
               "next: ge test rtcw_camera_path_test");
      continue;
    }
    bool sound = path.fov > 0 && path.fov < 180;
    for (int32_t ms = 0; !gc::rtcw_camera_ends(path, ms); ms += kStep) {
      const gc::RtcwCameraView v = gc::rtcw_camera_view(path, ms);
      for (const float n : {v.at.x, v.at.y, v.at.z, v.angles.x, v.angles.y})
        sound = sound && std::isfinite(n) && std::fabs(n) < 65536.0f;
    }
    if (sound) continue;
    ++t.astray;
    lab.fail("rtcw-scenes: " + about(map, name, " leaves the world"),
             "next: read rtcw_camera_view in rtcw_camera_path.cpp");
  }
}

// What the server just sent, as the player's client takes it, and what the client types back.
void watch(const content::SearchPath& files, sv::RtcwGameRules& r, gc::RtcwSceneWatch& w,
           Tally& t) {
  const int32_t now = r.game.level_time;
  std::string error;
  for (const sv::RtcwClientText& sent : r.out) {
    if (sent.text == "stopCam") {
      t.called_back += w.on ? 1 : 0;
      gc::rtcw_scene_stops(w, now);
    }
    constexpr std::string_view kStarts = "startCam ";
    if (!sent.text.starts_with(kStarts)) continue;
    const size_t end = sent.text.rfind(' ');
    const std::string name = sent.text.substr(kStarts.size(), end - kStarts.size());
    if (gc::rtcw_scene_starts(w, camera_text(files, name), sent.text.ends_with('1'), now, error))
      ++t.watched;
  }
  r.out.clear();
  gc::RtcwCameraView view;
  if (gc::rtcw_scene_frame(w, now, view)) t.watched_ms += kStep;
  for (const std::string& line : w.words) {
    std::vector<std::string_view> words;
    for (size_t at = 0; at < line.size();) {
      const size_t end = std::min(line.find(' ', at), line.size());
      words.push_back(std::string_view(line).substr(at, end - at));
      at = end + 1;
    }
    sv::rtcw_rules_typed(r, 0, words);
  }
  w.words.clear();
}

bool scenes(gl::Lab& lab, const content::SearchPath& files, const std::string& name, int32_t run_ms,
            Tally& t, std::string& error) {
  std::vector<uint8_t> store;
  br::Map map;
  const auto bytes = content::find_file(files, "maps/" + name + ".bsp", store);
  if (bytes.empty()) {
    error = "the packs have no such map";
    return false;
  }
  if (!br::read_bsp(bytes, &map, &error)) return false;
  br::BrushTracer tracer(map);
  auto r = std::make_unique<sv::RtcwGameRules>();
  r->set.max_clients = 8;
  shooters_edge::labs::rtcw_lab_campaign(files, name, r->set);
  if (!sv::rtcw_rules_start(*r, map.entity_text, sv::rtcw_brush_collide(tracer), kStart, 1)) {
    error = r->fault;
    return false;
  }
  run_cameras(lab, files, name, r->campaign, t);
  sv::rtcw_rules_connect(*r, 0, "\\name\\BJ", true);
  sv::rtcw_rules_begin(*r, 0);
  gc::RtcwSceneWatch w;
  for (int32_t now = kStart; now < kStart + run_ms;) {
    sv::rtcw_rules_frame(*r, now += kStep);
    gc::RtcwCommand cmd;
    cmd.server_time = now;
    sv::rtcw_rules_move(*r, 0, cmd);
    watch(files, *r, w, t);
    if (w.on == sv::rtcw_watches(*r)) continue;
    error = "the server and the client do not agree that a scene is on";
    return false;
  }
  t.saved = std::any_of(r->saves.begin(), r->saves.end(),
                        [](const sv::RtcwOwnSave& s) { return s.slot == "current"; });
  return true;
}

void run(gl::Lab& lab) {
  const std::string root = lab.arg("content");
  if (root.empty()) {
    lab.note("rtcw-scenes: no --content, so there is no scene to watch");
    return;
  }
  content::SearchPath files;
  std::string error;
  if (!shooters_edge::labs::rtcw_lab_files(root, false, files, error)) {
    lab.fail("rtcw-scenes: " + error, "next: point --content at the folder that holds main/");
    return;
  }
  const int32_t seconds = std::atoi(std::string(lab.arg("seconds")).c_str());
  gl::LabTable table{"Cameras named and run, and the scenes a level opens with",
                     {"map", "cameras", "missing", "watched", "seconds", "called back", "saved"},
                     {}};
  for (const std::string& name : shooters_edge::labs::rtcw_lab_names(lab.arg("maps"))) {
    Tally t;
    if (!scenes(lab, files, name, seconds * 1000, t, error))
      lab.fail("rtcw-scenes: " + about(name, error, ""), "next: ge test rtcw_game_camera_test");
    table.rows.push_back({name, std::to_string(t.named), std::to_string(t.missing),
                          std::to_string(t.watched), std::to_string(t.watched_ms / 1000),
                          std::to_string(t.called_back), t.saved ? "yes" : "no"});
    lab.metric(name + ".cameras", t.named, "count");
    lab.metric(name + ".watched", t.watched, "count");
  }
  lab.table(table);
}

const gl::LabSpec kSpec{
    "rtcw-scenes",
    gl::LabKind::sim,
    "plugin:classic",
    "games/shooters_edge/rtcw/server/rtcw_game_camera.hpp (Return to Castle Wolfenstein's scenes)",
    "camera",
    "Does every scene camera of Return to Castle Wolfenstein's levels run, and does a level's "
    "opening scene play and give the player back?",
    {
        {"content", "", "the folder that holds the game's main/ (the maps)"},
        {"maps", "escape1,village1,dam", "a comma list of the campaign's maps"},
        {"seconds", "60", "how long each level is watched"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
