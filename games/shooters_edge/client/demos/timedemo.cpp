// The demo benchmark (timedemo.hpp): the report's arithmetic, the demo found and stepped, the
// eye and the HUD from the demo's state.
//
// ge:summary The demo benchmark's report, its demo lookup and steps, the eye and HUD off a demo
// ge:keywords bench_stats bench_report find_demo timedemo_start timedemo_step timedemo_mark
// ge:keywords demo_view demo_status one-percent-low span_add span_report prices price_report
// ge:keywords price_noise
// ge:skill shooter perf
// ge:test tests/shooters_edge_demo_test.cpp
#include "shooters_edge/client/demos/timedemo.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>

#include "console/lex.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "shooters_edge/client/hud/signs.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/view/view.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#endif

namespace shooters_edge::client {

namespace {

namespace fs = std::filesystem;

// The item bits a demo's stats carry: the weapons in the HUD's order, the blade, the armours,
// the keys.
constexpr int kWeaponBits[hud::kGuns] = {1, 2, 4, 8, 16, 32, 64};
constexpr int kBlade = 4096;
constexpr int kArmour1 = 8192, kArmour2 = 16384, kArmour3 = 32768;
constexpr int kKeySilver = 1 << 17, kKeyGold = 1 << 18;

std::string fixed(double v, int places) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", places, v);
  return b;
}

// The slowest `share` of the frames (at least one) as a frame rate over their own time.
double low_fps(const std::vector<double>& sorted_desc, double share) {
  const size_t n =
      std::max<size_t>(1, static_cast<size_t>(static_cast<double>(sorted_desc.size()) * share));
  double sum = 0;
  for (size_t i = 0; i < n; i++) sum += sorted_desc[i];
  return sum > 0 ? static_cast<double>(n) / sum : 0;
}

std::string stem_of(const std::string& path) {
  const size_t slash = path.find_last_of('/');
  std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
  const size_t dot = name.find_last_of('.');
  return dot == std::string::npos ? name : name.substr(0, dot);
}

bool read_disk(const std::string& path, std::vector<uint8_t>& out) {
  std::error_code ec;
  if (!fs::is_regular_file(path, ec)) return false;
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  return true;
}

}  // namespace

BenchStats bench_stats(std::span<const double> frame_s) {
  BenchStats s;
  if (frame_s.empty()) return s;
  std::vector<double> sorted(frame_s.begin(), frame_s.end());
  std::sort(sorted.begin(), sorted.end(), std::greater<>());
  s.frames = static_cast<int64_t>(sorted.size());
  for (const double f : sorted) s.seconds += f;
  s.avg_fps = s.seconds > 0 ? static_cast<double>(s.frames) / s.seconds : 0;
  s.max_fps = sorted.back() > 0 ? 1 / sorted.back() : 0;
  s.min_fps = sorted.front() > 0 ? 1 / sorted.front() : 0;
  s.low1_fps = low_fps(sorted, 0.01);
  s.low01_fps = low_fps(sorted, 0.001);
  const auto pct = [&](double q) {  // the frame that q of the frames are no longer than
    const size_t k =
        static_cast<size_t>(std::lround((1 - q) * static_cast<double>(sorted.size() - 1)));
    return sorted[std::min(k, sorted.size() - 1)] * 1e3;
  };
  s.p50_ms = pct(0.5);
  s.p99_ms = pct(0.99);
  return s;
}

std::vector<std::string> bench_report(const std::string& demo, const std::string& setup,
                                      const BenchStats& s) {
  return {
      "benchmark " + demo + ": " + std::to_string(s.frames) + " frames in " + fixed(s.seconds, 2) +
          " s (" + setup + ")",
      "  average " + fixed(s.avg_fps, 1) + " fps, max " + fixed(s.max_fps, 1) + " fps, min " +
          fixed(s.min_fps, 1) + " fps",
      "  1% low " + fixed(s.low1_fps, 1) + " fps, 0.1% low " + fixed(s.low01_fps, 1) +
          " fps; median frame " + fixed(s.p50_ms, 2) + " ms, 99th percentile " +
          fixed(s.p99_ms, 2) + " ms",
  };
}

void span_add(PassTimes& p, double ms) {
  if (!std::isnan(ms)) p.span_ms.push_back(ms);
}

