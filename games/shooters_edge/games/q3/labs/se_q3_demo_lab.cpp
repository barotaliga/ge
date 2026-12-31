// LAB `se-q3-demo`: QUAKE III ARENA'S RECORDINGS READ. Each recording (the scripted one of
// games/q3/client/q3_demo_script.hpp, and every one `--demo` names or `--pack` holds) is read block
// by block into a client's stream (games/q3/client/q3_demo_dm68.hpp): its map, its snapshots and
// how many had to be thrown away, its server commands, its length, the digest of everything it
// held. Every message is then WRITTEN AGAIN by our own writers from what the reader holds and
// compared with the bytes in the file: a recording another program made is that program's writer
// against ours, byte for byte, on every game state and snapshot it holds. One kind of message
// cannot come out the same and is counted apart: one whose delta sent a field that changed nothing,
// because its sender's record held what the wire does not carry (a negative zero, bits past the
// field's width), so the reader never learns the two values differed. (A message whose bits end on
// a byte's edge is one byte longer than its bits, a byte nobody wrote: it is left out of the
// comparison.)
//
// PLAYED THROUGH THE SHARED DEMO READER (client/demos/demo.hpp, games/q3/client/q3_demo_play.hpp):
// each recording is then opened by `open_demo` and read by `next_frame`, as the window plays any
// demo. The second table says what the shared state held (frames, players named, lines, sounds, the
// model list built) and whether a COPY of the demo taken half way played on to the same digest
// as the demo it was taken from, which is what a seek relies on. The `world` picture is the
// shared state's entities from above over the whole recording, by what they are.
//
// Each recording is also made a replay file and a recording again
// (games/q3/net/q3_demo_convert.hpp), and what comes back is held to what went in, snapshot for
// snapshot.
//
// The pictures are of the first recording: the bytes of each message and the entities of each
// snapshot along the match's clock, and the recording player's path from above.
//
// The scripted recording's numbers are deterministic; a recording of the player's own is theirs
// (measured).
//
// ge:summary Lab: Quake III Arena recordings read whole, each message written again and compared
// ge:keywords lab se-q3-demo q3 dm_68 recording demo snapshots rewrite byte-for-byte digest pack
// ge:keywords pk3 path-from-above bytes-per-snapshot open_demo next_frame shared-demo copy seek
// ge:skill net shooter replay labs
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/client/q3_demo_script.hpp"
#include "shooters_edge/games/q3/net/q3_demo_convert.hpp"
#include "vfs/zip.hpp"

