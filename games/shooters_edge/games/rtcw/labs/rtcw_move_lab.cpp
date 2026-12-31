// LAB `rtcw-move`: what does Return to Castle Wolfenstein's move
// (games/shooters_edge/games/rtcw/defs/ rtcw_move.hpp) feel like in numbers, in each release, does
// every recorded scenario still run as recorded, and how does a player fare on the game's own maps?
//
// - SPEED AND STAMINA on an endless floor, in each release: forward held at a run, and sprinting
//   until the stamina runs out (the speed falls back to the run and the stamina comes back).
// - A JUMP's height in each release.
// - THE COURSE: every recorded scenario run on the course the goldens are recorded over, with the
//   whole recording attached, so the digest holds the move to the bit.
// - THE MAPS (`--content`: the game's main folder): on each map, from each place a player starts,
//   a wanderer sprints ahead and turns aside whenever it is held up, for `--seconds`; its paths
//   from above, and a table of the ground it covered, the steps it climbed, its landings and its
//   time in water. Without `--content` this part is skipped.
//
// ge:summary Lab: Return to Castle Wolfenstein's move charted, its scenarios, a walk on its maps
// ge:keywords lab rtcw rtcw-move speed sprint stamina jump-height scenarios recording maps
// ge:keywords wanderer spawn-points paths steps landings
// ge:skill classic move labs
// ge:test tests/rtcw_move_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "core/num_text.hpp"
#include "core/prng.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"

namespace {

namespace gl = ge::lab;
namespace gc = ge::classic;
namespace br = ge::bsp;
namespace content = ge::classic::content;
using ge::core::num::to_fixed;
using ge::shooter::Vec3f;

constexpr int kMsec = 8;           // a command's length, ms
constexpr size_t kMostStarts = 6;  // the starts walked on one map (a team map has dozens)

// The events the lab counts, by the game's numbers.
constexpr int32_t kStepFirst = 12, kStepLast = 15, kFallFirst = 16, kFallLast = 23;

const char* release_name(gc::RtcwRelease r) {
  return r == gc::RtcwRelease::kSingle ? "single player" : "multiplayer";
}

// AN ENDLESS FLOOR at height 0: a box swept down meets it, nothing else does.
gc::RtcwTrace floor_trace(void*, Vec3f start, Vec3f mins, Vec3f, Vec3f end, int32_t, int32_t) {
  gc::RtcwTrace t;
  t.end = end;
  t.fraction = 1;
  const float low0 = start.z + mins.z, low1 = end.z + mins.z;
  if (low0 < 0) {
    t.start_solid = t.all_solid = low1 < 0;
    t.fraction = 0;
    t.end = start;
    t.normal = {0, 0, 1};
    t.entity = gc::kRtcwEntityWorld;
    return t;
  }
  if (low1 < 0) {
    const float f = std::max(0.0f, (low0 - 0.125f) / (low0 - low1));
    t.fraction = f;
    t.end = start + (end - start) * f;
    t.normal = {0, 0, 1};
    t.entity = gc::kRtcwEntityWorld;
  }
  return t;
}
int32_t no_contents(void*, Vec3f, int32_t) { return 0; }

// A MAP's brushes, traced as a release's server traces a player: the capsule or the box.
struct MapSide {
  br::BrushTracer* tracer = nullptr;
  bool capsule = false;
};
gc::RtcwTrace map_trace(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t,
                        int32_t mask) {
  const auto& side = *static_cast<const MapSide*>(ctx);
  const float s[3] = {start.x, start.y, start.z}, e[3] = {end.x, end.y, end.z};
  const float lo[3] = {mins.x, mins.y, mins.z}, hi[3] = {maxs.x, maxs.y, maxs.z};
  const br::Trace t = side.capsule ? side.tracer->trace_capsule(s, e, lo, hi, mask)
                                   : side.tracer->trace(s, e, lo, hi, mask);
  gc::RtcwTrace out;
  out.all_solid = t.all_solid;
  out.start_solid = t.start_solid;
  out.fraction = t.fraction;
  out.end = {t.end[0], t.end[1], t.end[2]};
  out.normal = {t.plane.n[0], t.plane.n[1], t.plane.n[2]};
  out.surface_flags = t.flags;
  out.contents = t.contents;
  out.entity = t.fraction != 1 || t.start_solid ? gc::kRtcwEntityWorld : gc::kRtcwEntityNone;
  return out;
}
int32_t map_contents(void* ctx, Vec3f p, int32_t) {
  const float at[3] = {p.x, p.y, p.z};
  return static_cast<const MapSide*>(ctx)->tracer->contents(at);
}

int32_t roll(void* ctx) {
  return static_cast<int32_t>(ge::core::int_in(*static_cast<ge::core::Rng*>(ctx), 0, 0x7fff));
}

// ONE PLAYER stepped by commands of kMsec through a world.
struct Runner {
  gc::RtcwRelease release;
  gc::RtcwWorld world;
  gc::RtcwMoveRules rules;
  gc::RtcwPlayerState ps;
  gc::RtcwMoveKeep keep{};
  gc::RtcwMove m{};
  gc::RtcwCommand last{};
  gc::RtcwExertVoice voice;
  ge::core::Rng dice{7};
  int32_t time;
  int steps = 0, falls = 0;