void pass_add(PassTimes& p, std::string_view name, double ms) {
  if (std::isnan(ms)) return;
  auto at = std::find_if(p.pass_ms.begin(), p.pass_ms.end(),
                         [&](const auto& e) { return e.first == name; });
  if (at == p.pass_ms.end()) at = p.pass_ms.insert(p.pass_ms.end(), {std::string(name), {}});
  at->second.push_back(ms);
}

double median_of(std::vector<double> v) {
  if (v.empty()) return 0;
  const auto mid = v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2);
  std::nth_element(v.begin(), mid, v.end());
  return *mid;
}

std::string span_report(const PassTimes& p) {
  if (p.span_ms.empty()) return "  GPU frame: not measured (this GPU has no timestamp queries)";
  return "  GPU frame span, median " + fixed(median_of(p.span_ms), 2) +
         " ms (what each thing costs: the se-timedemo lab's --price)";
}

std::vector<std::string> pass_report(const PassTimes& p, size_t frames) {
  if (p.pass_ms.empty() || frames == 0) return {};
  std::vector<std::pair<double, size_t>> order;
  for (size_t i = 0; i < p.pass_ms.size(); i++) {
    double sum = 0;
    for (const double ms : p.pass_ms[i].second) sum += ms;
    order.push_back({sum / static_cast<double>(frames), i});
  }
  std::sort(order.begin(), order.end(),
            [](const auto& a, const auto& b) { return a.first > b.first; });
  std::vector<std::string> out{
      "  GPU by pass (mean a timed frame; median where it ran, in how many):"};
  for (const auto& [mean, i] : order) {
    const auto& [name, ms] = p.pass_ms[i];
    out.push_back("    " + name + " " + fixed(mean, 3) + " ms; " + fixed(median_of(ms), 3) +
                  " ms in " + std::to_string(ms.size()) + " of " + std::to_string(frames));
  }
  return out;
}

std::vector<Price> prices(std::span<const PriceRun> bases, std::span<const PriceRun> off) {
  std::vector<Price> out;
  for (size_t i = 0; i < off.size() && i + 1 < bases.size(); i++) {
    const double frame = (bases[i].frame_p50_ms + bases[i + 1].frame_p50_ms) / 2;
    const double span = (bases[i].span_p50_ms + bases[i + 1].span_p50_ms) / 2;
    out.push_back({off[i].name, frame - off[i].frame_p50_ms, span - off[i].span_p50_ms});
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const Price& a, const Price& b) { return a.frame_ms > b.frame_ms; });
  return out;
}

double price_noise(std::span<const PriceRun> bases) {
  double most = 0;
  for (size_t i = 1; i < bases.size(); i++)
    most = std::max(most, std::abs(bases[i].frame_p50_ms - bases[i - 1].frame_p50_ms));
  return most;
}

std::vector<std::string> price_report(std::span<const PriceRun> bases, std::span<const Price> saved,
                                      std::string_view what) {
  std::vector<std::string> out;
  if (bases.empty()) return out;
  double lo = bases[0].frame_p50_ms, hi = lo;
  for (const PriceRun& b : bases) {
    lo = std::min(lo, b.frame_p50_ms);
    hi = std::max(hi, b.frame_p50_ms);
  }
  out.push_back("  price: everything on, median frame " + fixed(lo, 2) + " to " + fixed(hi, 2) +
                " ms over " + std::to_string(bases.size()) + " runs; a saving under " +
                fixed(price_noise(bases), 2) + " ms is noise");
  for (const Price& p : saved)
    out.push_back("    " + p.name + std::string(what) + " saves " + fixed(p.frame_ms, 2) +
                  " ms a frame (span " + fixed(p.span_ms, 2) + ")");
  return out;
}

std::string demo_asked_by(bool for_attract, bool play) {
  return for_attract ? "menu_attract: " : play ? "playdemo: " : "timedemo: ";
}