namespace {

namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
using ge::core::num::to_fixed;

struct Recording {
  std::string name;
  std::vector<uint8_t> bytes;
};

// What one recording's walk found, beside its facts.
struct Walk {
  cl::Q3DemoFacts facts;
  int rewritten = 0, same = 0;  // messages written again, and how many came out as the file's
  int excused = 0;              // different, and holding a field sent that changed nothing
  int first_different = -1;     // the block of the first that differs with no such field
  std::vector<double> time_s, message_bytes, entities;  // by valid snapshot
  std::vector<double> x, y;                             // the player's place in each
};

bool read_whole(const std::string& path, std::vector<uint8_t>& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  out.assign(std::istreambuf_iterator<char>(f), {});
  return true;
}

bool is_recording_name(const std::string& name) {
  const size_t dot = name.rfind(".dm_");
  return dot != std::string::npos && name.size() - dot == 6 && name[dot + 4] == '6' &&
         name[dot + 5] >= '6' && name[dot + 5] <= '8';
}

bool walk(const Recording& rec, Walk& out, std::string& error) {
  if (!cl::q3_demo_facts(rec.bytes, out.facts, error)) return false;
  cl::Q3DemoReader d;
  d.file = rec.bytes;
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  for (size_t at = d.at; cl::q3_demo_next(d, error) == cl::Q3DemoRead::message; at = d.at) {
    ge::gen3::BitWriter w{buffer};
    if (cn::q3_rewrite_server_message(d.stream, d.news, w)) {
      out.rewritten++;
      const std::span<const uint8_t> file =
          std::span<const uint8_t>(rec.bytes).subspan(at + 8, d.message_bytes);
      // A message's length counts the byte its last bit would fall in: when the bits end on a
      // byte's edge, that last byte was never written, and the file holds whatever the sender's
      // buffer held there.
      if (w.size() == file.size() && std::memcmp(buffer.data(), file.data(), (w.bit + 7) / 8) == 0)
        out.same++;
      else if (d.news.unchanged_sends > 0)
        out.excused++;
      else if (out.first_different < 0)
        out.first_different = d.blocks - 1;
    }
    if (!d.news.snapshot_valid) continue;
    const cn::Q3Snapshot& snap = d.stream.newest;
    out.time_s.push_back((snap.server_time - out.facts.first_time) / 1000.0);
    out.message_bytes.push_back(double(d.message_bytes));
    out.entities.push_back(double(snap.entity_count));
    out.x.push_back(double(snap.player.origin[0]));
    out.y.push_back(double(snap.player.origin[1]));
  }
  return true;
}

// One recording through the shared reader.
struct Played {
  bool ok = false;
  std::string error, map;
  int64_t frames = 0, prints = 0, centres = 0, sounds = 0, levels = 0, effects = 0;
  std::array<int64_t, 7> effect_kinds = {};  // by cl::Q3EffectKind
  int names = 0, most_present = 0;
  size_t named_models = 0, built_models = 0;
  double seconds = 0;
  uint64_t digest = 0, copy_digest = 0;
  // Every eighth frame's entities from above, by what they are.
  std::vector<double> eye_x, eye_y, player_x, player_y, item_x, item_y, mover_x, mover_y, other_x,
      other_y;
  // The first seconds' view in motion: what the game lays on the watched player's angles.
  std::vector<double> view_time, view_pitch, view_roll;
};

uint64_t fold_frame(uint64_t h, const cl::DemoState& s) {
  const auto mix = [&h](const void* bytes, size_t n) {
    const uint8_t* b = static_cast<const uint8_t*>(bytes);
    for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull;
  };
  mix(&s.time, sizeof s.time);
  mix(&s.eye, sizeof s.eye);
  mix(&s.angles, sizeof s.angles);
  mix(s.stats, sizeof s.stats);
  for (size_t i = 0; i < s.entities.size(); i++) {
    const cl::DemoEntity& e = s.entities[i];
    if (!e.present) continue;
    mix(&i, sizeof i);
    mix(&e.origin, sizeof e.origin);
    mix(&e.angles, sizeof e.angles);
    mix(&e.model, sizeof e.model);
  }
  for (const cl::DemoPrint& p : s.prints) mix(p.text.data(), p.text.size());
  for (const cl::DemoSound& p : s.started) mix(&p.sound, sizeof p.sound);
  return h;
}

// HOW FAR THE WATCHED MATCH'S OTHER FIGURES MOVE FROM ONE PICTURE TO THE NEXT at a display's 60
// pictures a second, the window's way (the paced playback): `smooth` draws each picture between
// the last two frames read (the scene glided, q3_scene.hpp), else it shows the newest.
struct Glide {
  std::vector<double> clock, step;  // one figure's, by the pictures it ran in, for the chart
  double judder = 0, repeats = 0;   // every figure's: the mean change of step, the share stood
  int64_t pictures = 0;
};
Glide glide(const Recording& rec, bool smooth) {
  constexpr double kFps = 60;
  Glide out;
  cl::Timedemo t;
  std::string error;
  if (!cl::open_demo(rec.bytes, t.demo, error)) return out;
  t.start = t.demo;
  t.active = t.paced = true;
  t.smooth = smooth;
  struct Last {
    ge::shooter::Vec3f at{};
    double step = -1;
    bool seen = false;
  };
  std::array<Last, 64> last{};
  int charted = -1;
  int64_t moving = 0, stood = 0;
  double change = 0;
  for (int64_t i = 0; i < 400'000; i++) {
    const cl::TimedemoStep st = cl::playdemo_step(t, 1.0 / kFps, 1, error);
    if (st == cl::TimedemoStep::error || st == cl::TimedemoStep::end) break;
    const cl::Q3DemoView* view = cl::q3_demo_view(cl::demo_drawn(t));
    if (view == nullptr) continue;
    std::array<bool, 64> here{};
    for (const cl::Q3SceneFigure& f : view->scene.figures) {
      if (f.own || f.pose.dead || f.entity < 0 || f.entity >= 64) continue;
      Last& l = last[size_t(f.entity)];
      here[size_t(f.entity)] = true;
      const ge::shooter::Vec3f gap = f.origin - l.at;
      const double step = std::sqrt(double(ge::shooter::dot(gap, gap)));
      const bool run = l.seen && step < 60;  // a respawn or a teleporter is no step
      if (run && l.step >= 0 && (step > 0.5 || l.step > 0.5)) {
        moving++;
        stood += step < 1e-6 ? 1 : 0;
        change += std::fabs(step - l.step);
        if (charted < 0) charted = f.entity;
        if (f.entity == charted && out.step.size() < 180)
          out.clock.push_back(double(out.step.size())), out.step.push_back(step);
      }
      l.step = run ? step : -1;
      l.at = f.origin, l.seen = true;
    }
    for (size_t n = 0; n < last.size(); n++)
      if (!here[n]) last[n] = Last{};
    out.pictures++;
  }
  if (moving > 0)
    out.judder = change / double(moving), out.repeats = double(stood) / double(moving);
  return out;
}

Played play(const Recording& rec, int64_t snapshots) {
  Played out;
  cl::Demo d;
  if (!cl::open_demo(rec.bytes, d, out.error)) return out;
  if (d.state.format != cl::DemoFormat::q3) {
    out.error = "open_demo did not take it as a Quake III Arena recording";
    return out;
  }
  const cl::DemoState& s = d.state;
  cl::Demo copy;
  uint64_t h = 14695981039346656037ull, at_copy = 0;
  double first = 0;
  for (;;) {
    const cl::DemoRead read = cl::next_frame(d, out.error);
    if (read == cl::DemoRead::error) return out;
    if (read == cl::DemoRead::end) break;
    if (out.frames++ == 0) first = s.time;
    h = fold_frame(h, s);
    out.prints += int64_t(s.prints.size());
    out.centres += s.centre.empty() ? 0 : 1;
    out.sounds += int64_t(s.started.size());
    if (const cl::Q3DemoView* view = cl::q3_demo_view(s))
      for (const cl::Q3SceneEffect& e : view->scene.effects)
        if (e.fresh) out.effects++, out.effect_kinds[size_t(e.kind) % out.effect_kinds.size()]++;
    int present = 0;
    if (constexpr double kViewSeconds = 8; s.time - first <= kViewSeconds) {
      out.view_time.push_back(s.time - first);
      out.view_pitch.push_back(double(s.kick.x));
      out.view_roll.push_back(double(s.kick.z));
    }
    const bool drawn = out.frames % 8 == 0;
    if (drawn) out.eye_x.push_back(double(s.eye.x)), out.eye_y.push_back(double(s.eye.y));
    for (size_t i = 0; i < s.entities.size(); i++) {
      const cl::DemoEntity& e = s.entities[i];
      if (!e.present) continue;
      present++;
      if (!drawn) continue;
      const bool body = i < s.players.size() && s.players[i].present;
      const std::string& model = s.models[size_t(e.model)];
      std::vector<double>& xs = body                                ? out.player_x
                                : !model.empty() && model[0] == '*' ? out.mover_x
                                : e.model >= cl::kQ3NamedModels     ? out.item_x
                                                                    : out.other_x;
      std::vector<double>& ys = body                                ? out.player_y
                                : !model.empty() && model[0] == '*' ? out.mover_y
                                : e.model >= cl::kQ3NamedModels     ? out.item_y
                                                                    : out.other_y;
      xs.push_back(double(e.origin.x));
      ys.push_back(double(e.origin.y));
    }
    out.most_present = std::max(out.most_present, present);
    if (out.frames == std::max<int64_t>(1, snapshots / 2)) {
      copy = d;  // what a seek keeps
      at_copy = h;
    }
  }
  out.seconds = s.time - first;
  out.levels = s.levels;
  out.map = s.map;
  for (const std::string& n : s.names) out.names += n.empty() ? 0 : 1;
  for (size_t i = 1; i < s.models.size(); i++)
    (i < size_t(cl::kQ3NamedModels) ? out.named_models : out.built_models) +=
        s.models[i].empty() ? 0 : 1;
  out.digest = h;
  // The copy plays on alone, after the demo it was taken from has played out.
  uint64_t hc = at_copy;
  std::string why;
  while (cl::next_frame(copy, why) == cl::DemoRead::frame) hc = fold_frame(hc, copy.state);
  out.copy_digest = hc;
  out.ok = true;
  return out;
}

// A recording made a replay file and one again: what came back, held to what went in.
struct Converted {
  bool ok = false;
  std::string error;
  size_t replay_bytes = 0, back_bytes = 0;
  int64_t snapshots = 0, back_snapshots = 0, differ = 0, levels = 0, areas = 0;
  int64_t lines = 0, lines_differ = 0;
};

// Every valid snapshot's time, player and entities, and every command that carries no string.
struct Shots {
  struct Shot {
    int32_t time = 0;
    cn::Q3PlayerState player = {};
    std::vector<cn::Q3EntityState> entities;
  };
  std::vector<Shot> shots;
  std::vector<std::string> lines;
};

bool read_shots(std::span<const uint8_t> file, Shots& out, std::string& error) {
  cl::Q3DemoReader d;
  d.file = file;
  for (;;) {
    const cl::Q3DemoRead read = cl::q3_demo_next(d, error);
    if (read == cl::Q3DemoRead::error) return false;
    if (read == cl::Q3DemoRead::end) return true;
    for (int32_t c = d.news.first_command; c <= d.news.last_command; c++) {
      const std::string& text = d.stream.command(c);
      if (!text.starts_with("cs ") && !text.starts_with("bcs")) out.lines.push_back(text);
    }
    if (!d.news.snapshot_valid) continue;
    Shots::Shot shot;
    shot.time = d.stream.newest.server_time;
    shot.player = d.stream.newest.player;
    for (int i = 0; i < d.stream.newest.entity_count; i++)
      shot.entities.push_back(d.stream.entity(d.stream.newest, i));
    out.shots.push_back(std::move(shot));
  }
}

Converted convert(const Recording& rec) {
  Converted out;
  std::vector<uint8_t> replay, back;
  cn::Q3ConvertNotes in, notes;
  if (!cn::q3_demo_to_replay(rec.bytes, replay, in, out.error) ||
      !cn::q3_replay_to_demo(replay, -1, back, notes, out.error))
    return out;
  Shots first, second;
  if (!read_shots(rec.bytes, first, out.error) || !read_shots(back, second, out.error)) return out;
  out.replay_bytes = replay.size();
  out.back_bytes = back.size();
  out.snapshots = int64_t(first.shots.size());
  out.back_snapshots = int64_t(second.shots.size());
  out.levels = in.levels;
  out.areas = in.areas_dropped;
  out.lines = int64_t(first.lines.size());
  for (size_t i = 0; i < std::max(first.shots.size(), second.shots.size()); i++) {
    if (i >= first.shots.size() || i >= second.shots.size()) {
      out.differ++;
      continue;
    }
    const Shots::Shot& a = first.shots[i];
    const Shots::Shot& b = second.shots[i];
    bool same = a.time == b.time && ge::gen3::same_bits(a.player, b.player) &&
                a.entities.size() == b.entities.size();
    for (size_t e = 0; same && e < a.entities.size(); e++)
      same = ge::gen3::same_bits(a.entities[e], b.entities[e]);
    out.differ += same ? 0 : 1;
  }
  for (size_t i = 0; i < std::max(first.lines.size(), second.lines.size()); i++)
    out.lines_differ +=
        i < first.lines.size() && i < second.lines.size() && first.lines[i] == second.lines[i] ? 0
                                                                                               : 1;
  out.ok = true;
  return out;
}

void run(gl::Lab& lab) {
  std::string error;
  std::vector<Recording> recordings;
  recordings.push_back({"the scripted recording", cl::write_q3_demo({})});
  for (std::string rest = lab.arg("demo"); !rest.empty();) {
    const size_t comma = rest.find(',');
    const std::string path = rest.substr(0, comma);
    rest = comma == std::string::npos ? "" : rest.substr(comma + 1);
    Recording rec{path.substr(path.find_last_of("/\\") + 1), {}};
    if (!read_whole(path, rec.bytes)) {
      lab.fail("se-q3-demo: " + path + " does not open",
               "next: pass --demo=<a .dm_68 file on this machine>");
      return;
    }
    recordings.push_back(std::move(rec));
  }
  for (std::string rest = lab.arg("pack"); !rest.empty();) {
    const size_t comma = rest.find(',');
    const std::string path = rest.substr(0, comma);
    rest = comma == std::string::npos ? "" : rest.substr(comma + 1);
    std::vector<uint8_t> pack;
    ge::vfs::Zip zip;
    if (!read_whole(path, pack) || !ge::vfs::read_zip(pack, &zip, &error)) {
      lab.fail("se-q3-demo: the pack " + path + " does not read" +
                   (error.empty() ? std::string() : ": " + error),
               "next: pass --pack=<one of the game's .pk3 files>");
      return;
    }
    const std::string pack_name = path.substr(path.find_last_of("/\\") + 1);
    for (const ge::vfs::ZipEntry& entry : zip.entries) {
      if (!is_recording_name(entry.name)) continue;
      Recording rec{pack_name + ": " + entry.name, {}};
      if (!ge::vfs::zip_unpack(pack, entry, &rec.bytes, &error)) {
        lab.fail("se-q3-demo: " + rec.name + " does not unpack: " + error,
                 "next: check the pack against its checksum");
        return;
      }
      recordings.push_back(std::move(rec));
    }
  }
  const bool own = recordings.size() > 1;  // the pictures are of the first of the player's

  gl::LabTable table{"each recording read whole, and each of its messages written again",
                     {"recording", "map", "KB", "messages", "snapshots", "thrown away", "commands",
                      "seconds", "entities a snapshot", "most", "written again", "same bytes",
                      "a field sent unchanged", "other", "cut", "digest"},
                     {}};
  gl::LabTable shared{
      "each recording played through the shared demo reader",
      {"recording", "map", "frames", "seconds", "levels", "players named", "entities at most",
       "named models", "models built", "prints and chat", "centre lines", "sounds started",
       "effects started", "a copy half way plays on the same", "digest"},
      {}};
  gl::LabTable seen{"what each recording's events left to be seen, by kind",
                    {"recording", "bursts", "blood", "rails", "shotgun spreads", "flashes",
                     "bodies burst", "score plums"},
                    {}};
  gl::LabTable converted{
      "each recording made a replay file (.ged) and a recording again",
      {"recording", "KB", "replay file KB", "back KB", "levels", "snapshots", "came back",
       "snapshots that differ", "lines", "lines that differ", "area bits not kept"},
      {}};
  int all_same = 0, all_played = 0, all_back = 0;
  for (size_t k = 0; k < recordings.size(); k++) {
    const Recording& rec = recordings[k];
    Walk w;
    if (!walk(rec, w, error)) {
      lab.fail("se-q3-demo: " + rec.name + ": " + error,
               "next: run tests/shooters_edge_q3_demo_test.cpp; skill: net");
      return;
    }
    const cl::Q3DemoFacts& f = w.facts;
    const int other = w.rewritten - w.same - w.excused;
    const gl::Det det = k == 0 ? gl::Det::deterministic : gl::Det::measured;
    char digest[20];
    std::snprintf(digest, sizeof digest, "%016llx", static_cast<unsigned long long>(f.digest));
    table.rows.push_back(
        {rec.name, f.map, to_fixed(double(rec.bytes.size()) / 1e3, 1), std::to_string(f.messages),
         std::to_string(f.snapshots), std::to_string(f.unusable), std::to_string(f.commands),
         to_fixed((f.last_time - f.first_time) / 1000.0, 1),
         to_fixed(double(f.entities) / std::max(1, f.snapshots), 1),
         std::to_string(f.most_entities), std::to_string(w.rewritten), std::to_string(w.same),
         std::to_string(w.excused), std::to_string(other), f.cut ? "yes" : "no", digest});
    if (other == 0) all_same++;
    const Converted cv = convert(rec);
    if (!cv.ok || cv.differ != 0 || cv.lines_differ != 0 || cv.snapshots == 0) {
      lab.fail(
          "se-q3-demo: " + rec.name + " made a replay file and a recording again: " +
              (!cv.ok ? cv.error
                      : std::to_string(cv.differ) + " of " + std::to_string(cv.snapshots) +
                            " snapshots and " + std::to_string(cv.lines_differ) + " lines differ"),
          "next: run make test T=shooters_edge_q3_demo_convert, then read "
          "games/shooters_edge/games/q3/net/q3_demo_convert.cpp; skill: replay");
    } else {
      all_back++;
    }
    converted.rows.push_back({rec.name, to_fixed(double(rec.bytes.size()) / 1e3, 1),
                              to_fixed(double(cv.replay_bytes) / 1e3, 1),
                              to_fixed(double(cv.back_bytes) / 1e3, 1), std::to_string(cv.levels),
                              std::to_string(cv.snapshots), std::to_string(cv.back_snapshots),
                              std::to_string(cv.differ), std::to_string(cv.lines),
                              std::to_string(cv.lines_differ), std::to_string(cv.areas)});
    const Played played = play(rec, f.snapshots);
    if (!played.ok || played.digest != played.copy_digest || played.frames == 0) {
      lab.fail(
          "se-q3-demo: " + rec.name + " through the shared demo reader: " +
              (!played.ok           ? played.error
               : played.frames == 0 ? std::string("no frame was read")
                                    : std::string("a copy taken half way played on to "
                                                  "another digest")),
          "next: run tests/shooters_edge_q3_demo_play_test.cpp, then read "
          "games/q3/client/q3_demo_play.cpp (what the reader keeps between frames must ride the "
          "demo's module state); skill: replay");
    } else {
      all_played++;
    }
    std::snprintf(digest, sizeof digest, "%016llx", static_cast<unsigned long long>(played.digest));
    seen.rows.push_back({rec.name});
    for (const int64_t n : played.effect_kinds) seen.rows.back().push_back(std::to_string(n));
    shared.rows.push_back({rec.name, played.map, std::to_string(played.frames),
                           to_fixed(played.seconds, 1), std::to_string(played.levels),
                           std::to_string(played.names), std::to_string(played.most_present),
                           std::to_string(played.named_models), std::to_string(played.built_models),
                           std::to_string(played.prints), std::to_string(played.centres),
                           std::to_string(played.sounds), std::to_string(played.effects),
                           played.digest == played.copy_digest ? "yes" : "NO", digest});
    if (k == (own ? 1u : 0u) && !played.eye_x.empty()) {
      gl::LineChart world;
      world.frame = {"WHAT THE SHARED DEMO STATE HOLDS, FROM ABOVE",
                     rec.name + " (" + played.map + "), every eighth frame", "x (units)",
                     "y (units)"};
      world.frame.height = 720;
      world.points = true;
      world.spikes = false;
      world.traces = {{"the eye", played.eye_x, played.eye_y},
                      {"other players", played.player_x, played.player_y},
                      {"items", played.item_x, played.item_y},
                      {"the map's own models (doors, lifts)", played.mover_x, played.mover_y},
                      {"missiles and the rest", played.other_x, played.other_y}};
      lab.shot({"world",
                world.frame.title,
                "Every entity of the shared state at its place on its path, over the whole "
                "recording: what the window's drawing and the live map read for any game's demo.",
                "items as fixed dots, players along the floors, missiles in straight runs",
                {{"recording", rec.name}}},
               gl::to_picture(gl::line_chart(world).plot), det);
    }
    if (k == (own ? 1u : 0u) && !played.view_time.empty()) {
      gl::LineChart view;
      view.frame = {"THE WATCHED PLAYER'S VIEW IN MOTION",
                    rec.name + ": the first seconds, every snapshot", "seconds into the recording",
                    "degrees laid on the view"};
      view.spikes = false;
      view.traces = {{"pitch (the stride's nod, the run's tip, a blow's kick)", played.view_time,
                      played.view_pitch},
                     {"roll (the stride's rock, a strafe's lean, a blow)", played.view_time,
                      played.view_roll}};
      lab.shot({"view",
                view.frame.title,
                "What the game lays on the watched player's angles each snapshot: the stride "
                "nods and rocks the view side to side, running tips it, a blow kicks it out and "
                "back, and a death lays it on its side.",
                "the pitch nodding with each step and the roll rocking from foot to foot while "
                "running",
                {{"recording", rec.name}}},
               gl::to_picture(gl::line_chart(view).plot), det);
    }
    if (own && k == 1u) {  // a real match: the scripted one has no one else running
      const Glide newest = glide(rec, false), glided = glide(rec, true);
      gl::LineChart steps;
      steps.frame = {"A FIGURE'S STEP FROM PICTURE TO PICTURE AT 60 A SECOND",
                     rec.name + ": one other player, the first pictures it runs in",
                     "pictures it ran in, in order", "units moved since the picture before"};
      steps.spikes = false;
      steps.traces = {{"the newest snapshot shown", newest.clock, newest.step},
                      {"drawn between two snapshots", glided.clock, glided.step}};
      lab.shot({"glide",
                steps.frame.title,
                "The other figures of a watched match drawn between the last two snapshots "
                "read: a snapshot shown as it comes stands still some pictures and moves "
                "twice in others; glided, each picture moves about the same.",
                "the glided trace level, the newest one a comb between zero and double",
                {{"recording", rec.name}}},
               gl::to_picture(gl::line_chart(steps).plot), det);
      lab.metric("glide.judder-newest", newest.judder, "units", det);
      lab.metric("glide.judder-between", glided.judder, "units", det);
      lab.metric("glide.stood-newest", newest.repeats * 100, "%", det);
      lab.metric("glide.stood-between", glided.repeats * 100, "%", det);
    }
    if (other != 0)
      lab.fail("se-q3-demo: " + rec.name + ": " + std::to_string(other) + " of " +
                   std::to_string(w.rewritten) +
                   " messages written again differ from the file's with no field to explain it, "
                   "the first in block " +
                   std::to_string(w.first_different),
               "next: read that block with the reader and the writer side by side "
               "(kits/gen3/server_message_impl.hpp, games/q3/net/q3_delta.cpp); skill: net");
    if (k == 0) {
      lab.metric("script.messages", f.messages, "count");
      lab.metric("script.snapshots", f.snapshots, "count");
      lab.metric("script.bytes", double(rec.bytes.size()), "bytes");
      lab.metric("script.digest-low", double(f.digest & 0xFFFFFFFFu), "bits");
      lab.metric("script.digest-high", double(f.digest >> 32), "bits");
      lab.metric("script.same-bytes", w.same, "count");
    }
    if (k != (own ? 1u : 0u)) continue;

    const std::vector<std::pair<std::string, std::string>> args = {{"demo", lab.arg("demo")},
                                                                   {"pack", lab.arg("pack")}};
    const std::string of = rec.name + " (" + f.map + ")";
    gl::LineChart bytes;
    bytes.frame = {"BYTES A MESSAGE", of, "match time (s)", "bytes"};
    bytes.spikes = false;
    bytes.traces = {{"message bytes", w.time_s, w.message_bytes}};
    lab.shot({"bytes", bytes.frame.title,
              "Each snapshot's message as it lies in the recording, along the match's clock. "
              "A spike is a moment when much is new at once: the first snapshot, a new start "
              "somewhere else in the level, a fight coming into view.",
              "a band of small deltas with a few tall messages, never a row of tall ones", args},
             gl::to_picture(gl::line_chart(bytes).plot), det);
    gl::LineChart ents;
    ents.frame = {"ENTITIES A SNAPSHOT", of, "match time (s)", "entities"};
    ents.spikes = false;
    ents.traces = {{"entities in the snapshot", w.time_s, w.entities}};
    lab.shot({"entities", ents.frame.title,
              "How many entities each snapshot holds once its delta is applied: what the "
              "recording player could see at that moment.",
              "a count that moves by a few between snapshots, never a jump to nothing", args},
             gl::to_picture(gl::line_chart(ents).plot), det);
    gl::LineChart path;
    path.frame = {"THE PLAYER'S PATH FROM ABOVE", of, "x (units)", "y (units)"};
    path.frame.height = 720;
    path.points = true;
    path.spikes = false;
    path.traces = {{"the recording player's origin, each snapshot", w.x, w.y}};
    lab.shot({"path", path.frame.title,
              "The recording player's place in every snapshot, seen from above: the shape of the "
              "level's floors as the player ran them.",
              "unbroken runs of dots (a broken run is a death and a new start)", args},
             gl::to_picture(gl::line_chart(path).plot), det);
  }
  lab.table(table, own ? gl::Det::measured : gl::Det::deterministic);
  lab.table(shared, own ? gl::Det::measured : gl::Det::deterministic);
  lab.table(seen, own ? gl::Det::measured : gl::Det::deterministic);
  lab.table(converted, own ? gl::Det::measured : gl::Det::deterministic);
  lab.metric("recordings-converted-back", all_back, "count",
             own ? gl::Det::measured : gl::Det::deterministic);
  lab.metric("recordings-played", all_played, "count",
             own ? gl::Det::measured : gl::Det::deterministic);
  lab.metric("recordings", double(recordings.size()), "count",
             own ? gl::Det::measured : gl::Det::deterministic);
  lab.metric("recordings-all-same", all_same, "count",
             own ? gl::Det::measured : gl::Det::deterministic);
}

const gl::LabSpec kSpec{
    "se-q3-demo",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/q3 (the server messages' reader and writers, the recording's "
    "reader): "
    "Quake III Arena recordings read whole and written again",
    "net",
    "Does a Quake III Arena recording read whole into its snapshots, and do our writers make the "
    "same bytes for every message it holds?",
    {
        {"demo", "", "recordings to read too (comma-separated paths to .dm_68 files)"},
        {"pack", "", "packs whose recordings to read too (comma-separated paths to .pk3 files)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