  Runner(gc::RtcwRelease r, gc::RtcwWorld w, Vec3f at)
      : release(r),
        world(w),
        rules(gc::rtcw_move_rules(r)),
        ps(gc::rtcw_spawn_state(at)),
        time(ps.command_time) {
    last.server_time = time;
  }
  void step(gc::RtcwCommand c) {
    time += kMsec;
    c.server_time = time;
    const int32_t seq = ps.event_sequence;
    m = {};
    m.cmd = c;
    m.old_cmd = last;
    m.dice = {&dice, roll};
    m.voice = &voice;
    gc::rtcw_move(ps, keep, m, world, rules);
    last = c;
    for (int32_t s = seq; s < ps.event_sequence && s < seq + 2; ++s) {
      const int32_t e = ps.events[s & 1] & ~0x300;  // the event without its toggle bits
      steps += e >= kStepFirst && e <= kStepLast;
      falls += e >= kFallFirst && e <= kFallLast;
    }
  }
  bool grounded() const { return ps.ground_entity != gc::kRtcwEntityNone; }
};

gc::RtcwCommand forward(bool sprint, bool jump = false, float yaw = 0) {
  gc::RtcwCommand c{};
  c.forward_move = 127;
  c.up_move = jump ? 127 : 0;
  c.buttons = sprint ? gc::kRtcwButtonSprint : 0;
  c.angles[1] = gc::rtcw_angle_to_short(yaw);
  c.weapon = static_cast<uint8_t>(gc::rtcw_spawn_state({}).weapon);
  return c;
}

void shoot(gl::Lab& lab, const std::string& id, const gl::Chart& chart, const std::string& caption,
           const std::string& look_for) {
  const std::string svg = gl::to_svg(chart.plot);
  lab.attach(id + ".svg", std::vector<uint8_t>(svg.begin(), svg.end()));
  lab.shot({id, chart.title, caption, look_for, {{"seconds", lab.arg("seconds")}}},
           gl::to_picture(chart.plot));
  lab.note(gl::chart_text(chart, 0));
}

const gc::RtcwWorld kFloor{nullptr, floor_trace, no_contents};
constexpr Vec3f kOnFloor{0, 0, 41};  // a hair over where a standing player rests on the floor

// 1. Speed and stamina over a run, each release: forward at a run, and sprinting.
void speed_charts(gl::Lab& lab, double seconds) {
  gl::LineChart speed, stamina;
  speed.frame = {"RTCW: SPEED OVER A RUN", "horizontal speed, units a second; commands of 8 ms",
                 "t (s)", "speed (u/s)"};
  stamina.frame = {"RTCW: STAMINA OVER A SPRINT", "the sprint's stamina left, ms of sprinting",
                   "t (s)", "stamina (ms)"};
  speed.spikes = stamina.spikes = false;
  const int n = static_cast<int>(seconds * 1000) / kMsec;
  for (const gc::RtcwRelease r : {gc::RtcwRelease::kSingle, gc::RtcwRelease::kMulti}) {
    const std::string who = release_name(r);
    for (const bool sprint : {false, true}) {
      Runner run(r, kFloor, kOnFloor);
      gl::Trace sp{who + (sprint ? ", sprint held" : ", forward held"), {}, {}};
      gl::Trace st{who, {}, {}};
      double top = 0, tired_at = -1;
      for (int i = 0; i < n; ++i) {
        run.step(forward(sprint));
        const double t = (i + 1) * kMsec * 0.001;
        sp.x.push_back(t);
        sp.y.push_back(run.m.xy_speed);
        top = std::max(top, static_cast<double>(run.m.xy_speed));
        if (sprint) {
          st.x.push_back(t);
          st.y.push_back(run.ps.sprint_time);
          if (tired_at < 0 && run.ps.sprint_time <= 0) tired_at = t;
        }
      }
      const std::string key =
          std::string(r == gc::RtcwRelease::kSingle ? "sp" : "mp") + (sprint ? ".sprint" : ".run");
      lab.metric(key + ".top-speed", top, "u/s");
      if (sprint) {
        lab.metric(key + ".tired-after", tired_at, "s");
        stamina.traces.push_back(std::move(st));
      }
      speed.traces.push_back(std::move(sp));
    }
  }
  shoot(lab, "speed", gl::line_chart(speed),
        "A player's horizontal speed on an endless floor in each release: forward held at a run, "
        "and forward with the sprint held until the stamina is gone.",
        "the sprint runs faster than the run until its stamina is spent, then falls back to the "
        "run's speed");
  shoot(lab, "stamina", gl::line_chart(stamina),
        "The sprint's stamina while the sprint is held: it drains to nothing, and the speed chart "
        "shows the player dropping back to a run at that moment.",
        "a straight fall to zero in each release; the time it lasts is the sprint's length");
}

// 2. A jump's height in each release.
void jump_heights(gl::Lab& lab) {
  gl::LineChart c;
  c.frame = {"RTCW: A JUMP FROM STANDING", "height of the origin over where it stood, units",
             "t (s)", "height (u)"};
  c.spikes = false;
  for (const gc::RtcwRelease r : {gc::RtcwRelease::kSingle, gc::RtcwRelease::kMulti}) {
    Runner run(r, kFloor, kOnFloor);
    for (int i = 0; i < 60; ++i) run.step({});  // settle on the floor
    const float rest = run.ps.origin[2];
    gl::Trace t{release_name(r), {}, {}};
    double top = 0;
    gc::RtcwCommand up{};
    up.up_move = 127;
    for (int i = 0; i < 150; ++i) {
      run.step(i < 10 ? up : gc::RtcwCommand{});
      t.x.push_back((i + 1) * kMsec * 0.001);
      t.y.push_back(run.ps.origin[2] - rest);
      top = std::max(top, static_cast<double>(run.ps.origin[2] - rest));
    }
    lab.metric(std::string(r == gc::RtcwRelease::kSingle ? "sp" : "mp") + ".jump.height", top, "u");
    c.traces.push_back(std::move(t));
  }
  shoot(lab, "jump", gl::line_chart(c),
        "The origin's height over the floor through one jump from standing, in each release.",
        "one arc each, landing back at zero");
}

// 3. The recorded scenarios over the course, each release, attached whole.
void course(gl::Lab& lab) {
  std::string why;
  auto c = gc::rtcw_move_course(&why);
  if (!c) {
    lab.fail("rtcw-move: the course did not build: " + why,
             "next: run tests/rtcw_move_test.cpp, which builds the same course");
    return;
  }
  gl::LabTable table{"The recorded scenarios, each release", {"release", "lines"}, {}};
  for (const gc::RtcwRelease r : {gc::RtcwRelease::kSingle, gc::RtcwRelease::kMulti}) {
    gc::RtcwExertVoice voice;
    const auto step = [](void* ctx, gc::RtcwPlayerState& ps, gc::RtcwMoveKeep& keep,
                         gc::RtcwMove& m, const gc::RtcwWorld& world,
                         const gc::RtcwMoveRules& rules) {
      m.voice = static_cast<gc::RtcwExertVoice*>(ctx);
      gc::rtcw_move(ps, keep, m, world, rules);
    };
    const std::vector<std::string> lines =
        gc::rtcw_move_recording(c->world(r), r, {&voice, step, nullptr});
    std::string text;
    for (const std::string& l : lines) text += l + "\n";
    const std::string key = r == gc::RtcwRelease::kSingle ? "sp" : "mp";
    lab.attach("recording-" + key + ".txt", std::vector<uint8_t>(text.begin(), text.end()));
    lab.metric(key + ".recording.lines", static_cast<double>(lines.size()), "count");
    table.rows.push_back({release_name(r), std::to_string(lines.size())});
  }
  lab.table(table);
}

// 4. A wanderer on each of the game's maps.
struct Origin {
  float x, y, z, yaw;
};

std::vector<Origin> starts_of(const br::Map& map) {
  std::vector<Origin> out;
  for (const br::Entity& e : map.entities) {
    const std::string& cls = e.get("classname");
    if (cls != "info_player_start" && cls != "info_player_deathmatch" &&
        cls.rfind("team_CTF_", 0) != 0)
      continue;
    Origin o{};
    if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &o.x, &o.y, &o.z) != 3) continue;
    o.yaw = static_cast<float>(std::atof(e.get("angle").c_str()));
    out.push_back(o);
  }
  return out;
}