bool find_demo(const SearchPath& files, const std::string& name,
               std::span<const std::string_view> extensions, std::vector<uint8_t>& out,
               std::string& found, std::string& error) {
  // A file's path (absolute, or from the working folder) is read from disk and nowhere else: the
  // game's folder joined with an absolute path is that path again, which is not the game's file.
  const bool is_path = fs::path(name).is_absolute() || name.starts_with("./") ||
                       name.starts_with("../") || name.starts_with(".\\") ||
                       name.starts_with("..\\");
  if (is_path) {
    if (read_disk(name, out)) {
      found = name;
      return true;
    }
    error = "There is no demo file at " + name + ". Check the path, or name a demo the packs " +
            "hold (demo1, demo1.dem).";
    return false;
  }
  std::vector<uint8_t> store;
  const bool has_ext = stem_of(name) != name.substr(name.find_last_of('/') + 1);
  std::vector<std::string> tries = {name};
  if (!has_ext)
    for (const std::string_view ext : extensions) tries.push_back(name + std::string(ext));
  // The player's own folder first, when it is not the game folder (installs.hpp's
  // `fs_artifacts_basedir`): what they recorded there.
  if (!files.own.empty() && files.own != files.folder)
    for (const std::string& path : tries)
      if (read_disk((fs::path(files.own) / path).string(), out)) {
        found = (fs::path(files.own) / path).string();
        return true;
      }
  for (const std::string& path : tries) {
    const std::span<const uint8_t> b = find_file(files, path, store);
    if (!b.empty()) {
      out.assign(b.begin(), b.end());
      found = path + " in the game's files";
      return true;
    }
  }
  if (!has_ext) {  // a file of that name with any extension, in the folder's top level
    std::string folded = name;
    for (char& c : folded) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    for (const ge::vfs::Listed& l : ge::vfs::list(files.vfs)) {
      if (l.name.find('/') != std::string_view::npos || stem_of(std::string(l.name)) != folded)
        continue;
      const std::span<const uint8_t> b = find_file(files, l.name, store);
      out.assign(b.begin(), b.end());
      found = std::string(ge::vfs::stored_name(files.vfs, l.ref)) + " in " +
              files.vfs.sources[l.ref.source].path;
      return true;
    }
  }
  for (const std::string& path : tries) {
    if (read_disk(path, out)) {
      found = path;
      return true;
    }
  }
  error = "no demo named " + name +
          " in the game's packs or folder, nor on disk. Name a "
          "demo the packs hold (demo1, demo1.dem) or a file's path.";
  return false;
}

std::string demo_game_dir(const std::string& basedir, const std::string& opened,
                          const std::string& recorded, std::string& note,
                          const ge::classic::content::Profile& content) {
  note.clear();
  const std::string base(content.base_dir);
  if (recorded.empty() || recorded == opened || recorded == base || opened != base) return opened;
  // A folder name only: a recording naming a path is not followed out of the base folder.
  if (recorded.find_first_of("/\\:") != std::string::npos || recorded == "." || recorded == "..")
    return opened;
  const fs::path dir = fs::path(basedir.empty() ? "." : basedir) / recorded;
  std::error_code ec;
  if (fs::is_directory(dir, ec)) return recorded;
  // The game's multiplayer folder, which every one of its servers names: it adds only skins and
  // the server's program, so the base folder plays its demos whole and nothing is said.
  if (!content.multiplayer_dir.empty() && recorded == content.multiplayer_dir) return opened;
  note = "the demo was recorded in the game folder " + recorded + ", and " + dir.string() +
         " is not there, so a model or sound of its own may be missing. Put the mod's "
         "folder beside " +
         base + ", or start with -game " + recorded + ".";
  return opened;
}

const SearchPath& demo_folder(DemoFolder& f, const std::string& basedir, const std::string& opened,
                              const DemoState& s, const SearchPath& window,
                              std::vector<std::string>& say) {
  const ge::classic::content::Profile* content =
      s.module != nullptr ? ge::classic::content::find_profile(s.module->id) : nullptr;
  if (content == nullptr) return window;  // no game named the recording: nothing to follow
  std::string note;
  const std::string want = demo_game_dir(basedir, opened, s.game, note, *content);
  if (!note.empty() && note != f.note) say.push_back(note);
  f.note = note;
  const std::string have = f.path ? f.game : opened;
  const bool program = s.multiplayer.value_or(window.multiplayer);
  if (want == have && program == (f.path ? f.path->multiplayer : window.multiplayer))
    return f.path ? *f.path : window;
  f.path.reset();
  f.game.clear();
  if (want != opened || program != window.multiplayer) {
    auto from = std::make_unique<SearchPath>();
    std::string error;
    if (open_game_dir(basedir, want, *from, error, *content, program)) {
      say.push_back("the demo's game folder " + from->folder);
      f.path = std::move(from);
      f.game = want;
    } else {
      say.push_back(error);
    }
  }
  return f.path ? *f.path : window;
}

const SearchPath& demo_program(DemoFolder& f, const std::string& basedir, const std::string& opened,
                               const Demo& d, const SearchPath& window,
                               std::vector<std::string>& say) {
  Demo ahead = d;
  std::string later;  // a fault here is met again, and told, by the demo's own reading
  while (next_frame(ahead, later) == DemoRead::frame && ahead.state.map.empty()) {
  }
  DemoState made_by;
  made_by.module = ahead.state.module;
  made_by.multiplayer = ahead.state.multiplayer;
  return demo_folder(f, basedir, opened, made_by, window, say);
}

bool timedemo_start(const SearchPath& files, const std::string& name, Timedemo& t,
                    std::string& error, const GameAdapter& game) {
  t = Timedemo{};
  t.name = name;
  std::vector<uint8_t> bytes;
  if (game.demo_tries != nullptr) game.demo_tries(game, files, name, t.tries);
  if (!game.find_demo(game, files, name, bytes, t.found, error)) return false;
  const DemoPacking* packing = demo_packing_of(bytes);
  if (!game.open_demo(game, std::move(bytes), t.demo, error)) {
    if (packing != nullptr && packing->files != nullptr && packing->files->missing())
      t.needs = packing->files;
    error = t.found + ": " + error;
    return false;
  }
  t.start = t.demo;
  t.active = true;
  return true;
}

std::vector<std::string> attract_words(const std::string& list, const SearchPath& files,
                                       const GameAdapter& game) {
  const std::vector<std::string> words = ge::console::tokenize(list);
  std::vector<std::string> held;
  for (const std::string& w : words) {
    std::vector<uint8_t> bytes;
    std::string found, error;
    if (game.find_demo(game, files, w, bytes, found, error)) held.push_back(w);
  }
  return held.empty() ? words : held;
}

void DemoTimeline::frame(const DemoState& s, bool new_level, double time) {
  if (time < 0) time = s.time;
  if (new_level) last = -1;
  if (last >= 0) t += std::clamp(time - last, 0.0, kTimelineGap);
  last = time;
}

namespace {

// Whether `t`'s frames are timed on the steady clock (demo_lerp.hpp § A STEADY CLOCK).
bool steadied(const Timedemo& t, const DemoState& s) {
  return t.smooth && t.lerp.curve && s.format == DemoFormat::client;
}

constexpr size_t kMostAhead = 64;  // the most frames the second reader is ahead

// A snapshot taken when the timeline has gone `snap_every_s` past the last one (the first at the
// first frame drawn), the bytes lent back to the demo rather than copied.
void snap(Timedemo& t) {
  if (t.snap_every_s <= 0) return;
  if (!t.snaps.empty() && t.timeline.t < t.snaps.back().timeline.t + t.snap_every_s) return;
  std::vector<uint8_t> bytes = std::move(t.demo.bytes);
  t.snaps.push_back({t.demo, t.timeline, t.levels});
  t.demo.bytes = std::move(bytes);
  DemoState& kept = t.snaps.back().demo.state;  // what the frame carried is not carried again
  kept.effects.clear();
  kept.started.clear();
  kept.stopped.clear();
  kept.voice.clear();
  kept.prints.clear();
}

}  // namespace

void demo_peek(Timedemo& t) {
  if (!t.ahead_at.empty() && t.ahead_on) {  // the first reader came to the oldest frame read ahead
    const Timedemo::AheadAt& at = t.ahead_at.front();
    const DemoState& s = t.demo.state;
    t.ahead_on = at.pos == t.demo.pos && at.frames == s.frames && at.time == s.time &&
                 t.ahead.track == t.demo.track;
    t.ahead_at.pop_front();
  } else {
    t.ahead_on = false;
  }
  // The bytes are lent to the second reader, never copied.
  std::vector<uint8_t> bytes = std::move(t.demo.bytes);
  if (!t.ahead_on) {
    lerp_forget_ahead(t.lerp);
    t.ahead_at.clear();
    t.ahead = t.demo;
    t.ahead.spans = nullptr;  // what the first reader lists is listed once
    t.ahead.hidden_blocks = nullptr;
    t.ahead_steady = t.steady;
    t.ahead_on = true;
    t.ahead_held = false;
  }
  t.ahead.bytes = std::move(bytes);
  std::string error;
  while (!t.ahead_held && t.ahead_at.size() < kMostAhead &&
         (t.ahead_at.empty() || lerp_reach(t.lerp) < t.lerp.to.time + kPaceLook)) {
    const DemoRead r = next_frame(t.ahead, error);
    if (r == DemoRead::end) break;  // a broadcast's may go on
    const DemoState& s = t.ahead.state;
    t.ahead_held = r != DemoRead::frame || s.levels != t.levels;
    if (t.ahead_held) break;
    const double time = steadied(t, s) ? steady_step(t.ahead_steady, s.time) : s.time;
    t.ahead_held = !lerp_ahead(t.lerp, s, time);
    if (!t.ahead_held) t.ahead_at.push_back({t.ahead.pos, s.frames, s.time});
  }
  t.demo.bytes = std::move(t.ahead.bytes);
}