// The multiplayer program's packs: the first pack and the `mp_` packs, in name order (the single
// player search path leaves them unmounted). False with the reason when one does not read.
bool open_multiplayer(const std::string& root, content::SearchPath& out, std::string& error) {
  namespace fs = std::filesystem;
  const fs::path base =
      fs::exists(fs::path(root) / "main") ? fs::path(root) / "main" : fs::path(root);
  std::vector<fs::path> packs;
  std::error_code ec;
  for (const fs::directory_entry& e : fs::directory_iterator(base, ec)) {
    const std::string name = e.path().filename().string();
    if (name == "pak0.pk3" || (name.rfind("mp_pak", 0) == 0 && e.path().extension() == ".pk3"))
      packs.push_back(e.path());
  }
  std::sort(packs.begin(), packs.end());
  for (const fs::path& pack : packs) {
    std::ifstream in(pack, std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    if (!content::add_archive(out, pack.filename().string(), std::move(bytes), error)) return false;
  }
  return !packs.empty();
}

void maps(gl::Lab& lab, double seconds) {
  const std::string root = lab.arg("content");
  if (root.empty()) {
    lab.note("rtcw-move: no --content, so the walk on the game's maps is skipped");
    return;
  }
  const content::Profile* row = content::find_profile("rtcw");
  content::SearchPath single, multi;
  std::string error;
  if (row == nullptr || !content::open_game_dir(root, "", single, error, *row)) {
    lab.fail("rtcw-move: " + error, "next: point --content at the folder that holds main/");
    return;
  }
  if (!open_multiplayer(root, multi, error))
    lab.note("rtcw-move: no multiplayer packs, so only the single player maps are walked" +
             (error.empty() ? std::string() : ": " + error));
  const std::string only = lab.arg("maps");
  gl::LabTable table{
      "A wanderer on each map, from each start, " + to_fixed(seconds, 0) + " s",
      {"map", "starts", "release", "distance (u)", "steps", "landings", "seconds in water"},
      {}};
  double all_distance = 0;
  int map_count = 0;
  for (const bool mp : {false, true}) {
    const content::SearchPath& files = mp ? multi : single;
    for (const std::string& path : content::files_in(files, "maps/", ".bsp")) {
      const std::string name = path.substr(5, path.size() - 9);
      if ((name.rfind("mp_", 0) == 0) != mp) continue;
      if (!only.empty() && ("," + only + ",").find("," + name + ",") == std::string::npos) continue;
      std::vector<uint8_t> store;
      const auto bytes = content::find_file(files, path, store);
      br::Map map;
      if (!br::read_bsp(bytes, &map, &error)) {
        lab.note(std::string("rtcw-move: ").append(name).append(" did not read: ").append(error));
        continue;
      }
      std::vector<Origin> starts = starts_of(map);
      if (starts.empty()) continue;
      if (starts.size() > kMostStarts) starts.resize(kMostStarts);
      br::BrushTracer tracer(map);
      const gc::RtcwRelease release = mp ? gc::RtcwRelease::kMulti : gc::RtcwRelease::kSingle;
      MapSide side{&tracer, release == gc::RtcwRelease::kSingle};
      const gc::RtcwWorld world{&side, map_trace, map_contents};
      gl::LineChart c;
      c.frame = {"RTCW: " + name + " FROM ABOVE", "a wanderer's paths from each start", "x (u)",
                 "y (u)"};
      c.spikes = false;
      double distance = 0, wet = 0;
      int steps = 0, falls = 0;
      const int n = static_cast<int>(seconds * 1000) / kMsec;
      for (size_t k = 0; k < starts.size(); ++k) {
        const Origin& o = starts[k];
        Runner run(release, world, {o.x, o.y, o.z + 9});
        float yaw = o.yaw;
        int held = 0;
        gl::Trace t{"start " + std::to_string(k + 1), {}, {}};
        for (int i = 0; i < n; ++i) {
          const float x0 = run.ps.origin[0], y0 = run.ps.origin[1];
          run.step(forward(true, false, yaw));
          const float dx = run.ps.origin[0] - x0, dy = run.ps.origin[1] - y0;
          distance += std::sqrt(static_cast<double>(dx * dx + dy * dy));
          wet += run.m.water_level > 0 ? kMsec * 0.001 : 0;
          held = run.m.xy_speed < 50 ? held + 1 : 0;
          if (held * kMsec >= 300) {  // held up: turn aside by an odd angle, so it finds a way out
            yaw += 97;
            held = 0;
          }
          if (i % 8 == 0) {
            t.x.push_back(run.ps.origin[0]);
            t.y.push_back(run.ps.origin[1]);
          }
        }
        steps += run.steps;
        falls += run.falls;
        c.traces.push_back(std::move(t));
      }
      table.rows.push_back({name, std::to_string(starts.size()), release_name(release),
                            to_fixed(distance, 0), std::to_string(steps), std::to_string(falls),
                            to_fixed(wet, 1)});
      lab.metric(name + ".distance", distance, "u");
      all_distance += distance;
      ++map_count;
      shoot(lab, "map-" + name, gl::line_chart(c),
            "From each place a player starts on " + name +
                ", a wanderer sprints ahead and turns aside by 97 degrees whenever it is held up "
                "for 0.3 s; its path from above.",
            "paths that leave their starts and run along the map's halls; none passing through a "
            "wall or hanging still where it began");
    }
  }
  lab.metric("maps", map_count, "count");
  lab.metric("maps.distance", all_distance, "u");
  lab.table(table);
}

void run(gl::Lab& lab) {
  const double seconds = std::max(1.0, std::atof(lab.arg("seconds").c_str()));
  speed_charts(lab, seconds * 2);
  jump_heights(lab);
  course(lab);
  maps(lab, seconds);
}

const gl::LabSpec kSpec{
    "rtcw-move",
    gl::LabKind::sim,
    "plugin:classic",
    "games/shooters_edge/games/rtcw/defs/rtcw_move.hpp (Return to Castle Wolfenstein's player "
    "move), "
    "rtcw_move_scenarios.hpp",
    "classic",
    "How fast does each release of Return to Castle Wolfenstein's move run and sprint, how long "
    "does the stamina last, how high does it jump, does every recorded scenario still run as "
    "recorded, and how does a player fare on the game's own maps?",
    {
        {"seconds", "20", "the length of each wanderer's walk on a map (the speed runs twice it)"},
        {"content", "", "the folder that holds the game's main/ (the maps); empty: skipped"},
        {"maps", "", "a comma list of map names to walk (empty: every map)"},
    },
    "--seconds=6",
    run,
};
GE_LAB(kSpec);

}  // namespace