TimedemoStep timedemo_step(Timedemo& t, std::string& error) {
  std::vector<DemoEffect> effects;  // every frame read's, the ones not drawn too
  for (;;) {
    const uint8_t* const read_from = t.demo.bytes.data();
    const DemoRead r = next_frame(t.demo, error);
    if (r == DemoRead::error) return TimedemoStep::error;
    // Another player followed is another recording where each has his own: the snapshots kept
    // places in the last one.
    if (t.demo.bytes.data() != read_from) {
      t.snaps.clear();
      t.ahead_on = false;
    }
    if (r == DemoRead::end) {
      // A series' recording ended: its next one plays on as a new level of the same run, a seek
      // back reaching no further than its start (the snapshots are of the recording before).
      const int next = demo_series_next(t.demo, error);
      if (next < 0) return TimedemoStep::error;
      if (next == 0) return TimedemoStep::end;
      t.start = t.demo;
      t.entry_timeline = t.timeline;
      t.snaps.clear();
      t.levels = 0;
      t.entry_begun = true;
      continue;
    }
    DemoState& s = t.demo.state;
    if (s.levels != t.levels) t.steady = {};  // a level's clock starts over
    t.time = steadied(t, s) && !s.map.empty() ? steady_step(t.steady, s.time) : s.time;
    note_calls(s, s.prints);
    if (!effects.empty()) {
      effects.insert(effects.end(), s.effects.begin(), s.effects.end());
      s.effects.swap(effects);
      effects.clear();
    }
    if (t.hear) {  // the frame's own sounds and lines, kept for the next draw
      DemoHeard& h = t.heard;
      h.started.insert(h.started.end(), s.started.begin(), s.started.end());
      h.stopped.insert(h.stopped.end(), s.stopped.begin(), s.stopped.end());
      h.voice.insert(h.voice.end(), s.voice.begin(), s.voice.end());
      h.prints.insert(h.prints.end(), s.prints.begin(), s.prints.end());
      if (!s.centre.empty()) h.centre = s.centre;
    }
    if (s.map.empty()) {  // the signon before the level's map is named: nothing to draw
      effects.swap(s.effects);
      continue;
    }
    if (t.each_frame && !t.seeking) t.each_frame(t.demo);
    const bool new_level = s.levels != t.levels;
    t.levels = s.levels;
    if (t.smooth) {
      lerp_frame(t.lerp, s, new_level, t.time);
      if (t.lerp.curve && !t.seeking)
        demo_peek(t);
      else
        t.ahead_on = false;
    } else {
      t.lerp.to.levels = -1;  // switched on again later: not drawn from a frame long gone
      t.ahead_on = false;
    }
    if (new_level) {
      t.skip = kSkipAfterLevel;
      t.last_ns = 0;
      t.timeline.frame(s, true, t.time);
      snap(t);
      return TimedemoStep::new_level;
    }
    t.timeline.frame(s, false, t.time);
    snap(t);
    return TimedemoStep::frame;
  }
}

TimedemoStep playdemo_step(Timedemo& t, double wall_dt_s, double speed, std::string& error) {
  if (t.clock < 0) {  // the first frame with a map starts the clock at its time
    const TimedemoStep first = timedemo_step(t, error);
    if (first == TimedemoStep::frame || first == TimedemoStep::new_level) t.clock = t.time;
    return first;
  }
  // A stalled frame (a level's load, a window dragged) moves the demo on by at most a tenth of a
  // second, so the run slows over the stall rather than skipping what it would have shown.
  t.clock += std::min(wall_dt_s, kMostPlayStep) * std::clamp(speed, 0.0, 20.0);
  TimedemoStep out = TimedemoStep::frame;
  // The frames' temporary entities, every one read this draw (none when none was read: the last
  // draw's are not thrown again).
  std::vector<DemoEffect> effects;
  // The next demo frame is read once the clock reaches the time it will carry; its time is known
  // only after reading it, so the run reads while the last frame read is behind the clock.
  while (t.time < t.clock) {
    const TimedemoStep s = timedemo_step(t, error);
    effects.insert(effects.end(), t.demo.state.effects.begin(), t.demo.state.effects.end());
    if (s == TimedemoStep::end || s == TimedemoStep::error) {
      out = s;
      break;
    }
    if (s == TimedemoStep::new_level) {  // a level's clock starts over: the run's with it
      t.clock = t.time;
      out = s;
      break;
    }
    // A frame far ahead of the clock is the recording's clock starting somewhere else (a server
    // hours up, whose first messages carried no time): the run takes it up there, not drawn from
    // the frame before, rather than standing still until it comes.
    if (t.time > t.clock + kMostPlayAhead) {
      t.clock = t.time;
      t.lerp.between = false;
      break;
    }
  }
  t.demo.state.effects = std::move(effects);
  return out;
}

TimedemoStep demo_seek(Timedemo& t, double timeline_s, std::string& error) {
  const int level_before = t.levels;
  const std::string map_before = t.demo.state.map;
  if (timeline_s < t.timeline.t) {  // back: from a snapshot or the start, the player tracked kept
    const int track = t.demo.track;
    const auto after =
        std::upper_bound(t.snaps.begin(), t.snaps.end(), timeline_s,
                         [](double at, const DemoSnap& snap) { return at < snap.timeline.t; });
    if (after == t.snaps.begin()) {
      std::vector<uint8_t> grown;
      if (t.demo.growing) grown = std::move(t.demo.bytes);  // a broadcast's: all that has come
      t.demo = t.start;
      if (!grown.empty()) t.demo.bytes = std::move(grown);
      t.timeline = t.entry_timeline;
      t.levels = 0;
    } else {
      const DemoSnap& from = *std::prev(after);
      std::vector<uint8_t> bytes = std::move(t.demo.bytes);
      t.demo = from.demo;
      t.demo.bytes = std::move(bytes);
      t.timeline = from.timeline;
      t.levels = from.levels;
      t.snaps.erase(after, t.snaps.end());  // taken again as the frames after it are read
    }
    t.demo.track = track;
    if (t.demo.module_state.state) t.demo.module_state.state->take_view(t.demo.state);
  }
  TimedemoStep out = TimedemoStep::frame;
  t.seeking = true;  // no frame read on the way is drawn: none is read ahead of
  const bool stop_at_intermission = std::exchange(t.seek_stops_at_intermission, false);
  while (t.timeline.t < timeline_s || t.demo.state.map.empty()) {
    if (stop_at_intermission && t.demo.state.intermission && !t.demo.state.map.empty()) break;
    const TimedemoStep s = timedemo_step(t, error);
    if (s == TimedemoStep::error) {
      t.seeking = false;
      return s;
    }
    if (s == TimedemoStep::end) {
      out = TimedemoStep::end;
      break;
    }
  }
  t.seeking = false;
  t.clock = t.time;
  t.skip = 0;
  if (t.smooth) lerp_frame(t.lerp, t.demo.state, true, t.time);  // not drawn from before the seek
  std::vector<DemoPrint> prints =
      t.seek_prints ? std::move(t.heard.prints) : std::vector<DemoPrint>{};
  t.heard.clear();                     // what the seek read past is not played
  t.heard.prints = std::move(prints);  // nor shown, unless asked for
  t.demo.state.effects.clear();        // nor thrown
  if (out == TimedemoStep::end) return out;
  return t.levels != level_before || t.demo.state.map != map_before ? TimedemoStep::new_level
                                                                    : TimedemoStep::frame;
}

const DemoState& demo_drawn(Timedemo& t) {
  if (!t.paced || !t.smooth || t.clock < 0) return t.demo.state;
  return lerp_at(t.lerp, t.demo.state, t.clock);
}

void timedemo_mark(Timedemo& t, uint64_t now_ns) {
  if (t.skip > 0) {
    t.skip--;
  } else if (t.last_ns != 0) {
    t.frame_s.push_back(static_cast<double>(now_ns - t.last_ns) * 1e-9);
  }
  t.last_ns = now_ns;
}

ge::render::FrameView demo_view(const DemoState& s, double fov_y, double time_s, bool kick) {
  ge::render::FrameView v;
  const sh::Vec3f k = kick ? s.kick : sh::Vec3f{};
  const ge::camera::Vec3 eye = engine_point(s.eye);
  v.eye[0] = eye.x;
  v.eye[1] = eye.y;
  v.eye[2] = eye.z;
  // The server's kick angles on the view (Quake II's bob, tilts and kicks; 0 in Quake).
  v.heading = engine_heading(s.angles.y + k.y);
  v.pitch = engine_pitch(s.angles.x + k.x);
  v.roll = k.z * 3.14159265358979323846 / 180;
  v.fov_y = fov_y;
  v.time_s = time_s;
  return v;
}

std::string bench_dump_record(const std::string& demo, const std::string& setup,
                              const BenchStats& s, const std::string& date) {
  const auto attr =
      [](const std::string& v) {  // an attribute's text, its markup characters escaped
        std::string out;
        for (char c : v) {
          if (c == '&')
            out += "&amp;";
          else if (c == '<')
            out += "&lt;";
          else if (c == '>')
            out += "&gt;";
          else if (c == '"')
            out += "&quot;";
          else
            out += c;
        }
        return out;
      };
  const auto six = [](double v) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.6f", v);
    return std::string(buf);
  };
#if defined(_WIN32)
  const char* os = "Windows";
#elif defined(__APPLE__)
  const char* os = "macOS";
#else
  const char* os = "Linux";
#endif
  return "<timedemo date=\"" + attr(date) + "\">\n  <system os=\"" + os + "\" hardware=\"" +
         attr(setup) + "\"/>\n  <client name=\"Shooter's Edge\"/>\n  <demo name=\"" + attr(demo) +
         "\"/>\n  <result frames=\"" + std::to_string(s.frames) + "\" time=\"PT" + six(s.seconds) +
         "S\" fps=\"" + six(s.avg_fps) + "\"/>\n</timedemo>\n";
}

bool bench_dump(const std::filesystem::path& path, const std::string& record, std::string& error) {
  std::ofstream f(path, std::ios::binary | std::ios::app);
  if (f) f << record;
  if (f) return true;
  error = "Could not write the timedemo result to " + path.string() + ".";
  return false;
}

std::string local_date_now() {
  const std::time_t now = std::time(nullptr);
  std::tm local{};
#if defined(_WIN32)
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  char buf[32];
  std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%S", &local);
  return buf;
}

std::string run_line(int64_t frames, double seconds, double longest_s, int w, int h,
                     unsigned errors) {
  char line[200];
  std::snprintf(line, sizeof line,
                "shooters_edge: %lld frames in %.2f s (%.1f ms a frame, the longest %.0f ms) at "
                "%dx%d, %u GPU errors",
                static_cast<long long>(frames), seconds,
                frames ? seconds * 1e3 / static_cast<double>(frames) : 0.0, longest_s * 1e3, w, h,
                errors);
  return line;
}

hud::Status demo_status(const DemoState& s, double t) {
  hud::Status h;
  h.t = t;
  h.health = s.stats[kStatHealth];
  h.dead = h.health <= 0;
  h.armour = s.stats[kStatArmour];
  const int items = s.stats[kStatItems];
  h.armour_class = (items & kArmour3) != 0   ? hud::ArmourClass::heavy
                   : (items & kArmour2) != 0 ? hud::ArmourClass::medium
                   : (items & kArmour1) != 0 ? hud::ArmourClass::light
                                             : hud::ArmourClass::none;
  h.ammo = {s.stats[kStatShells], s.stats[kStatNails], s.stats[kStatRockets], s.stats[kStatCells]};
  h.owned = 0;
  for (int k = 0; k < hud::kGuns; k++)
    if ((items & kWeaponBits[k]) != 0) h.owned = static_cast<uint8_t>(h.owned | (1u << k));
  const int held = s.stats[kStatActiveWeapon];
  h.weapon = hud::Weapon::melee;
  if (held != kBlade)
    for (int k = 0; k < hud::kGuns; k++)
      if (held == kWeaponBits[k]) h.weapon = static_cast<hud::Weapon>(k + 1);
  h.key_silver = (items & kKeySilver) != 0;
  h.key_gold = (items & kKeyGold) != 0;
  // The items word and the weapon in hand as sent (a mission pack's status bar reads them), the
  // count beside the ammunition icon, and the team game the server states.
  h.items = static_cast<uint32_t>(items);
  h.in_hand = static_cast<uint32_t>(held);
  h.current_ammo = s.stats[kStatAmmo];
  const size_t me = static_cast<size_t>(std::clamp(s.player, 0, 31));
  h.frags = s.frags[me];
  h.free_spectator = s.protocol != 34 && s.spectator[me] && !s.following;
  h.shirt = s.top[me], h.pants = s.bottom[me];
  // The body, where the stream tells it (scripts' values): Quake II's move, else the velocity a
  // client's recording or a single player's keeps.
  bool q2_body = false;
#if SE_BUILT_Q2
  if (s.protocol == 34) {
    h.speed = std::sqrt(s.q2_velocity.x * s.q2_velocity.x + s.q2_velocity.y * s.q2_velocity.y);
    h.in_air = (s.q2_move_flags & ge::classic::kSqOnGround) == 0 && !h.dead;
    h.crouched = (s.q2_move_flags & ge::classic::kSqDucked) != 0;
    q2_body = true;
  }
#endif
  if (!q2_body && s.velocity_read) {
    h.speed = std::sqrt(s.velocity.x * s.velocity.x + s.velocity.y * s.velocity.y);
  }
  h.multiplayer = true;  // a server a client joins seats more than one unless it says otherwise
  for (const auto& [key, value] : s.serverinfo) {
    if (key == "teamplay") h.teamplay = std::atoi(value.c_str());
    if (key == "maxclients") h.multiplayer = std::atoi(value.c_str()) != 1;
  }
  return h;
}

bool bench_end_report(ge::console::Console& c, const Timedemo& bench, const std::string& why,
                      bool by_player, const std::string& setup, int dumps,
                      const std::filesystem::path& dump_log,
                      const std::function<void(const std::string&)>& say) {
  // A run stopped before a frame was timed has no report, only its reason; playback times none.
  if (bench.paced) {
    // Stopped by the player (another map, demo or server asked for): they know, nothing is said.
    if (!by_player)
      c.print("playdemo: " + bench.name + (why.empty() ? " ended" : " stopped: " + why));
    return !by_player && !why.empty();
  }
  if (why.empty() || !bench.frame_s.empty()) {
    const BenchStats stats = bench_stats(bench.frame_s);
    for (const std::string& line : bench_report(bench.name, setup, stats)) say(line);
    std::string dump_error;  // the result kept in the game's timedemo.log
    if (dumps != 0 &&
        !bench_dump(dump_log, bench_dump_record(bench.name, setup, stats, local_date_now()),
                    dump_error))
      c.print(dump_error);
    c.print(span_report(bench.passes));
  }
  if (why.empty()) return false;
  c.print("timedemo: stopped early: " + why);
  return true;
}

void demo_liquid(hud::Status& h, const DemoState& s, const ge::shooter::BspWorld& level) {
  if (s.protocol == 34 || level.models.empty()) return;  // Quake II's frame says it
  const ge::shooter::Hull& world = level.models[0].hulls[0];
  if (world.nodes == nullptr) return;
  // The feet, the waist and the eyes of a player's box (-24 to 32 under a 22-unit eye).
  constexpr float kFeet = -24 + 1, kWaist = (-24 + 32) * 0.5f;
  ge::shooter::Vec3f at = s.eye;
  const float origin_z = s.eye.z - s.view_height;
  const auto liquid = [&](float z) {
    at.z = z;
    const int c = ge::shooter::point_contents(world, at);
    return c <= ge::shooter::kContentsWater && c >= ge::shooter::kContentsLava ? c : 0;
  };
  const int feet = liquid(origin_z + kFeet);
  h.water_level = 0;
  h.liquid = 0;
  if (feet == 0) return;
  h.liquid = static_cast<uint8_t>(ge::shooter::kContentsWater - feet + 1);  // -3 1, -4 2, -5 3
  h.water_level = 1;
  if (liquid(origin_z + kWaist) == 0) return;
  h.water_level = 2;
  if (liquid(s.eye.z) != 0) h.water_level = 3;
}

}  // namespace shooters_edge::client
